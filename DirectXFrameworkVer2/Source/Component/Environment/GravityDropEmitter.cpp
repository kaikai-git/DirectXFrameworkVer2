#include "GravityDropEmitter.h"

#include "Common/ParticleEmitter.h"
#include "Component/Common/Collider/BoxCollider.h"
#include "GameObject.h"
#include "Physics/MathUtility.h"
#include "Physics/Physics.h"
#include "Physics/RandomUtility.h"
#include "RippleSurface.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <memory>

using namespace DirectX::SimpleMath;

/** @brief GravityDropEmitterが滴の落下を進める固定ステップ、滴の寿命、飛沫の生成上限をまとめる */
namespace
{
	// 滴の落下と着水判定を進める刻み。フレームレートによって落下の軌跡や着水のタイミングが変わらないよう、時間を一定の長さで区切る。
	constexpr float FixedStep = 1.0f / 120.0f;
	// 1フレームで進める時間の上限（12ステップ分＝0.1秒）。処理落ちした後にステップ数が増え続けて、さらに重くなるのを防ぐ。
	constexpr float MaxFrameTime = 12.0f * FixedStep;
	// 液面の外に落ちた滴は床を突き抜けて落ち続けるため、この時間で消す。
	constexpr float DropLifetime = 2.0f;
	// 着水1回の飛沫の上限。1回の着水で飛沫用ParticleEmitterのパーティクルの枠を使い切らないようにする。
	constexpr int MaxSplashCount = 32;
}

GravityDropEmitter::GravityDropEmitter(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("SurfaceObject", "着水先の液面", mSurfaceObject);
	RegisterFloatProperty("Interval", "落下間隔 (秒)", mInterval, 0.05f, 0.1f, 10.0f);
	RegisterFloatProperty("InitialDelay", "最初の滴までの時間 (秒)", mInitialDelay, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("Gravity", "重力加速度", mGravity, 1.0f, 1.0f, 400.0f);
	RegisterFloatProperty("Size", "滴の幅", mSize, 0.01f, 0.01f, 5.0f);
	RegisterFloatProperty("SpawnRadius", "発生位置のばらつき", mSpawnRadius, 0.05f, 0.0f, 10.0f);
	RegisterIntProperty("SplashCount", "着水時の飛沫数", mSplashCount, 1.0f, 0, MaxSplashCount);
}

/**
 * @details
 * - 滴と前回の更新で残った時間を消す
 * - 既存のパーティクル描画で、落下速度に応じて滴を短く伸ばす設定を作る
 */
void GravityDropEmitter::StartRuntime()
{
	mDrops = {};
	mDropDraw.Clear();
	mStepAccumulator = 0.0f;
	mTimeUntilDrop = std::clamp(MathUtility::FiniteOr(mInitialDelay, 0.15f), 0.0f, 10.0f);
	// 描画の設定は滴の状態に関係しないため、2回目以降のPlayでは前回作った設定を使い回す。
	if (mDropDraw.GetEffect()) return;

	auto effect = std::make_shared<ParticleEffect>();
	// Streakは速度の向きへ板ポリゴンを伸ばして描く。落下速度が上がるほど滴が縦長になり、速く落ちている見た目になる。
	effect->renderMode = ParticleRenderMode::Streak;
	effect->blendMode = ParticleBlendMode::AlphaBlend;
	// 伸ばす長さは「速度×streakSeconds」。約1フレーム分（60fpsで0.017秒）の移動量にし、モーションブラーのような短い尾にする。
	effect->streakSeconds = 0.017f;
	// 滴は毎フレーム作り直して経過時間が進まないため、色が変わらないよう開始と終了を同じ色にする。
	effect->startColor = effect->endColor = Color(0.52f, 0.07f, 0.085f, 0.98f);
	mDropDraw.SetEffect(std::move(effect));
}

/**
 * @details
 * - 有効な着水先と飛沫の発生元を取得する
 * - フレーム時間を一定の刻みに分けて滴を発生・落下させる
 * - 描画用のパーティクルへ生きている滴の位置と速度を渡す
 */
void GravityDropEmitter::UpdateRuntime()
{
	// 処理落ちした長いフレームでも、進める時間をMaxFrameTimeまでに抑えてステップ数の上限を決める。
	const float deltaTime = std::clamp(MathUtility::FiniteOr(Time::GetDeltaTime(), 0.0f), 0.0f, MaxFrameTime);
	// ゲーム内ポーズ中や時間倍率が0の間は時間が進まないため、滴を止めたままにする。
	if (deltaTime <= 0.0f || !mTransform) return;

	// 着水先が無い・無効な場合はsurfaceをnullptrのままにし、滴は液面に当たらずに落ち続けて寿命で消える。
	RippleSurface* surface = nullptr;
	ParticleEmitter* splash = nullptr;
	// xが着水先のBoxColliderの下端、yが上端のワールド座標の高さ。
	Vector2 surfaceHeight{};
	if (GameObject* object = mSurfaceObject.Get(); object && object->IsActive() && !object->IsDestroyed())
	{
		auto* box = object->GetComponent<BoxCollider>();
		auto* candidate = object->GetComponent<RippleSurface>();
		if (box && box->IsEnabled() && candidate && candidate->IsEnabled())
		{
			surface = candidate;
			splash = object->GetComponent<ParticleEmitter>();
			if (splash && !splash->IsEnabled()) splash = nullptr;

			// 回転したBoxColliderでも中心に対して上端と下端が対称になる。滴がこの高さへ届くまでは物理問い合わせを省く。
			// 下端は、中心から上端までの高さの差を中心から下へ同じだけ取った位置（center.y - (top.y - center.y)）。
			Vector3 center, top;
			box->GetWorldCenterAndTop(center, top);
			surfaceHeight = Vector2(2.0f * center.y - top.y, top.y);
		}
	}

	// 処理落ちしたフレームの超過分は溜めず、次のフレームに滴の発生が集中するのを防ぐ。
	// 固定ステップに満たない端数だけを次のフレームへ持ち越し、長い目で見て進める時間がゲーム時間と一致するようにする。
	mStepAccumulator += deltaTime;
	while (mStepAccumulator >= FixedStep)
	{
		Step(FixedStep, surface, splash, surfaceHeight);
		mStepAccumulator -= FixedStep;
	}

	// 落下の計算はmDropsで行い、ParticleSystemは描画にだけ使う。
	// ParticleSystemの更新は呼ばずに、毎フレーム中身を捨てて落下中の滴から作り直す。
	mDropDraw.Clear();
	const float size = std::clamp(MathUtility::FiniteOr(mSize, 0.33f), 0.01f, 5.0f);
	for (const Drop& drop : mDrops)
	{
		if (!drop.active) continue;
		ParticleSystem::Particle particle;
		particle.position = drop.position;
		// Streakの伸ばす向きと長さに使うため、落下速度を下向きのベクトルにして渡す。
		particle.velocity = Vector3::Down * drop.speed;
		// 寿命が0以下のパーティクルはEmitParticleが受け付けないため、正の値を入れる。
		// 経過時間は0のままなので、色と大きさは常に発生直後の値で描かれる。
		particle.lifetime = DropLifetime;
		particle.size = size;
		mDropDraw.EmitParticle(particle);
	}
}

/**
 * @details
 * - 配列内の空き枠を探し、全て落下中なら終了する
 * - 発生元の真下を中心として、水平方向へ少しずらした位置から落下を始める
 */
void GravityDropEmitter::SpawnDrop()
{
	const auto freeDrop = std::find_if(mDrops.begin(), mDrops.end(), [](const Drop& drop) { return !drop.active; });
	// 枠が埋まっている場合は、落下中の滴を消してまで新しい滴を出さない。今回の発生は見送り、次の発生間隔を待つ。
	if (freeDrop == mDrops.end()) return;

	// 半径に乱数の平方根を掛け、発生点が円の中央へ偏らないようにする。
	// 円の面積は半径の2乗に比例するため、半径を一様な乱数のままにすると中心付近に点が集まる。
	const float radius = std::clamp(MathUtility::FiniteOr(mSpawnRadius, 0.85f), 0.0f, 10.0f) * std::sqrt(RandomUtility::Float01());
	const float angle = DirectX::XM_2PI * RandomUtility::Float01();
	// 極座標の半径と角度を、発生元を中心とした水平面（XZ平面）上のずれに変換する。
	const Vector3 offset(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
	// 静止した状態から落とし始めるため、速度と経過時間は0にする。
	*freeDrop = { mTransform->GetWorldPosition() + offset, 0.0f, 0.0f, true };
}

/**
 * @details
 * - 発生間隔が経過していれば滴を1個追加する
 * - 滴の移動区間をレイで調べ、液面内に着水した場合は同じ位置から波紋と飛沫を出す
 * - 着水済みまたは寿命を過ぎた滴を取り除き、残りの位置と速度を進める
 */
void GravityDropEmitter::Step(float deltaTime, RippleSurface* surface, ParticleEmitter* splash, const Vector2& surfaceHeight)
{
	mTimeUntilDrop -= deltaTime;
	if (mTimeUntilDrop <= 0.0f)
	{
		SpawnDrop();
		// 0へ戻さずに間隔を足し、0を下回った分を次の間隔から差し引く。
		// ステップの刻みで発生が少し遅れても、その遅れが積み重ならず平均の間隔がmIntervalと一致する。
		mTimeUntilDrop += std::clamp(MathUtility::FiniteOr(mInterval, 0.55f), 0.1f, 10.0f);
	}

	const float gravity = std::clamp(MathUtility::FiniteOr(mGravity, 150.0f), 1.0f, 400.0f);
	for (Drop& drop : mDrops)
	{
		if (!drop.active) continue;

		// 等加速度運動の式で移動距離を求め、フレーム間隔の違いで落下距離が変わらないようにする。
		// 移動距離 = 初速×時間 + 1/2×加速度×時間²。速度はステップの最後に加速度分だけ増やす。
		const float distance = (drop.speed + 0.5f * gravity * deltaTime) * deltaTime;
		// 今回の移動区間（現在の高さから移動後の高さまで）が着水先のBoxColliderの高さの範囲と重なるときだけRaycastする。
		// 滴の大半は液面よりずっと上にいるため、毎ステップのRaycastを省いて負荷を抑える。
		if (surface && drop.position.y >= surfaceHeight.x && drop.position.y - distance <= surfaceHeight.y)
		{
			// 液面のレイヤーだけを調べ、途中にある別の物に当たって着水を取りこぼさないようにする。
			const LayerMask mask = GetLayerMask({ surface->GetOwner()->GetLayer() });
			// 移動先の点だけを調べると薄い液面を通り抜けるため、前の位置から今回の移動距離までを調べる。
			const Physics::RaycastHit hit = Physics::Raycast({ drop.position, Vector3::Down, distance }, mOwner, mask);
			// 同じレイヤーの別のColliderに当たった場合は着水ではないため、そのまま落下を続ける。
			if (hit.isHit && hit.hitObject == surface->GetOwner())
			{
				// レイの始点から当たった距離だけ下へ進めた位置が、BoxCollider上面との交点になる。
				const Vector3 position = drop.position + Vector3::Down * hit.distance;
				// 上面の楕円の外側（BoxColliderの角）や側面に当たった場合はAddImpactがfalseを返す。
				// その滴は着水とみなさず、そのまま落ち続けて寿命で消える。
				if (surface->AddImpact(position))
				{
					// 飛沫の中心が深度誤差で液面に埋まらないよう、着水点からわずかに上へ出す。
					constexpr float SplashOffset = 0.015f;
					if (splash) splash->EmitAt(std::clamp(mSplashCount, 0, MaxSplashCount), position + Vector3::Up * SplashOffset);
					// 液面に吸い込まれた滴は落下を終えるため、位置を進めずに枠を空ける。
					drop.active = false;
					continue;
				}
			}
		}

		drop.position += Vector3::Down * distance;
		drop.speed += gravity * deltaTime;
		drop.age += deltaTime;
		drop.active = drop.age < DropLifetime;
	}
}

void GravityDropEmitter::DrawTransparent(Renderer* renderer)
{
	mDropDraw.Draw(renderer);
}
