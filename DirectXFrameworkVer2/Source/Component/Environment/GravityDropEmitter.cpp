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

/** @brief 滴の固定ステップと飛沫の生成上限をまとめる */
namespace
{
	constexpr float FixedStep = 1.0f / 120.0f;
	constexpr float MaxFrameTime = 12.0f * FixedStep;
	constexpr float DropLifetime = 2.0f;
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
	if (mDropDraw.GetEffect()) return;

	auto effect = std::make_shared<ParticleEffect>();
	effect->renderMode = ParticleRenderMode::Streak;
	effect->blendMode = ParticleBlendMode::AlphaBlend;
	effect->streakSeconds = 0.017f;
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
	const float deltaTime = std::clamp(MathUtility::FiniteOr(Time::GetDeltaTime(), 0.0f), 0.0f, MaxFrameTime);
	if (deltaTime <= 0.0f || !mTransform) return;

	RippleSurface* surface = nullptr;
	ParticleEmitter* splash = nullptr;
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
			Vector3 center, top;
			box->GetWorldCenterAndTop(center, top);
			surfaceHeight = Vector2(2.0f * center.y - top.y, top.y);
		}
	}

	// 処理落ちしたフレームの超過分は溜めず、次のフレームに滴の発生が集中するのを防ぐ。
	mStepAccumulator += deltaTime;
	while (mStepAccumulator >= FixedStep)
	{
		Step(FixedStep, surface, splash, surfaceHeight);
		mStepAccumulator -= FixedStep;
	}

	mDropDraw.Clear();
	const float size = std::clamp(MathUtility::FiniteOr(mSize, 0.33f), 0.01f, 5.0f);
	for (const Drop& drop : mDrops)
	{
		if (!drop.active) continue;
		ParticleSystem::Particle particle;
		particle.position = drop.position;
		particle.velocity = Vector3::Down * drop.speed;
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
	if (freeDrop == mDrops.end()) return;

	// 半径に乱数の平方根を掛け、発生点が円の中央へ偏らないようにする。
	const float radius = std::clamp(MathUtility::FiniteOr(mSpawnRadius, 0.85f), 0.0f, 10.0f) * std::sqrt(RandomUtility::Float01());
	const float angle = DirectX::XM_2PI * RandomUtility::Float01();
	const Vector3 offset(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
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
		mTimeUntilDrop += std::clamp(MathUtility::FiniteOr(mInterval, 0.55f), 0.1f, 10.0f);
	}

	const float gravity = std::clamp(MathUtility::FiniteOr(mGravity, 150.0f), 1.0f, 400.0f);
	for (Drop& drop : mDrops)
	{
		if (!drop.active) continue;

		// 等加速度運動の式で移動距離を求め、フレーム間隔の違いで落下距離が変わらないようにする。
		const float distance = (drop.speed + 0.5f * gravity * deltaTime) * deltaTime;
		if (surface && drop.position.y >= surfaceHeight.x && drop.position.y - distance <= surfaceHeight.y)
		{
			const LayerMask mask = GetLayerMask({ surface->GetOwner()->GetLayer() });
			// 移動先の点だけを調べると薄い液面を通り抜けるため、前の位置から今回の移動距離までを調べる。
			const Physics::RaycastHit hit = Physics::Raycast({ drop.position, Vector3::Down, distance }, mOwner, mask);
			if (hit.isHit && hit.hitObject == surface->GetOwner())
			{
				const Vector3 position = drop.position + Vector3::Down * hit.distance;
				if (surface->AddImpact(position))
				{
					// 飛沫の中心が深度誤差で液面に埋まらないよう、着水点からわずかに上へ出す。
					constexpr float SplashOffset = 0.015f;
					if (splash) splash->EmitAt(std::clamp(mSplashCount, 0, MaxSplashCount), position + Vector3::Up * SplashOffset);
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
