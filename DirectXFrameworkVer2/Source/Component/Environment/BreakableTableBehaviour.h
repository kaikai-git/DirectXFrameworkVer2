#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <vector>

/**
 * @brief敵の攻撃で壊れる机
 */
class BreakableTableBehaviour : public Component
{
	DECLARE_COMPONENT(BreakableTableBehaviour)

public:
	BreakableTableBehaviour(GameObject* owner, int updateOrder = 100);

	/**
	 * @brief 敵が攻撃の対象にできる状態か調べる
	 * @return まだ壊れておらず、机と箱の当たり判定が有効ならtrue
	 */
	bool CanBreak() const;

	/**
	 * @brief 机を壊して通れるようにし、元の机を破片に入れ替えて、土ぼこりと壊れる音を出す
	 * @param attacker 攻撃したGameObject。壊れる音の発生元に使う
	 * @return この呼び出しで机を壊した場合true
	 */
	bool TryBreak(GameObject* attacker);

private:
	/** @brief 破片1つ分の情報 */
	struct Fragment
	{
		GameObjectReference object;	//破片のGameObject。シーンの切り替えなどで先に消されても安全に扱えるようUUIDで持つ
	};

	/** @brief 机と同じ位置・向き・大きさで破片を作り、元の机と入れ替える */
	void SpawnFragments();

	std::vector<Fragment> mFragments;	//作った破片
	bool mIsBroken = false;	//既に破壊されているか
};
