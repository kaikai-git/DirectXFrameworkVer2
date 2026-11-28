#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "GameObject/GameObjectReference.h"

class GameObject;
class Transform;
/**
 * @brief 敵の攻撃範囲、威力、攻撃時間とダメージ適用を管理する
 *
 * 攻撃が当たった相手や、調理中に鉈を振り下ろした相手がBloodEmitterを持っていれば、その相手の傷口から血を出させる。
 * 血がどこから・どれだけ出るかは斬られた側が決めるため、このComponentは相手と自分の位置を渡すだけにする。
 */
class EnemyAttack : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(EnemyAttack)

private:
	float mAttackRange = 3.0f;							//攻撃範囲（水平距離）
	float mAttackHeightRange = 15.0f;					//攻撃できる足元の高さの差。段差や階段の上下は許し、床を挟んだ別の階は除く
	float mHitTiming = 64.0f / 60.0f;							//攻撃ステートに入って攻撃判定が出る時間
	float mAttackDuration = 2.5f;						//ステートを抜ける時間
	// 調理中に鉈を振り下ろす相手（まな板の肉など）。調理クリップのChopイベントのたびに、この相手のBloodEmitterから血を出させる。
	GameObjectReference mChopTarget;

	/**
	 * @brief 相手がBloodEmitterを持っていれば、この敵に斬られたものとして傷口から血を出させる
	 * @param target 斬った相手。nullptrやBloodEmitterを持たない相手では何もしない
	 */
	void MakeTargetBleed(GameObject* target) const;

	/**
	 * @brief 敵の下半身の高さから、攻撃の届く距離までレイを飛ばす
	 * @param position レイを向けるワールド座標。高さは使わず、水平の向きだけを使う
	 * @return 最初に当たったGameObject。何にも当たらなければnullptr
	 */
	GameObject* FindAttackRayTarget(const DirectX::SimpleMath::Vector3& position) const;

public:
	EnemyAttack(GameObject* owner, int updateOrder = 35);
	void StartRuntime()override;
	/**
	 * @brief 対象が攻撃の届く範囲にいるか調べる
	 *
	 * Transformの原点の高さはキャラクターごとに異なる（プレイヤーは足元より目線に近い）ため、
	 * 原点同士の3D距離ではなく、水平距離と足元の高さの差を分けて判定する。
	 * @param target 攻撃対象
	 * @return 水平距離がAttackRange以内で、足元の高さの差がAttackHeightRange以内ならtrue
	 */
	bool IsTargetInRange(GameObject* target) const;
	/**
	 * @brief 追いかけている位置との間にあり、攻撃が届く壊せる物（IBreakable）を探す
	 * @param pursuitPosition プレイヤーを最後に見た位置
	 * @return 最初に当たった物が壊せるものならそのオブジェクト、そうでなければnullptr
	 */
	GameObject* FindBlockingBreakable(const DirectX::SimpleMath::Vector3& pursuitPosition) const;
	/**
	 * @brief 振り下ろした時点で、選んでおいた壊せる物にまだ攻撃が届けば壊す
	 * @param target 攻撃を始めるときに選んだ壊せる物
	 * @param aimPosition 攻撃を始めるときに狙っていたワールド座標
	 * @return この攻撃で壊した場合true
	 */
	bool TryBreakTarget(GameObject* target, const DirectX::SimpleMath::Vector3& aimPosition) const;
	bool TryHit(GameObject* target) const;
	float GetHitTiming() const { return mHitTiming; }
	float GetAttackDuration() const { return mAttackDuration; }
	GameObject* GetChopTarget() const { return mChopTarget.Get(); }

	/**
	 * @brief 調理クリップのChopイベント（鉈が肉に当たった瞬間）で、Chop Targetから血を出させる
	 *
	 * プレイヤーへの攻撃の当たりはHit Timingの時間で決めているため、イベントでは扱わない。
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
};
