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
	// 同時に落下できる滴の数。今の発生間隔と落下時間では同時に2個ほどなので余裕がある。
	// 枠が埋まっているとSpawnDropは滴を出さないため、発生間隔を短くする場合はこの数も見直す。
	static constexpr std::size_t MaxDrops = 4;

	/** @brief 落下中の滴を、位置、下向きの速度、経過時間で管理する */
	struct Drop
	{
		DirectX::SimpleMath::Vector3 position;	///< 滴の先端のワールド座標
		float speed = 0.0f;						///< 下向きの落下速度。正の値で下へ進む
		float age = 0.0f;						///< 発生してからの経過時間（秒）。液面に当たらなかった滴を消すのに使う
		bool active = false;					///< 落下中ならtrue。falseの枠はSpawnDropが再利用する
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

	GameObjectReference mSurfaceObject;	//着水先。BoxColliderとRippleSurfaceを持ち、飛沫用のParticleEmitterも付けられるGameObject
	float mInterval = 0.55f;			//滴を発生させる間隔（秒）
	float mInitialDelay = 0.15f;		//Play開始から最初の滴を出すまでの時間（秒）
	float mGravity = 150.0f;			//滴の落下の加速度（ワールド単位/秒²）
	float mSize = 0.33f;				//描画する滴の幅
	float mSpawnRadius = 0.85f;			//発生元を中心に、水平方向へ滴をずらす最大の半径
	int mSplashCount = 12;				//着水1回で出す飛沫のパーティクル数

	std::array<Drop, MaxDrops> mDrops{};
	float mStepAccumulator = 0.0f;		//固定ステップに満たず、次のフレームへ持ち越した時間（秒）
	float mTimeUntilDrop = 0.0f;		//次の滴を出すまでの残り時間（秒）
	ParticleSystem mDropDraw{ MaxDrops };	//滴の描画だけに使う。位置と速度は毎フレームmDropsから作り直す
};
