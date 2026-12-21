#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "GameObject/GameObjectReference.h"

class GameObject;
class Transform;
class WeaponHitbox;
/**
 * @brief 敵がプレイヤーを掴めるか判定し、障害物の破壊と調理中の鉈の命中を管理する
 */
class EnemyAttack : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(EnemyAttack)

private:
	float mAttackRange = 3.0f;							//攻撃範囲（水平距離）
	float mChestHeight = 146.0f;						// Wardenのバインド姿勢での胸の高さ（モデル単位）
	bool mHasHitThisSwing = false;
	float mAttackPoseTimeout = 0.5f;	///< 描画した攻撃姿勢の再生時間が進まない場合、追跡に戻るまでの秒数
	// 調理中に鉈を振り下ろす相手（まな板の肉など）。調理クリップのChopイベントのたびに、この相手に鉈が下りたことを知らせる。
	GameObjectReference mChopTarget;

	/**
	 * @brief 敵の下半身の高さから、攻撃の届く距離までレイを飛ばす
	 * @param position レイを向けるワールド座標。高さは使わず、水平の向きだけを使う
	 * @return 最初に当たったGameObject。何にも当たらなければnullptr
	 */
	GameObject* FindAttackRayTarget(const DirectX::SimpleMath::Vector3& position) const;

	bool CanApplyWeaponContact(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition) const;

public:
	EnemyAttack(GameObject* owner, int updateOrder = 35);
	void StartRuntime()override;


	/**
	 * @brief 敵がプレイヤーを捉えることが出来るかを調べる
	 * @param target プレイヤー
	 * @return 敵とプレイヤーのコライダーが接触しているか
	 */
	bool CheackCanGrabPlayer(const GameObject& target) const;

	/**
	 * @brief 追いかけている位置との間にあり、攻撃が届く壊せる物（IBreakable）を探す
	 * @param pursuitPosition プレイヤーを最後に見た位置
	 * @return 最初に当たった物が壊せるものならそのオブジェクト、そうでなければnullptr
	 */
	GameObject* FindBlockingBreakable(const DirectX::SimpleMath::Vector3& pursuitPosition) const;
	/** @brief この振りで最初の有効な接触を受け付けられるようにする */
	void BeginSwing() { mHasHitThisSwing = false; }
	WeaponHitbox* GetWeaponHitbox() const;
	/**
	 * @brief 鉈が当たった障害物の破壊を試みる
	 * @param target 振り始めに選んだ障害物
	 * @param hitPosition 遮蔽判定に使うワールド空間の接触点
	 * @return 障害物を壊した場合はtrue
	 */
	bool TryApplyWeaponHit(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition);
	float GetAttackPoseTimeout() const { return mAttackPoseTimeout; }
	GameObject* GetChopTarget() const { return mChopTarget.Get(); }

	/**
	 * @brief 調理クリップのChopイベント（鉈が肉に当たった瞬間）で、調理対象へ一撃を届ける
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
};
