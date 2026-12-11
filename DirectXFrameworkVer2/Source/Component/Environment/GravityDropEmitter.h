#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "Render/Particle/ParticleSystem.h"
#include <array>

class RippleSurface;
class ParticleEmitter;

/** @brief 一定間隔で滴を落とし、液面に着水した位置から波紋と飛沫を発生させる */
class GravityDropEmitter : public Component
{
	DECLARE_COMPONENT(GravityDropEmitter)

public:
	/**
	 * @brief 滴の発生元と着水先の設定をInspectorとシーン保存の対象に登録する
	 * @param owner 滴が発生する位置を持つGameObject
	 * @param updateOrder 更新順序
	 */
	explicit GravityDropEmitter(GameObject* owner, int updateOrder = 100);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void DrawTransparent(Renderer* renderer) override;

private:
	static constexpr std::size_t MaxDrops = 4;

	/** @brief 落下中の滴を、位置、下向きの速度、経過時間で管理する */
	struct Drop
	{
		DirectX::SimpleMath::Vector3 position;
		float speed = 0.0f;
		float age = 0.0f;
		bool active = false;
	};

	/** @brief 発生元の周辺に滴を1個追加する。空きが無ければ次回の発生を待つ */
	void SpawnDrop();

	/**
	 * @brief 滴を1ステップだけ落下させ、液面との着水を処理する
	 * @param deltaTime 固定ステップの長さ（秒）
	 * @param surface 着水先の液面。参照先が無効な場合はnullptr
	 * @param splash 液面に付いた飛沫の発生元。飛沫を出さない場合はnullptr
	 * @param surfaceHeight 着水先のBoxCollider全体を含むワールド空間の高さの範囲（下端、上端）
	 */
	void Step(float deltaTime, RippleSurface* surface, ParticleEmitter* splash, const DirectX::SimpleMath::Vector2& surfaceHeight);

	GameObjectReference mSurfaceObject;
	float mInterval = 0.55f;
	float mInitialDelay = 0.15f;
	float mGravity = 150.0f;
	float mSize = 0.33f;
	float mSpawnRadius = 0.85f;
	int mSplashCount = 12;

	std::array<Drop, MaxDrops> mDrops{};
	float mStepAccumulator = 0.0f;
	float mTimeUntilDrop = 0.0f;
	ParticleSystem mDropDraw{ MaxDrops };
};
