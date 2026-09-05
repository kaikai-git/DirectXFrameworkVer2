#include "PlayerHealth.h"
#include <algorithm>
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "PlayerMover.h"

PlayerHealth::PlayerHealth(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "PlayerHealth";
}

void PlayerHealth::TakeDamage()
{
	mCurrentHealth = (std::max)(mCurrentHealth - 1, 0);
	if (mCurrentHealth > 0 || mDeathRequested)
	{
		return;
	}

	mDeathRequested = true;
	if (PlayerMover* playerMover = mOwner->GetComponent<PlayerMover>())
	{
		playerMover->SetEnable(false);
	}
	for (GameObject* child : mOwner->GetChildren())
	{
		if (FirstPersonCamera* camera = child ? child->GetComponent<FirstPersonCamera>() : nullptr)
		{
			camera->RequestDeathCamera();
			break;
		}
	}
}

bool PlayerHealth::Heal(int amount)
{
	if (amount <= 0 || IsDead() || mCurrentHealth >= mMaxHealth)
	{
		return false;
	}

	mCurrentHealth = (std::min)(mCurrentHealth + amount, mMaxHealth);
	return true;
}

void PlayerHealth::DebugComponent()
{
	ImGui::DragInt("Max Health", &mMaxHealth, 1, 1, 5);
	mCurrentHealth = std::clamp(mCurrentHealth, 0, mMaxHealth);
	ImGui::Text("Current Health: %d", mCurrentHealth);

	//体力ゲージ
	const float healthRate = mMaxHealth > 0 ? static_cast<float>(mCurrentHealth) / static_cast<float>(mMaxHealth) : 0.0f;
	ImGui::ProgressBar(healthRate);
}

void PlayerHealth::LoadComponent(const nlohmann::json& compJson)
{
	mMaxHealth = (std::max)(compJson.value("MaxHealth", mMaxHealth), 1);
	mCurrentHealth = std::clamp(compJson.value("CurrentHealth", mMaxHealth), 0, mMaxHealth);
}

nlohmann::json PlayerHealth::SaveComponent()
{
	return { { "Type", componentName }, { "MaxHealth", mMaxHealth }, { "CurrentHealth", mCurrentHealth } };
}
