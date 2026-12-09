#include "PlayerHealth.h"
#include "BloodEmitter.h"
#include <algorithm>
#include "GameObject.h"
#include "Camera/FirstPersonCamera.h"
#include "PlayerMover.h"

/**
 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerHealth::PlayerHealth(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterIntProperty("MaxHealth", "最大体力", mMaxHealth, 1.0f, 1, 5);
	RegisterIntProperty("CurrentHealth", "現在の体力", mCurrentHealth, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterBoolProperty("PlayerDeath", "死亡フラグ", mPlayerDeath, PropertyFlags::Debug);

}

void PlayerHealth::StartRuntime()
{
	// 現在の体力は保存しないため、メンバ初期化子で入る既定の最大体力のままだと、
	// シーンデータで最大体力を変えても開始時の体力が変わらない。読み込み後の最大体力で満タンにする。
	// Play開始時はシーンを読み直さないため、Edit中にInspectorで変えた最大体力もここで反映される。
	mCurrentHealth = mMaxHealth;
}

/**
 * @brief 生存中のプレイヤーが鉈によるダメージを受け付ける
 * @details 致命傷を含め、今回の一撃で体力を減らしたときだけ自身の傷口から出血させる。
 */
bool PlayerHealth::TryReceiveAttack(GameObject& attacker)
{
	if (IsDead()) return false;
	TakeDamage();
	if (auto* blood = mOwner->GetComponent<BloodEmitter>(); blood && blood->IsEnabled())
	{
		blood->Bleed(attacker);
	}
	return true;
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
	if (FirstPersonCamera* camera = mOwner->GetComponentInChildren<FirstPersonCamera>())
	{
		camera->RequestDeathCamera();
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

