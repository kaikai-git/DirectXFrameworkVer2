#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <SimpleMath.h>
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
	 * @param attacker 攻撃したGameObject。壊れる音の発生元と、破片を飛ばす向きに使う
	 * @return この呼び出しで机を壊した場合true
	 */
	bool TryBreak(GameObject* attacker);

	void UpdateRuntime(float deltaTime) override;

private:
	/** @brief 破片1つ分の情報 */
	struct Fragment
	{
		GameObjectReference object;	//破片のGameObject。シーンの切り替えなどで先に消されても安全に扱えるようUUIDで持つ
		DirectX::SimpleMath::Vector3 localCenter;	//破片のモデルの中心（モデルの座標）。モデルの原点は机全体の原点にあるので、破片の中心とはずれている
		DirectX::SimpleMath::Vector3 localExtents;	//破片のモデルの箱の半分の大きさ。回転した破片の下端を床に合わせるのに使う
		DirectX::SimpleMath::Vector3 center;		//破片の中心のワールド座標。落下の計算は中心で行う
		DirectX::SimpleMath::Vector3 velocity;		//破片の速度
		DirectX::SimpleMath::Quaternion rotation;	//破片の向き
		float spin = 0.0f;							//X軸まわりに転がる速さ（1秒あたりのラジアン）
		bool isSettled = false;						//床に着いて止まったか
	};

	/**
	 * @brief 机と同じ位置・向き・大きさで破片を作り、殴られた方へ崩れるように初速を与える
	 * @param awayFromAttacker 攻撃者から机へ向かう水平な単位ベクトル。攻撃者が分からない場合は0
	 */
	void SpawnFragments(const DirectX::SimpleMath::Vector3& awayFromAttacker);

	std::vector<Fragment> mFragments;	//作った破片
	DirectX::SimpleMath::Vector3 mFragmentScale;	//破片の拡大率（机の拡大率と同じ）。床に置く計算と、動きの大きさに使う
	float mFloorY = 0.0f;		//破片を止める床の高さ
	float mFragmentAge = 0.0f;	//壊れてからの経過秒数。寿命が来たら破片を消す
	bool mIsBroken = false;	//既に破壊されているか
};
