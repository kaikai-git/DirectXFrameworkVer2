#pragma once
#include "GameObject.h"

/** @brief 鉈が命中したときに、ダメージや破壊を受け付ける対象 */
class IAttackable
{
public:
	virtual ~IAttackable() = default;
	/** @return この接触で対象に攻撃を適用できた場合はtrue */
	virtual bool TryReceiveAttack(GameObject& attacker) = 0;

	/** @brief 子に当たり判定を持つ家具でも、最も近い親の受け手へ攻撃を届ける */
	static IAttackable* Find(const GameObject* target)
	{
		for (const GameObject* object = target; object; object = object->GetParent())
		{
			for (const std::unique_ptr<Component>& component : object->mComponents)
			{
				if (IAttackable* receiver = dynamic_cast<IAttackable*>(component.get())) return receiver;
			}
		}
		return nullptr;
	}
};
