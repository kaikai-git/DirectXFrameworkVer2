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

public:
	PlayerHealth(GameObject* owner, const int& updateOrder = 10);
	void TakeDamage();
	bool Heal(int amount);
	bool IsDead() const { return mCurrentHealth <= 0; }
	int GetCurrentHealth() const { return mCurrentHealth; }
	int GetMaxHealth() const { return mMaxHealth; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
