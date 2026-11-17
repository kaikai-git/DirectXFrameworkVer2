#include "CapsuleCollider.h"
#include "Enemy/EnemyAttack.h"
#include "GameObject.h"
#include "Renderer.h"
#include "TestSupport.h"
#include "Transform.h"
#include <exception>
#include <iostream>

using DirectX::SimpleMath::Vector3;

namespace
{
	// AlphaSceneの敵の位置。原点は足元にある。
	const Vector3 EnemyPosition(62.44f, -10.0f, 155.0f);
	// AlphaSceneのプレイヤーは、原点が足元より12.15上にある（カプセル中心2.5、高さ29.3）。
	// 同じ床に立ったときの原点同士の高さの差は、敵の足元との0.5のずれを含めて11.65になり、攻撃範囲11.4より大きい。
	constexpr float SameFloorOriginHeight = 11.65f;
	// 床を挟んだ上下の階を想定した高さの差。
	constexpr float FloorSeparation = 40.0f;
}

/**
 * @brief 敵の攻撃範囲の判定を、AlphaSceneと同じ寸法のプレイヤーと敵で検証する
 * @return すべての検査に成功した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");

		GameObject enemy;
		enemy.GetTransform()->SetLocalScale(0.154f, 0.154f, 0.154f);
		enemy.GetTransform()->SetWorldPosition(EnemyPosition);
		enemy.AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 105.0f}, {"z", 0.0f}}}, {"Height", 210.0f}, {"Radius", 25.0f}});
		auto* attack = enemy.AddComponent<EnemyAttack>();
		attack->LoadComponent({{"AttackRange", 11.4f}});

		GameObject player;
		player.AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 29.3f}, {"Radius", 3.2f}});
		const auto placePlayer = [&](const Vector3& offset)
		{
			player.GetTransform()->SetWorldPosition(EnemyPosition + offset);
		};

		// 原点同士の3D距離（約12.7）では範囲外になる位置でも、同じ床で水平に近ければ攻撃できる。
		placePlayer(Vector3(0.0f, SameFloorOriginHeight, 5.0f));
		Require(attack->IsTargetInRange(&player), "Player on the same floor within horizontal reach must be attackable");

		placePlayer(Vector3(0.0f, SameFloorOriginHeight, 12.0f));
		Require(!attack->IsTargetInRange(&player), "Player beyond the horizontal reach must not be attackable");

		// 水平に重なっていても、床を挟んだ上下の階にいる相手には届かない。
		placePlayer(Vector3(0.0f, SameFloorOriginHeight + FloorSeparation, 0.0f));
		Require(!attack->IsTargetInRange(&player), "Player on the floor above must not be attackable");
		placePlayer(Vector3(0.0f, SameFloorOriginHeight - FloorSeparation, 0.0f));
		Require(!attack->IsTargetInRange(&player), "Player on the floor below must not be attackable");

		Require(!attack->IsTargetInRange(nullptr), "Missing target must not be attackable");

		std::cout << "EnemyAttackTests PASS\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "EnemyAttackTests FAIL: " << e.what() << '\n';
		return 1;
	}
}
