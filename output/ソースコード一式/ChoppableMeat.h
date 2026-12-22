#pragma once
#include "BloodEmitter.h"
#include "Interact/IAttackable.h"

/** @brief 鉈を受けると、肉に設定した傷口から血を出す */
class ChoppableMeat : public BloodEmitter, public IAttackable
{
	DECLARE_COMPONENT(ChoppableMeat)

public:
	using BloodEmitter::BloodEmitter;

	/** @brief 一撃につき一度、攻撃元の位置に合わせて出血させる */
	bool TryReceiveAttack(GameObject& attacker) override
	{
		if (!IsEnabled()) return false;
		Bleed(attacker);
		return true;
	}
};
