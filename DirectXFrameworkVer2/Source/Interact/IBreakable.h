#pragma once
#include "IAttackable.h"
#include "Component.h"

/**
 * @brief 敵の攻撃で壊せる物に付けるインターフェース
 *
 * 攻撃する側は、壊せるかどうかを調べて壊す操作だけを使う。
 */
class IBreakable : public IAttackable
{
public:
	/**
	 * @brief 攻撃の対象にできる状態か調べる
	 * @return まだ壊せる場合true
	 */
	virtual bool CanBreak() const = 0;

	/**
	 * @brief 攻撃を受けて壊れる
	 * @param attacker 攻撃したGameObject。分からない場合はnullptr
	 * @return この呼び出しで壊した場合true
	 */
	virtual bool TryBreak(GameObject* attacker) = 0;

	/** @brief 攻撃を受けたら、その家具が持つ既存の破壊条件と処理を使う */
	bool TryReceiveAttack(GameObject& attacker) override
	{
		return CanBreak() && TryBreak(&attacker);
	}

	virtual ~IBreakable() = default;

	/**
	 * @brief 当たったGameObject、またはその親から、壊せる物を探す
	 *
	 * 探す処理なので、呼ぶ時点ではまだ壊せる物のインスタンスが分からないためstaticにしている。
	 * Colliderは子のGameObjectに置かれることがあるため、当たったGameObjectから親へたどり、最初に見つかったものを返す。
	 * @param hitObject レイなどで当たったGameObject。nullptrなら何も探さない
	 * @return 見つかった壊せる物。無ければnullptr
	 */
	static IBreakable* Find(const GameObject* hitObject)
	{
		for (const GameObject* object = hitObject; object; object = object->GetParent())
		{
			for (const std::unique_ptr<Component>& component : object->mComponents)
			{
				if (IBreakable* breakable = dynamic_cast<IBreakable*>(component.get()))
				{
					return breakable;
				}
			}
		}
		return nullptr;
	}
};
