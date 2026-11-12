#pragma once
#include "Component.h"

class GameObject;
class Transform;
/**
 * @brief 敵の攻撃範囲、威力、攻撃時間とダメージ適用を管理する
 */
class EnemyAttack : public Component
{
	DECLARE_COMPONENT(EnemyAttack)

private:
	float mAttackRange = 3.0f;							//攻撃範囲（水平距離）
	float mAttackHeightRange = 15.0f;					//攻撃できる足元の高さの差。段差や階段の上下は許し、床を挟んだ別の階は除く
	float mHitTiming = 64.0f / 60.0f;							//攻撃ステートに入って攻撃判定が出る時間
	float mAttackDuration = 2.5f;						//ステートを抜ける時間

public:
	EnemyAttack(GameObject* owner, const int& updateOrder = 35);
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
	bool TryHit(GameObject* target) const;
	float GetHitTiming() const { return mHitTiming; }
	float GetAttackDuration() const { return mAttackDuration; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
};
