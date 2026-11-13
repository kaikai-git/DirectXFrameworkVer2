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
	RegisterBoolProperty("PlayerDeath", "Player Death", mPlayerDeath, PropertyFlags::Debug);

}

void PlayerHealth::StartRuntime()
{
	// 現在の体力は保存しないため、メンバ初期化子で入る既定の最大体力のままだと、
	// シーンデータで最大体力を変えても開始時の体力が変わらない。読み込み後の最大体力で満タンにする。
	// Play開始時はシーンを読み直さないため、Edit中にInspectorで変えた最大体力もここで反映される。
	mCurrentHealth = mMaxHealth;
}

/**
 * @brief 体力を1減らし、体力が尽きた場合に死亡処理を要求する
 */
void PlayerHealth::TakeDamage()
{
	mCurrentHealth = (std::max)(mCurrentHealth - 1, 0);
	if (mCurrentHealth > 0)
	{
		return;
	}

	//0になったら死亡処理
	RequestDeath();
}

void PlayerHealth::RequestDeath()
{
	if (mDeathRequested)
	{
		return;
	}

	mCurrentHealth = 0;
	mDeathRequested = true;
	if (PlayerMover* playerMover = mOwner->GetComponent<PlayerMover>())
	{
		playerMover->SetEnabled(false);
	}
	//todoここで呼び出しはおかしい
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

