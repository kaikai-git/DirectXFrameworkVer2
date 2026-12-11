#pragma once
#include "Component.h"
#include "IAnimationEventReceiver.h"
#include "GameObject/GameObjectReference.h"
#include <vector>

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
	std::vector<float> mHitRangeStarts;	///< 今回の攻撃でダメージを適用したHitbox区間の開始時刻
	float mAttackPoseTimeout = 0.5f;	///< 描画した攻撃姿勢の再生時間が進まない場合、追跡に戻るまでの秒数
	// 調理中に鉈を振り下ろす相手（まな板の肉など）。調理クリップのChopイベントのたびに、この相手に鉈が下りたことを知らせる。
	GameObjectReference mChopTarget;

	/**
	 * @brief 敵の下半身の高さから、攻撃の届く距離までレイを飛ばす
	 * @param position レイを向けるワールド座標。高さは使わず、水平の向きだけを使う
	 * @return 最初に当たったGameObject。何にも当たらなければnullptr
	 */
	GameObject* FindAttackRayTarget(const DirectX::SimpleMath::Vector3& position) const;

	/**
	 * @brief 対象と攻撃ポーズが有効で、胸から接触点までが遮られていないか調べる
	 * @param target 攻撃を開始したときに選んだ対象
	 * @param hitPosition 対象の表面上にあるワールド座標
	 * @return 刃の接触が対象まで届いているなら true
	 */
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
	 * @brief 追いかけている位置との間にあり、攻撃が届く壊せる物（IBreakable）を探す
	 * @param pursuitPosition プレイヤーを最後に見た位置
	 * @return 最初に当たった物が壊せるものならそのオブジェクト、そうでなければnullptr
	 */
	GameObject* FindBlockingBreakable(const DirectX::SimpleMath::Vector3& pursuitPosition) const;
	/** @brief 新しい攻撃クリップに入るとき、その中の各Hitbox区間が初回の接触を受け付けるようにする */
	void BeginSwing() { mHitRangeStarts.clear(); }
	WeaponHitbox* GetWeaponHitbox() const;
	/**
	 * @brief 遮蔽物に阻まれず対象に届いた攻撃を、Hitbox区間ごとに一度だけ適用する
	 * @param target 攻撃を受ける対象
	 * @param hitPosition 刃と対象が接触したワールド座標
	 * @param hitboxStart 計算済みポーズのHitbox区間の開始秒。区間を省略した呼び出しは一振りとして扱う
	 * @return 対象が今回の攻撃を受け付けたとき true
	 */
	bool TryApplyWeaponHit(GameObject* target, const DirectX::SimpleMath::Vector3& hitPosition, float hitboxStart = 0.0f);
	float GetAttackPoseTimeout() const { return mAttackPoseTimeout; }
	GameObject* GetChopTarget() const { return mChopTarget.Get(); }

	/**
	 * @brief 調理クリップのChopイベント（鉈が肉に当たった瞬間）で、調理対象へ一撃を届ける
	 * @param info 発火したイベント
	 */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
};
