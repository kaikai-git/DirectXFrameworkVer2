#define NOMINMAX

#include "DebugDraw.h"
#include "Physics/MathUtility.h"
#include "DebugDrawSettings.h"
#include "LineRenderer.h"
#include "Renderer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
std::vector<DebugLine> DebugDraw::sDebugLines;
std::vector<DebugLine> DebugDraw::sTimedDebugLines;
std::vector<DebugCone> DebugDraw::sDebugCones;
std::vector<DebugDraw::DebugPrism> DebugDraw::sDebugPrisms;
DebugDrawCategory DebugDraw::sCurrentCategory = DebugDrawCategory::Other;
std::size_t DebugDraw::sViewPassLineCount = 0;
std::size_t DebugDraw::sViewPassTimedLineCount = 0;
std::size_t DebugDraw::sViewPassConeCount = 0;
std::size_t DebugDraw::sViewPassPrismCount = 0;
using DirectX::SimpleMath::Vector3;

namespace
{
	/**
	 * @brief 7セグメント表示の要領で、1桁の数字を線で描く
	 *
	 * ワールド空間へ文字を描く仕組みが無いため、線のデバッグ描画だけで数字を表す。
	 * @param digit 描く数字（0～9）
	 * @param origin 数字の左下のワールド座標
	 * @param right 数字の横方向の単位ベクトル
	 * @param up 数字の縦方向の単位ベクトル
	 * @param color 線の色
	 * @param digitWidth 数字1つの幅
	 * @param digitHeight 数字1つの高さ
	 */
	void AddDigit(
		int digit,
		const Vector3& origin,
		const Vector3& right,
		const Vector3& up,
		const Vector3& color,
		float digitWidth,
		float digitHeight)
	{
		// セグメントの並びは 上・右上・右下・下・左下・左上・中央。数字ごとに点灯するものを1にする。
		constexpr bool Segments[10][7] =
		{
			{ 1, 1, 1, 1, 1, 1, 0 },	//0
			{ 0, 1, 1, 0, 0, 0, 0 },	//1
			{ 1, 1, 0, 1, 1, 0, 1 },	//2
			{ 1, 1, 1, 1, 0, 0, 1 },	//3
			{ 0, 1, 1, 0, 0, 1, 1 },	//4
			{ 1, 0, 1, 1, 0, 1, 1 },	//5
			{ 1, 0, 1, 1, 1, 1, 1 },	//6
			{ 1, 1, 1, 0, 0, 0, 0 },	//7
			{ 1, 1, 1, 1, 1, 1, 1 },	//8
			{ 1, 1, 1, 1, 0, 1, 1 },	//9
		};

		// 数字の枠の角と、左右の辺の中点。各セグメントはこの6点のうち2点を結ぶ線になる。
		const Vector3 bottomLeft = origin;
		const Vector3 bottomRight = origin + right * digitWidth;
		const Vector3 middleLeft = origin + up * (digitHeight * 0.5f);
		const Vector3 middleRight = middleLeft + right * digitWidth;
		const Vector3 topLeft = origin + up * digitHeight;
		const Vector3 topRight = topLeft + right * digitWidth;

		const std::pair<Vector3, Vector3> segmentLines[7] =
		{
			{ topLeft, topRight },
			{ topRight, middleRight },
			{ middleRight, bottomRight },
			{ bottomLeft, bottomRight },
			{ middleLeft, bottomLeft },
			{ topLeft, middleLeft },
			{ middleLeft, middleRight },
		};

		for (int segment = 0; segment < 7; ++segment)
		{
			if (Segments[digit][segment])
			{
				DebugDraw::AddLine({ segmentLines[segment].first, segmentLines[segment].second, color });
			}
		}
	}
}

DebugDraw::ScopedCategory::ScopedCategory(DebugDrawCategory category)
	: mPreviousCategory(DebugDraw::sCurrentCategory)
{
	DebugDraw::sCurrentCategory = category;
}

DebugDraw::ScopedCategory::~ScopedCategory()
{
	// 入れ子のスコープを抜けたときに外側のカテゴリへ戻し、後続の登録を取り違えないようにする。
	DebugDraw::sCurrentCategory = mPreviousCategory;
}


void DebugDraw::DrawLine(Renderer* renderer)
{
	// Update中に登録された線は全ビューで共有されるため、描画時点のビュー設定で絞り込む。
	for (auto& line : sDebugLines)
	{
		if (!DebugDrawSettings::IsCategoryVisible(line.category))
		{
			continue;
		}
		LineRenderer::DrawLine(renderer, line.start, line.end, line.color);
	}

	for (auto& line : sTimedDebugLines)
	{
		if (!DebugDrawSettings::IsCategoryVisible(line.category))
		{
			continue;
		}
		LineRenderer::DrawLine(renderer, line.start, line.end, line.color);
	}
}

void DebugDraw::DrawDebugPrimitive(Renderer* renderer)
{
	// 塗りつぶしに輪郭線や遮断ポリゴンの線が隠れないよう、先に半透明面を描く。
	DrawVolumes(renderer);
	DrawLine(renderer);
}

void DebugDraw::BeginViewPass()
{
	sViewPassLineCount = sDebugLines.size();
	sViewPassTimedLineCount = sTimedDebugLines.size();
	sViewPassConeCount = sDebugCones.size();
	sViewPassPrismCount = sDebugPrisms.size();
}

void DebugDraw::EndViewPass()
{
	// DrawDebugはWindowごとに呼ばれるため、Pass中の登録を残すと後続Windowで同じ図形が重複し、
	// 半透明の図形が重ね塗りで濃く見える。Pass開始前に登録されたUpdate由来の図形だけを残す。
	// DrawDebugは毎フレーム呼ばれるため、Pass中に登録された寿命付きの線も同様に破棄する。
	sDebugLines.resize((std::min)(sDebugLines.size(), sViewPassLineCount));
	sTimedDebugLines.resize((std::min)(sTimedDebugLines.size(), sViewPassTimedLineCount));
	sDebugCones.resize((std::min)(sDebugCones.size(), sViewPassConeCount));
	sDebugPrisms.resize((std::min)(sDebugPrisms.size(), sViewPassPrismCount));
}

/**
 * @brief コーンと角柱に頂点カラーのシェーダーを使い、半透明の面として描画する
 * @param renderer デバッグ描画先のレンダラー
 */
void DebugDraw::DrawVolumes(Renderer* renderer)
{
	if (!renderer || (sDebugCones.empty() && sDebugPrisms.empty()))
	{
		return;
	}

	static Shader volumeShader;
	static bool shaderCreated = false;
	if (!shaderCreated)
	{
		if (FAILED(volumeShader.Create(
			"Shader/VertexShader.hlsl",
			"Shader/DebugLinePixelShader.hlsl",
			InputElementType::Model)))
		{
			return;
		}
		shaderCreated = true;
	}

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	if (!deviceContext)
	{
		return;
	}

	D3D11_PRIMITIVE_TOPOLOGY previousTopology{};
	deviceContext->IAGetPrimitiveTopology(&previousTopology);

	ID3D11BlendState* previousBlendState = nullptr;
	float previousBlendFactor[4]{};
	UINT previousSampleMask = 0xffffffff;
	deviceContext->OMGetBlendState(
		&previousBlendState,
		previousBlendFactor,
		&previousSampleMask);

	ID3D11DepthStencilState* previousDepthState = nullptr;
	UINT previousStencilReference = 0;
	deviceContext->OMGetDepthStencilState(
		&previousDepthState,
		&previousStencilReference);

	volumeShader.SetGPU();

	for (const DebugCone& cone : sDebugCones)
	{
		if (!DebugDrawSettings::IsCategoryVisible(cone.category))
		{
			continue;
		}

		if (cone.length <= 0.0f ||
			cone.angleDegrees <= 0.0f ||
			cone.angleDegrees >= 180.0f ||
			cone.segmentCount < 3 ||
			cone.forward.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			continue;
		}

		const int segmentCount = std::max(3, cone.segmentCount);
		const float halfAngleRadians =
			DirectX::XMConvertToRadians(cone.angleDegrees * 0.5f);
		const float radius = std::tan(halfAngleRadians) * cone.length;

		std::vector<Vertex3D> fillVertices;
		std::vector<Vertex3D> lineVertices;
		std::vector<unsigned int> fillIndices;
		std::vector<unsigned int> lineIndices;
		fillVertices.reserve(segmentCount + 2);
		lineVertices.reserve(segmentCount + 2);

		auto addVertex = [&](const DirectX::SimpleMath::Vector3& position)
		{
			Vertex3D fillVertex{};
			fillVertex.position = position;
			fillVertex.color = DirectX::SimpleMath::Color(
				cone.color.x, cone.color.y, cone.color.z, cone.alpha);
			fillVertices.emplace_back(fillVertex);

			Vertex3D lineVertex{};
			lineVertex.position = position;
			lineVertex.color = DirectX::SimpleMath::Color(
				cone.color.x, cone.color.y, cone.color.z, 1.0f);
			lineVertices.emplace_back(lineVertex);
		};

		addVertex(DirectX::SimpleMath::Vector3::Zero);
		constexpr unsigned int RingStartIndex = 1;
		for (int i = 0; i < segmentCount; ++i)
		{
			const float angle = DirectX::XM_2PI * i / segmentCount;
			addVertex(DirectX::SimpleMath::Vector3(
				std::cos(angle) * radius,
				std::sin(angle) * radius,
				-cone.length));
		}

		const unsigned int baseCenterIndex =
			static_cast<unsigned int>(fillVertices.size());
		addVertex(DirectX::SimpleMath::Vector3(0.0f, 0.0f, -cone.length));

		for (int i = 0; i < segmentCount; ++i)
		{
			const unsigned int current = RingStartIndex + i;
			const unsigned int next = RingStartIndex + (i + 1) % segmentCount;
			fillIndices.insert(fillIndices.end(), { 0, current, next });
			fillIndices.insert(fillIndices.end(), { baseCenterIndex, next, current });
			lineIndices.insert(lineIndices.end(), { current, next });
		}

		const int spokeStep = std::max(1, segmentCount / 8);
		for (int i = 0; i < segmentCount; i += spokeStep)
		{
			lineIndices.insert(lineIndices.end(), { 0, RingStartIndex + i });
		}

		DirectX::SimpleMath::Vector3 forward = cone.forward;
		forward.Normalize();
		DirectX::SimpleMath::Vector3 up = DirectX::SimpleMath::Vector3::Up;
		if (std::fabs(forward.Dot(up)) > 0.999f)
		{
			up = DirectX::SimpleMath::Vector3::Right;
		}
		 DirectX::SimpleMath::Matrix world = DirectX::SimpleMath::Matrix::CreateWorld(cone.origin, forward, up);
		renderer->SetWorldMatrix(&world);

		VertexBuffer<Vertex3D> fillVertexBuffer;
		IndexBuffer fillIndexBuffer;
		VertexBuffer<Vertex3D> lineVertexBuffer;
		IndexBuffer lineIndexBuffer;
		fillVertexBuffer.Create(fillVertices);
		fillIndexBuffer.Create(fillIndices);
		lineVertexBuffer.Create(lineVertices);
		lineIndexBuffer.Create(lineIndices);

		Renderer::SetBlendState(BlendState::AlphaBlend);
		//Renderer::SetDepthEnable(false);
		deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		fillVertexBuffer.SetGPU();
		fillIndexBuffer.SetGPU();
		deviceContext->DrawIndexed(static_cast<UINT>(fillIndices.size()), 0, 0);

		Renderer::SetBlendState(BlendState::None);
		deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
		lineVertexBuffer.SetGPU();
		lineIndexBuffer.SetGPU();
		deviceContext->DrawIndexed(static_cast<UINT>(lineIndices.size()), 0, 0);
	}

	DrawPrisms(renderer);

	deviceContext->IASetPrimitiveTopology(previousTopology);
	deviceContext->OMSetBlendState(
		previousBlendState, previousBlendFactor, previousSampleMask);
	deviceContext->OMSetDepthStencilState(
		previousDepthState, previousStencilReference);
	SAFE_RELEASE(previousBlendState);
	SAFE_RELEASE(previousDepthState);
}

/**
 * @brief 表示対象の角柱をワールド座標の三角形にまとめて描画する
 * @param renderer ワールド行列を設定するレンダラー
 */
void DebugDraw::DrawPrisms(Renderer* renderer)
{
	std::vector<Vertex3D> vertices;
	std::vector<unsigned int> indices;
	for (const DebugPrism& prism : sDebugPrisms)
	{
		if (!DebugDrawSettings::IsCategoryVisible(prism.category))
		{
			continue;
		}

		const auto baseIndex = static_cast<unsigned int>(vertices.size());
		const auto pointCount = static_cast<unsigned int>(prism.footprint.size());
		for (const auto& point : prism.footprint)
		{
			Vertex3D lower{};
			lower.position = Vector3::Transform(Vector3(point.x, prism.minY, point.y), prism.world);
			lower.color = prism.color;
			vertices.push_back(lower);

			auto upper = lower;
			upper.position = Vector3::Transform(Vector3(point.x, prism.maxY, point.y), prism.world);
			vertices.push_back(upper);
		}

		// 各辺の上下の頂点を結んで側面を作る。外向きにそろえると、奥の面を重ね塗りせずに済む。
		for (unsigned int i = 0; i < pointCount; ++i)
		{
			const unsigned int current = baseIndex + i * 2;
			const unsigned int next = baseIndex + ((i + 1) % pointCount) * 2;
			indices.insert(indices.end(), { current, current + 1, next + 1, current, next + 1, next });
		}

		// 凸輪郭は最初の頂点を基準に三角形へ分けられる。上面と底面は外を向くよう頂点順を逆にする。
		for (unsigned int i = 1; i + 1 < pointCount; ++i)
		{
			const unsigned int current = baseIndex + i * 2;
			const unsigned int next = current + 2;
			indices.insert(indices.end(), { baseIndex, current, next, baseIndex + 1, next + 1, current + 1 });
		}
	}

	if (indices.empty())
	{
		return;
	}

	// 角柱を一括描画し、デバッグ表示用のバッファを障害物の数だけ作らずに済ませる。
	auto world = DirectX::SimpleMath::Matrix::Identity;
	renderer->SetWorldMatrix(&world);
	VertexBuffer<Vertex3D> vertexBuffer;
	IndexBuffer indexBuffer;
	vertexBuffer.Create(vertices);
	indexBuffer.Create(indices);
	vertexBuffer.SetGPU();
	indexBuffer.SetGPU();
	Renderer::SetBlendState(BlendState::AlphaBlend);
	auto* deviceContext = Renderer::GetDeviceContext();
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	deviceContext->DrawIndexed(static_cast<UINT>(indices.size()), 0, 0);
}

void DebugDraw::Update(float deltaTime)
{
	for (DebugLine& line : sTimedDebugLines)
	{
		line.remainingTime -= deltaTime;
	}

	sTimedDebugLines.erase(
		std::remove_if(
			sTimedDebugLines.begin(),
			sTimedDebugLines.end(),
			[](const DebugLine& line)
			{
				return line.remainingTime <= 0.0f;
			}),
		sTimedDebugLines.end());
}

void DebugDraw::AddLine(DebugLine newLine, float duration)
{
	// Releaseビルドでは描画しないため、物理のレイや音の波紋のようにゲーム中に登録される線も溜めない。
	// AddCircleやAddBoxなど線を組み合わせる関数もここを通るため、線の登録はここで止めればすべて止まる。
	if constexpr (!DebugDrawSettings::IsAvailable)
	{
		return;
	}

	// 呼び出し側が個別にカテゴリを指定しなくても、登録中のComponentやシステムの分類で表示を切り替えられるようにする。
	newLine.category = sCurrentCategory;

	if (duration > 0.0f)
	{
		newLine.remainingTime = duration;
		sTimedDebugLines.emplace_back(newLine);
		return;
	}

	sDebugLines.emplace_back(newLine);
}

void DebugDraw::AddCone(
	const DirectX::SimpleMath::Vector3& origin,
	const DirectX::SimpleMath::Vector3& forward,
	float length,
	float angleDegrees,
	const DirectX::SimpleMath::Vector3& color,
	float alpha,
	int segmentCount)
{
	// コーンは線とは別のリストに溜めるため、AddLineと同じくReleaseビルドでは登録しない。
	if constexpr (!DebugDrawSettings::IsAvailable)
	{
		return;
	}

	sDebugCones.push_back({
		origin,
		forward,
		length,
		angleDegrees,
		color,
		alpha,
		segmentCount,
		sCurrentCategory });
}

void DebugDraw::AddFilledPrism(
	const std::vector<DirectX::SimpleMath::Vector2>& footprint,
	float minY,
	float maxY,
	const DirectX::SimpleMath::Color& color)
{
	if constexpr (!DebugDrawSettings::IsAvailable)
	{
		return;
	}

	if (footprint.size() < 3 || minY >= maxY || color.A() <= 0.0f)
	{
		return;
	}

	sDebugPrisms.push_back({ footprint, minY, maxY, color, sCurrentCategory });
}

/**
 * @details
 * - 底面の四隅をローカル座標で並べ、反転した箱は面の表裏が変わらないように順序を戻す。
 * - 上下の面と側面は既存の角柱と同じ描画処理でまとめて描く。
 */
void DebugDraw::AddFilledBox(
	const Vector3& size,
	const DirectX::SimpleMath::Matrix& worldMatrix,
	const DirectX::SimpleMath::Color& color)
{
	if constexpr (!DebugDrawSettings::IsAvailable) return;
	if (size.x <= 0 || size.y <= 0 || size.z <= 0 || color.A() <= 0) return;

	const Vector3 half = size * 0.5f;
	const float x = worldMatrix.Determinant() < 0 ? -half.x : half.x;
	sDebugPrisms.push_back({
		{ { -x, -half.z }, { x, -half.z }, { x, half.z }, { -x, half.z } },
		-half.y, half.y, color, sCurrentCategory, worldMatrix
	});
}

void DebugDraw::AddCircle(
	const DirectX::SimpleMath::Vector3& center,
	float radius,
	const DirectX::SimpleMath::Vector3& color,
	int segmentCount,
	float heightOffset)
{
	if (radius <= 0.0f || segmentCount < 3)
	{
		return;
	}

	for (int segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex)
	{
		const float angle0 = DirectX::XM_2PI * segmentIndex / segmentCount;
		const float angle1 = DirectX::XM_2PI * (segmentIndex + 1) / segmentCount;

		const DirectX::SimpleMath::Vector3 point0(
			center.x + std::cos(angle0) * radius,
			center.y + heightOffset,
			center.z + std::sin(angle0) * radius);

		const DirectX::SimpleMath::Vector3 point1(
			center.x + std::cos(angle1) * radius,
			center.y + heightOffset,
			center.z + std::sin(angle1) * radius);

		AddLine({ point0, point1, color });
	}
}

void DebugDraw::AddNumber(
	std::size_t number,
	const DirectX::SimpleMath::Vector3& bottomCenter,
	const DirectX::SimpleMath::Vector3& right,
	const DirectX::SimpleMath::Vector3& up,
	const DirectX::SimpleMath::Vector3& color,
	float digitHeight,
	float digitWidth,
	float digitSpacing)
{
	const std::string digits = std::to_string(number);
	// 桁数が変わっても番号全体が指定位置の真上に来るよう、全体の幅の半分だけ左から描き始める。
	const float totalWidth =
		static_cast<float>(digits.size()) * digitWidth + static_cast<float>(digits.size() - 1) * digitSpacing;
	Vector3 origin = bottomCenter - right * (totalWidth * 0.5f);
	for (const char digit : digits)
	{
		AddDigit(digit - '0', origin, right, up, color, digitWidth, digitHeight);
		origin += right * (digitWidth + digitSpacing);
	}
}

void DebugDraw::AddSphere(
	const DirectX::SimpleMath::Vector3& center,
	float radius,
	const DirectX::SimpleMath::Vector3& color,
	int segmentCount)
{
	if (radius <= 0.0f || segmentCount < 3)
	{
		return;
	}

	for (int segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex)
	{
		const float angle0 = DirectX::XM_2PI * segmentIndex / segmentCount;
		const float angle1 = DirectX::XM_2PI * (segmentIndex + 1) / segmentCount;

		const float cos0 = std::cos(angle0);
		const float sin0 = std::sin(angle0);
		const float cos1 = std::cos(angle1);
		const float sin1 = std::sin(angle1);

		//XZ平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(cos0 * radius, 0.0f, sin0 * radius),
			center + DirectX::SimpleMath::Vector3(cos1 * radius, 0.0f, sin1 * radius),
			color });

		//XY平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(cos0 * radius, sin0 * radius, 0.0f),
			center + DirectX::SimpleMath::Vector3(cos1 * radius, sin1 * radius, 0.0f),
			color });

		//YZ平面
		AddLine({
			center + DirectX::SimpleMath::Vector3(0.0f, cos0 * radius, sin0 * radius),
			center + DirectX::SimpleMath::Vector3(0.0f, cos1 * radius, sin1 * radius),
			color });
	}
}

void DebugDraw::AddCapsule(
	const DirectX::SimpleMath::Vector3& bottom,
	const DirectX::SimpleMath::Vector3& top,
	float radius,
	const DirectX::SimpleMath::Vector3& color,
	int segmentCount)
{
	//半径が存在しないか、セグメント数が3未満で円を近似できない場合は描画しない
	if (radius <= 0.0f || segmentCount < 3)
	{
		return;
	}

	const Vector3 axisVector = top - bottom;
	const float axisLength = axisVector.Length();

	//カプセルの軸が存在しない場合は球として描画する
	if (axisLength <= MathUtility::ZeroEpsilon)
	{
		AddSphere(bottom, radius, color, segmentCount);
		return;
	}

	const Vector3 axis = axisVector / axisLength;
	Vector3 reference = Vector3::Up;	// axisに垂直な方向を作るための基準ベクトルとして、まずUpを使用する

	//axis 自身も Up だったら問題があるため、axisとreferanceが平行になってしまい外積が0になるので reference = Vector3::Rightとする
	if (std::fabs(axis.Dot(reference)) > 0.999f)
	{
		reference = Vector3::Right;
	}

	Vector3 radialX = axis.Cross(reference);	//axis と reference の両方に垂直な方向を作る
	radialX.Normalize();
	Vector3 radialY = axis.Cross(radialX);		//axis と radialX の両方に垂直な方向を作る
	radialY.Normalize();

	const int ringCount = (std::max)(2, segmentCount / 4);	//カプセルの円部分の側面を構成するリングの数
	const float halfPi = DirectX::XM_PIDIV2;
	const float twoPi = DirectX::XM_2PI;

	//円周上のある方向を求めるラムダ　
	auto radialDirection = [&](int segmentIndex)->Vector3
	{
		const float angle = twoPi * segmentIndex / segmentCount;
		return radialX * std::cos(angle) + radialY * std::sin(angle);	//円の式　x = cos(angle);　y = sin(angle)
	};

	//指定した中心と半径のリングを描画するラムダ
	auto addRing = [&](const Vector3& center, float ringRadius)
	{
		//半径がほぼ0の場合は描画しない
		if (ringRadius <= MathUtility::ZeroEpsilon)
		{
			return;
		}

		// 円周上の隣り合う点を線でつないでリングを作る
		for (int segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex)
		{
			const Vector3 first = center + radialDirection(segmentIndex) * ringRadius;
			const Vector3 second = center + radialDirection((segmentIndex + 1) % segmentCount) * ringRadius;
			AddLine({ first, second, color });
		}
	};

	//カプセルを縦方向に沿った線で描いている
	for (int segmentIndex = 0; segmentIndex < segmentCount; ++segmentIndex)
	{
		const Vector3 radial = radialDirection(segmentIndex);		//今回描く方向を取得
		Vector3 previous = bottom - axis * radius;					//カプセルの一番下の点

		//下半球の丸みを何分割かにして描く
		for (int ringIndex = 1; ringIndex <= ringCount; ++ringIndex)
		{
			const float angle = halfPi * ringIndex / ringCount;
			const Vector3 current = bottom - axis * (std::cos(angle) * radius) + radial * (std::sin(angle) * radius);
			AddLine({ previous, current, color });
			previous = current;
		}

		const Vector3 cylinderEnd = top + radial * radius;
		AddLine({ previous, cylinderEnd, color });

		previous = cylinderEnd;

		//上の丸みの部分を何分割かにして描く
		for (int ringIndex = 1; ringIndex <= ringCount; ++ringIndex)
		{
			const float angle = halfPi * (1.0f - static_cast<float>(ringIndex) / ringCount);
			const Vector3 current = top + axis * (std::cos(angle) * radius) + radial * (std::sin(angle) * radius);
			AddLine({ previous, current, color });
			previous = current;
		}
	}

	//ここで円を書く
	for (int ringIndex = 1; ringIndex < ringCount; ++ringIndex)
	{
		const float angle = halfPi * ringIndex / ringCount;
		const float ringRadius = std::sin(angle) * radius;
		addRing(bottom - axis * (std::cos(angle) * radius), ringRadius);
		addRing(top + axis * (std::cos(angle) * radius), ringRadius);
	}

	addRing(bottom, radius);
	addRing(top, radius);
}

void DebugDraw::AddBox(
	const DirectX::SimpleMath::Vector3& center,
	const DirectX::SimpleMath::Vector3& size,
	const DirectX::SimpleMath::Matrix& worldMatrix,
	const DirectX::SimpleMath::Vector3& color,
	float duration)
{
	if (size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f)
	{
		return;
	}

	std::array<DirectX::SimpleMath::Vector3, DirectX::BoundingBox::CORNER_COUNT> corners;
	MathUtility::TransformBoxCorners(center, size * 0.5f, worldMatrix, corners);

	// 頂点はBoundingBox::GetCornersの順で、0～3が+Z側の面、4～7が-Z側の面になる。
	// 各面の中では、-X-Y、+X-Y、+X+Y、-X+Yの順に並ぶ。
	// 線の向きと登録順は、頂点を手書きしていた頃の表と同じにしている。
	constexpr unsigned int EdgeIndices[12][2] =
	{
		{ 7, 6 }, { 6, 5 }, { 5, 4 }, { 4, 7 },
		{ 3, 2 }, { 2, 1 }, { 1, 0 }, { 0, 3 },
		{ 7, 3 }, { 6, 2 }, { 4, 0 }, { 5, 1 }
	};

	for (const auto& edge : EdgeIndices)
	{
		AddLine(
			{ corners[edge[0]], corners[edge[1]], color },
			duration);
	}
}

void DebugDraw::AddBox(
	const DirectX::SimpleMath::Vector3& center,
	const DirectX::SimpleMath::Vector3& size,
	const DirectX::SimpleMath::Vector3& color,
	float duration)
{
	AddBox(
		center,
		size,
		DirectX::SimpleMath::Matrix::Identity,
		color,
		duration);
}

/**
 * @brief 一時図形をフレーム末尾で消し、一括非表示中は時間指定の線も残さない
 */
void DebugDraw::Clear()
{
	sDebugLines.clear();
	sDebugCones.clear();
	sDebugPrisms.clear();
	// 非表示中に登録された線が再表示時にまとめて現れないよう、寿命付きの線も破棄する。
	// ビュー単位やカテゴリ単位の非表示では、別のビューで表示中の可能性があるため破棄しない。
	if (!DebugDrawSettings::IsEnabled())
	{
		sTimedDebugLines.clear();
	}
}
