#include "EnemyAttack.h"
#include "GameObject.h"
#include "Transform.h"
#include "Player/PlayerHealth.h"
#include <algorithm>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAttack::EnemyAttack(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("AttackRange", "Attack Range", mAttackRange, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("AttackDuration", "Attack Duration", mAttackDuration, 0.01f, 0.01f, 10.0f);
	RegisterFloatProperty("HitTiming", "HitTiming", mHitTiming, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);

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

/**
 * @brief 共通設定と、現在の攻撃時間に依存するヒット時刻の編集を行う
 */
void EnemyAttack::DebugComponent()
{
	Component::DebugComponent();
	// ヒット時刻が攻撃の終了より後にならないよう、現在の攻撃時間を上限にする。
	ImGui::DragFloat("Hit Timing", &mHitTiming, 0.01f, 0.0f, mAttackDuration);
	mHitTiming = std::clamp(mHitTiming, 0.0f, mAttackDuration);
}

/**
 * @brief 攻撃時間の読込後に依存するヒット時刻の上限を補正する
 * @param compJson 読込元のComponent設定
 */
void EnemyAttack::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 攻撃時間を読み込んだ後で、ヒット時刻の依存制約を解決する。
	mHitTiming = std::clamp(mHitTiming, 0.0f, mAttackDuration);
}
