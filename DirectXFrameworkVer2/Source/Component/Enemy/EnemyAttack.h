#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "GameObject/GameObjectReference.h"

class GameObject;
class Transform;
class WeaponHitbox;
/**
 * @brief 敵の攻撃範囲と命中時のダメージ適用を管理する
 *
 * 戦闘では命中を対象の受け手に渡し、調理ではChopのタイミングを指定の相手に通知する。
 */
class EnemyAttack : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(EnemyAttack)

private:
	float mAttackRange = 3.0f;							//攻撃範囲（水平距離）
	float mAttackHeightRange = 15.0f;					//攻撃できる足元の高さの差。段差や階段の上下は許し、床を挟んだ別の階は除く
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
	 * @brief 対象が攻撃の届く範囲にいるか調べる
	 *
	 * Transformの原点の高さはキャラクターごとに異なる（プレイヤーは足元より目線に近い）ため、
	 * 原点同士の3D距離ではなく、水平距離と足元の高さの差を分けて判定する。
	 * @param target 攻撃対象
	 * @return 水平距離がAttackRange以内で、足元の高さの差がAttackHeightRange以内ならtrue
	 */
	bool IsTargetInRange(GameObject* target) const;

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
	bool TryApplyWeaponHit(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition);
	float GetAttackPoseTimeout() const { return mAttackPoseTimeout; }
	GameObject* GetChopTarget() const { return mChopTarget.Get(); }

	/**
	 * @brief 調理クリップのChopイベント（鉈が肉に当たった瞬間）で、調理対象へ一撃を届ける
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
};
