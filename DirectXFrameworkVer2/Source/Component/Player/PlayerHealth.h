#pragma once
#include "Component.h"

/**
 * @brief プレイヤーの体力とダメージ処理を管理する
 */
class PlayerHealth : public Component
{
	DECLARE_COMPONENT(PlayerHealth)

private:
	int mMaxHealth = 3;					//この回数被ダメしたら死亡			
	int mCurrentHealth = mMaxHealth;
	bool mDeathRequested = false;
	bool mPlayerDeath = false;

	/**
	 * @brief 体力を0にし、プレイヤー操作停止と死亡カメラを一度だけ要求する
	 */
	void RequestDeath();

public:
	PlayerHealth(GameObject* owner, const int& updateOrder = 10);
	void TakeDamage();
	bool Heal(int amount);
	bool IsDead() const { return mCurrentHealth <= 0; }
	int GetCurrentHealth() const { return mCurrentHealth; }
	int GetMaxHealth() const { return mMaxHealth; }

};
