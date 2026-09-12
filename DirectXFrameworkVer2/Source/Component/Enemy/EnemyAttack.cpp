#include "EnemyAttack.h"
#include "GameObject.h"
#include "Transform.h"
#include "Player/PlayerHealth.h"
#include <algorithm>

EnemyAttack::EnemyAttack(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyAttack";
}

void EnemyAttack::Start()
{
	
	enemyTransform = mOwner->GetComponent<Transform>();
	if (!enemyTransform)
	{
		std::cerr << "EnemyAttack : enemyTransform is Null " << std::endl;
		return;
	}
//	Transform* targetTransform =  target->GetComponent<Transform>();
}

/**
 * @brief	プレイヤーが攻撃範囲内にいるか調べる
 *
 * @param target
 * @return 
 */
bool EnemyAttack::IsTargetInRange(GameObject* target) const
{
	Transform* targetTransform =  target->GetComponent<Transform>();
	if (!targetTransform) return false;
	return (targetTransform->GetWorldPosition() - enemyTransform->GetWorldPosition()).LengthSquared() <= mAttackRange * mAttackRange;
}

/**
 * @brief ターゲットに攻撃を行ってみる
 *
 * @param target
 * @return 
 */
bool EnemyAttack::TryHit(GameObject* target) const
{
	if (!IsTargetInRange(target)) return false;
	PlayerHealth* health = target->GetComponent<PlayerHealth>();
	if (!health || health->IsDead()) return false;
	health->TakeDamage();
	return true;
}

void EnemyAttack::DebugComponent()
{
	ImGui::DragFloat("Attack Range", &mAttackRange, 0.1f, 0.1f, 100.0f);
	ImGui::DragFloat("Hit Timing", &mHitTiming, 0.01f, 0.0f, mAttackDuration);
	ImGui::DragFloat("Attack Duration", &mAttackDuration, 0.01f, 0.01f, 10.0f);
	mHitTiming = std::clamp(mHitTiming, 0.0f, mAttackDuration);
}

void EnemyAttack::LoadComponent(const nlohmann::json& compJson)
{
	mAttackRange = (std::max)(compJson.value("AttackRange", mAttackRange), 0.1f);
	mAttackDuration = (std::max)(compJson.value("AttackDuration", mAttackDuration), 0.01f);
	mHitTiming = std::clamp(compJson.value("HitTiming", mHitTiming), 0.0f, mAttackDuration);
}

nlohmann::json EnemyAttack::SaveComponent()
{
	return { { "Type", componentName }, { "AttackRange", mAttackRange }, { "HitTiming", mHitTiming }, { "AttackDuration", mAttackDuration } };
}
