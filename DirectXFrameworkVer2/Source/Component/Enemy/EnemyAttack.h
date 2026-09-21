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
	float mAttackRange = 3.0f;							//攻撃範囲
	float mHitTiming = 0.35f;							//攻撃ステートに入って攻撃判定が出る時間
	float mAttackDuration = 0.8f;						//ステートを抜ける時間

	Transform* enemyTransform = nullptr;
public:
	EnemyAttack(GameObject* owner, const int& updateOrder = 35);
	void Start()override;
	bool IsTargetInRange(GameObject* target) const;
	bool TryHit(GameObject* target) const;
	float GetHitTiming() const { return mHitTiming; }
	float GetAttackDuration() const { return mAttackDuration; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
