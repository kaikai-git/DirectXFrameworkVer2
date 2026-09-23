#include "PlayerHealth.h"
#include <algorithm>
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "PlayerMover.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerHealth::PlayerHealth(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterIntProperty("MaxHealth", "Max Health", mMaxHealth, 1.0f, 1, 5);
	RegisterIntProperty("CurrentHealth", "Current Health", mCurrentHealth, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);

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

/**
 * @brief 最大体力変更時に現在体力と確認用ゲージを一致させる
 */
void PlayerHealth::DebugComponent()
{
	Component::DebugComponent();
	// 最大体力を下げた場合も現在体力とゲージが範囲を超えないようにする。
	mCurrentHealth = std::clamp(mCurrentHealth, 0, mMaxHealth);
	const float healthRate = mMaxHealth > 0 ? static_cast<float>(mCurrentHealth) / mMaxHealth : 0.0f;
	ImGui::ProgressBar(healthRate);
}

/**
 * @brief 開始体力を初期化し、旧シーンで保存済みの体力にも対応する
 * @param compJson 読込元のComponent設定
 */
void PlayerHealth::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 旧シーンの開始体力は読み込めるようにし、新規保存では実行中の体力を持ち越さない。
	mCurrentHealth = std::clamp(compJson.value("CurrentHealth", mMaxHealth), 0, mMaxHealth);
}
