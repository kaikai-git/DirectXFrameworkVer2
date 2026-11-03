#include "ClothSimulation.h"
#include <algorithm>
#include <cmath>
#include <numeric>

using namespace DirectX::SimpleMath;

namespace
{
	// 同じ位置とみなす距離。モデルの頂点は同じ値で書き出されるので、誤差の分だけ許容する。
	constexpr float WeldDistance = 0.001f;
	// 同じ段とみなす高さの差。段の間隔より十分小さければよい。
	constexpr float RowHeightTolerance = 0.01f;
	// これより短いバネは2つの粒子が重なっているとみなす。バネの向きを求める割り算で0除算しないための下限。
	constexpr float MinimumSpringLength = 0.0001f;

	// 硬さが既定値のときの刻み。これより大きいと布の細かい動きが粗くなる。
	constexpr float MaximumTimeStep = 1.0f / 120.0f;
	// 処理落ちで刻みの回数が増え、さらに処理が遅れる悪循環を防ぐ上限。
	constexpr int MaximumStepsPerFrame = 16;
	// 1フレームの経過時間として扱う上限。ブレークポイントで止めた後などの長い経過時間を、そのまま計算へ積み上げない。
	constexpr float MaximumFrameTime = 0.1f;
	// 1つの粒子につながるバネの最大数。格子の内側の粒子で縦横と斜めが8本、1つ飛ばしが4本になる。
	constexpr float StructuralSpringsPerParticle = 8.0f;
	constexpr float BendSpringsPerParticle = 4.0f;
	// 求めた安定限界は減衰を含まないので、余裕を持たせる。
	constexpr float StabilitySafety = 0.7f;
	// 臨界減衰に対する比率。高い周波数の細かい震えだけを抑える小さい値にする。
	constexpr float SpringDampingRatio = 0.05f;

	// 値がこの距離を超えて離れたら計算が破綻したと判断する。
	constexpr float BrokenDistance = 1000.0f;

	constexpr float TwoPi = 6.28318531f;
}

bool ClothSimulation::Build(const std::vector<Vector3>& vertexPositions, std::vector<int>& vertexToParticle)
{
	mParticles.clear();
	mSprings.clear();
	mRestNormals.clear();
	mRowCount = mColumnCount = 0;
	vertexToParticle.clear();

	// モデルは面の角ごとに頂点が分かれているので、同じ位置の頂点を1つの粒子にまとめる。
	// まとめないと、バネでつながらない頂点が別々に動いて布が裂けてしまう。
	std::vector<Vector3> unique;
	std::vector<int> vertexToUnique(vertexPositions.size(), -1);
	for (std::size_t vertex = 0; vertex < vertexPositions.size(); ++vertex)
	{
		const auto found = std::find_if(unique.begin(), unique.end(), [&](const Vector3& position)
			{ return Vector3::DistanceSquared(position, vertexPositions[vertex]) <= WeldDistance * WeldDistance; });
		vertexToUnique[vertex] = static_cast<int>(found - unique.begin());
		if (found == unique.end())
		{
			unique.push_back(vertexPositions[vertex]);
		}
	}

	// 高い順に並べて段へ分ける。裾が広がる形でも、同じ段の高さはそろっている。
	std::vector<int> order(unique.size());
	std::iota(order.begin(), order.end(), 0);
	std::sort(order.begin(), order.end(), [&](int a, int b) { return unique[a].y > unique[b].y; });
	std::vector<std::vector<int>> rows;
	for (int index : order)
	{
		if (rows.empty() || unique[rows.back().front()].y - unique[index].y > RowHeightTolerance)
		{
			rows.emplace_back();
		}
		rows.back().push_back(index);
	}

	// 各段の粒子数がそろっていなければ格子にならず、隣の粒子を決められない。
	if (rows.size() < 2 || rows.front().size() < 2)
	{
		return false;
	}
	const std::size_t columnCount = rows.front().size();
	if (std::any_of(rows.begin(), rows.end(), [&](const std::vector<int>& row) { return row.size() != columnCount; }))
	{
		return false;
	}

	mRowCount = static_cast<int>(rows.size());
	mColumnCount = static_cast<int>(columnCount);
	mParticles.resize(unique.size());
	std::vector<int> uniqueToParticle(unique.size());
	for (int row = 0; row < mRowCount; ++row)
	{
		std::sort(rows[row].begin(), rows[row].end(), [&](int a, int b) { return unique[a].x < unique[b].x; });
		for (int column = 0; column < mColumnCount; ++column)
		{
			const int index = row * mColumnCount + column;
			uniqueToParticle[rows[row][column]] = index;
			Particle& particle = mParticles[index];
			particle.rest = particle.position = unique[rows[row][column]];
			// 最も高い段がレールに掛かる部分なので、ここだけ動かさない。
			particle.isPinned = row == 0;
		}
	}
	vertexToParticle.resize(vertexPositions.size());
	for (std::size_t vertex = 0; vertex < vertexPositions.size(); ++vertex)
	{
		vertexToParticle[vertex] = uniqueToParticle[vertexToUnique[vertex]];
	}

	/** @brief 2つの粒子の間へ、初期形状の距離を自然長とするバネを張る */
	const auto addSpring = [this](int row0, int column0, int row1, int column1, bool isBend)
	{
		if (row1 < 0 || row1 >= mRowCount || column1 < 0 || column1 >= mColumnCount)
		{
			return;
		}
		Spring spring;
		spring.particleA = row0 * mColumnCount + column0;
		spring.particleB = row1 * mColumnCount + column1;
		spring.restLength = Vector3::Distance(mParticles[spring.particleA].rest, mParticles[spring.particleB].rest);
		spring.isBend = isBend;
		mSprings.push_back(spring);
	};
	for (int row = 0; row < mRowCount; ++row)
	{
		for (int column = 0; column < mColumnCount; ++column)
		{
			// 縦横のバネで布の伸びを、斜めのバネでひし形につぶれる変形を抑える。
			addSpring(row, column, row, column + 1, false);
			addSpring(row, column, row + 1, column, false);
			addSpring(row, column, row + 1, column + 1, false);
			addSpring(row, column, row + 1, column - 1, false);
			// 1つ飛ばしのバネで折れ曲がりを抑える。粒子が少ない布では、これが無いと格子の線で鋭く折れる。
			addSpring(row, column, row, column + 2, true);
			addSpring(row, column, row + 2, column, true);
		}
	}

	mRestNormals.resize(mParticles.size());
	for (std::size_t index = 0; index < mParticles.size(); ++index)
	{
		mRestNormals[index] = CalculateNormal(static_cast<int>(index));
	}
	Reset();
	return true;
}

void ClothSimulation::Reset()
{
	for (Particle& particle : mParticles)
	{
		particle.position = particle.rest;
		particle.velocity = Vector3::Zero;
		particle.force = Vector3::Zero;
	}
	mAccumulator = 0.0f;
	mTime = 0.0;
}

void ClothSimulation::Settle(const Settings& settings, float seconds)
{
	if (!IsBuilt())
	{
		return;
	}
	// 開始の瞬間に布が落ちて揺れないよう、風を止めて先に垂らしておく。
	Settings calm = settings;
	calm.windStrength = 0.0f;
	const float timeStep = CalculateTimeStep(calm);
	const int stepCount = static_cast<int>((std::max)(seconds, 0.0f) / timeStep);
	for (int step = 0; step < stepCount; ++step)
	{
		StepOnce(timeStep, calm);
	}
	RecoverIfBroken();
	mTime = 0.0;
}

void ClothSimulation::Step(float deltaTime, const Settings& settings)
{
	if (!IsBuilt() || !std::isfinite(deltaTime) || deltaTime <= 0.0f)
	{
		return;
	}
	// 毎フレームの経過時間で直接進めると、処理落ちの1フレームで刻みが大きくなり計算が発散する。
	// 常に同じ刻みで進め、端数は次のフレームへ持ち越してフレームレートの影響も受けないようにする。
	const float timeStep = CalculateTimeStep(settings);
	mAccumulator += (std::min)(deltaTime, MaximumFrameTime);
	int stepCount = 0;
	while (mAccumulator >= timeStep && stepCount < MaximumStepsPerFrame)
	{
		StepOnce(timeStep, settings);
		mAccumulator -= timeStep;
		++stepCount;
	}
	// 上限まで進めても残った分は捨てる。遅れを持ち越すと次のフレームも上限に張り付いてしまう。
	if (stepCount == MaximumStepsPerFrame)
	{
		mAccumulator = 0.0f;
	}
	RecoverIfBroken();
}

Vector3 ClothSimulation::CalculateNormal(int particleIndex) const
{
	const int row = particleIndex / mColumnCount;
	const int column = particleIndex % mColumnCount;
	const auto positionAt = [this](int rowIndex, int columnIndex) -> const Vector3&
		{ return mParticles[rowIndex * mColumnCount + columnIndex].position; };

	// 左右の粒子の差を使うので、1列おきのひだの凹凸を飛び越えて布全体の向きが得られる。
	const Vector3 across = positionAt(row, (std::min)(column + 1, mColumnCount - 1)) - positionAt(row, (std::max)(column - 1, 0));
	const Vector3 down = positionAt((std::min)(row + 1, mRowCount - 1), column) - positionAt((std::max)(row - 1, 0), column);
	// 右方向×下方向のCrossは、モデルの表側である-Zを向く。
	Vector3 normal = across.Cross(down);
	if (normal.LengthSquared() <= 0.0f || !std::isfinite(normal.LengthSquared()))
	{
		return -Vector3::UnitZ;
	}
	normal.Normalize();
	return normal;
}

float ClothSimulation::CalculateTimeStep(const Settings& settings)
{
	// 粒子につながるバネの硬さの合計が、布の最も速い振動の角振動数を決める。
	// 速度を更新してから位置を更新する方法は、刻み×角振動数が2未満なら発散しない。
	const float totalStiffness = StructuralSpringsPerParticle * settings.stiffness + BendSpringsPerParticle * settings.bendStiffness;
	if (!(totalStiffness > 0.0f) || !(settings.mass > 0.0f))
	{
		return MaximumTimeStep;
	}
	const float angularFrequency = std::sqrt(2.0f * totalStiffness / settings.mass);
	return (std::min)(MaximumTimeStep, StabilitySafety * 2.0f / angularFrequency);
}

float ClothSimulation::CalculateGust(double time, float frequency, float gustStrength, float phase)
{
	const double angle = static_cast<double>(TwoPi) * frequency * time + phase;
	// 周期の合わない3つの波を重ね、同じ強弱の繰り返しに見えないようにする。重みの合計は1。
	const float wave = static_cast<float>(0.5 * std::sin(angle) + 0.3 * std::sin(1.7 * angle + 1.3) + 0.2 * std::sin(0.43 * angle + 2.9));
	// 波の低い部分を0へ切り捨てて、風の止まる時間を作る。
	const float t = std::clamp((wave + 0.1f) / 0.65f, 0.0f, 1.0f);
	const float envelope = t * t * (3.0f - 2.0f * t);
	return 1.0f + (envelope - 1.0f) * std::clamp(gustStrength, 0.0f, 1.0f);
}

void ClothSimulation::StepOnce(float timeStep, const Settings& settings)
{
	mTime += timeStep;
	ApplyParticleForces(settings);
	ApplySpringForces(settings);

	for (Particle& particle : mParticles)
	{
		if (particle.isPinned)
		{
			continue;
		}
		// 先に速度を更新し、新しい速度で位置を動かす。古い速度で動かす方法より発散しにくい。
		particle.velocity += particle.force / settings.mass * timeStep;
		particle.position += particle.velocity * timeStep;

		// 壁を越えた粒子を壁の面へ戻し、壁へ向かう速度だけを消して面に沿った動きは残す。
		if (settings.useWall && particle.position.z > settings.wallDistance)
		{
			particle.position.z = settings.wallDistance;
			particle.velocity.z = (std::min)(particle.velocity.z, 0.0f);
		}
	}
}

void ClothSimulation::ApplyParticleForces(const Settings& settings)
{
	Vector3 windDirection = settings.windDirection;
	const bool hasWind = settings.windStrength > 0.0f && windDirection.LengthSquared() > 0.0f;
	float gust = 0.0f;
	Vector3 windSide = Vector3::Zero;
	if (hasWind)
	{
		// 正規化して、強さをwindStrengthだけで調整できるようにする。
		windDirection.Normalize();
		gust = CalculateGust(mTime, settings.gustFrequency, settings.gustStrength, settings.phase);
		// 真上とのCrossで、風に直交する水平方向を作る。真上や真下へ吹く風では横揺れを加えない。
		windSide = Vector3::UnitY.Cross(windDirection);
	}

	const float time = static_cast<float>(std::fmod(mTime, 3600.0));
	for (int index = 0; index < static_cast<int>(mParticles.size()); ++index)
	{
		Particle& particle = mParticles[index];
		particle.force = Vector3(0.0f, -settings.gravity * settings.mass, 0.0f) - particle.velocity * settings.damping;
		if (!hasWind || particle.isPinned)
		{
			continue;
		}

		// 場所によって風の強さをずらし、布全体が同時に動かず波が伝わって見えるようにする。
		const float ripple = std::sin(particle.rest.x * 1.3f + particle.rest.y * 0.9f - time * 3.1f + settings.phase);
		const float sway = std::cos(particle.rest.y * 0.7f - time * 1.9f + settings.phase);
		const float speed = settings.windStrength * gust * (1.0f + settings.turbulence * ripple);
		const Vector3 wind = windDirection * speed + windSide * (speed * settings.turbulence * 0.35f * sway);

		// 布は面に垂直な成分でだけ風を受ける。法線とのDotで面を押す成分を取り出し、
		// 布に沿って吹く風や、風と同じ速さで動いている布には力が掛からないようにする。
		const Vector3 normal = CalculateNormal(index);
		particle.force += normal * (wind - particle.velocity).Dot(normal);
	}
}

void ClothSimulation::ApplySpringForces(const Settings& settings)
{
	const float structuralDamping = SpringDampingRatio * 2.0f * std::sqrt((std::max)(settings.stiffness * settings.mass, 0.0f));
	const float bendDamping = SpringDampingRatio * 2.0f * std::sqrt((std::max)(settings.bendStiffness * settings.mass, 0.0f));

	for (const Spring& spring : mSprings)
	{
		Particle& a = mParticles[spring.particleA];
		Particle& b = mParticles[spring.particleB];
		const Vector3 offset = b.position - a.position;
		const float length = offset.Length();
		// 2つの粒子が重なると向きが定まらず、0で割ってしまう。
		if (length < MinimumSpringLength)
		{
			continue;
		}
		const Vector3 direction = offset / length;

		// フックの法則。自然長より伸びていれば引き合い、縮んでいれば押し合う。
		const float stretch = (spring.isBend ? settings.bendStiffness : settings.stiffness) * (length - spring.restLength);
		// 2点が離れる速さとのDotでバネ方向の成分だけを減衰させ、布全体の揺れは止めずに細かい震えを抑える。
		const float dampingForce = (spring.isBend ? bendDamping : structuralDamping) * (b.velocity - a.velocity).Dot(direction);
		const Vector3 force = direction * (stretch + dampingForce);
		a.force += force;
		b.force -= force;
	}
}

void ClothSimulation::RecoverIfBroken()
{
	const bool isBroken = std::any_of(mParticles.begin(), mParticles.end(), [](const Particle& particle)
		{
			const float distance = Vector3::Distance(particle.position, particle.rest);
			return !std::isfinite(distance) || distance > BrokenDistance;
		});
	if (isBroken)
	{
		Reset();
	}
}
