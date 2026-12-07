#pragma once
#include "Component.h"
#include "Interact/IAttackable.h"

/**
 * @brief プレイヤーの体力とダメージ処理を管理する
 */
class PlayerHealth : public Component, public IAttackable
{
	DECLARE_COMPONENT(PlayerHealth)

private:
	int mMaxHealth = 3;					//この回数被ダメしたら死亡			
	int mCurrentHealth = mMaxHealth;	//最大体力の読み込み前に評価されるため、StartRuntimeで合わせ直す
	bool mDeathRequested = false;
	bool mPlayerDeath = false;

	/**
	 * @brief 体力を0にし、プレイヤー操作停止と死亡カメラを一度だけ要求する
	 */
	void RequestDeath();

public:
	PlayerHealth(GameObject* owner, int updateOrder = 10);

	/**
	 * @brief Play開始時に、シーンデータやInspectorで設定した最大体力まで体力を戻す
	 *
	 * 更新順が小さいため、同じGameObjectで体力を参照するComponentより先に呼ばれる。
	 */
	void StartRuntime() override;

	bool TryReceiveAttack(GameObject& attacker) override;
	void TakeDamage();
	bool Heal(int amount);
	bool IsDead() const { return mCurrentHealth <= 0; }
	int GetCurrentHealth() const { return mCurrentHealth; }
	int GetMaxHealth() const { return mMaxHealth; }

};
