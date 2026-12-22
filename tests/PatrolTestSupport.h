#pragma once

#include "Component/Enemy/PatrolPointComponent.h"
#include "Component/Enemy/PatrolRouteComponent.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "SceneManager.h"
#include "Transform.h"
#include "TestSupport.h"

#include <string>
#include "RuntimeTestSupport.h"

/**
 * @brief 敵の周りのNavMesh上に巡回地点を作り、敵の巡回経路へ登録する
 *
 * 本番シーンの敵に巡回地点が配置されていなくても、巡回へ移った後の動きを検証できるようにする。
 * 敵のPatrolRouteComponentはAIの開始時に取得されるため、Componentそのものは呼び出し側がPlay開始前に追加しておく。
 * @param enemy 巡回させる敵。PatrolRouteComponentを持っていること
 * @param pointCount 作る地点の数
 */
inline void AddPatrolPointsAroundEnemy(GameObject* enemy, int pointCount)
{
	PatrolRouteComponent* route = enemy->GetComponent<PatrolRouteComponent>();
	Require(route != nullptr, "Enemy must have a PatrolRouteComponent before Play starts");

	const DirectX::SimpleMath::Vector3 enemyPosition = enemy->GetTransform()->GetWorldPosition();
	int createdCount = 0;
	// ランダムに選んだ地点が敵の足元に近すぎると、到着済みとみなされて歩かないため、離れた地点が出るまで選び直す。
	for (int attempt = 0; attempt < 200 && createdCount < pointCount; ++attempt)
	{
		DirectX::SimpleMath::Vector3 position;
		if (!NavigationSystem::GetInstance().FindRandomPointAround(enemyPosition, 60.0f, position))
		{
			continue;
		}

		DirectX::SimpleMath::Vector3 gap = position - enemyPosition;
		gap.y = 0.0f;
		if (gap.Length() < 15.0f)
		{
			continue;
		}

		GameObject* pointObject = GameObject::Instantiate("TestPatrolPoint" + std::to_string(createdCount));
		pointObject->GetTransform()->SetLocalPosition(position);
		pointObject->AddComponent<PatrolPointComponent>();
		route->AddPoint(pointObject);
		++createdCount;
	}
	Require(createdCount == pointCount, "Patrol points must be placed on the NavMesh around the enemy");

	// 生成したGameObjectは次のシーン更新まで保留されており、それまではUUIDで探しても見つからない。
	// 経路は地点をUUIDで参照するため、ここでシーンへ登録させて、巡回がすぐに地点を見つけられるようにする。
	SceneManager& manager = SceneManager::GetInstance();
	Scene* scene = manager.GetCurrentScene();
	Require(scene != nullptr, "Scene must exist to register the patrol points");
	if (manager.IsRuntimeSession())
	{
		StepRuntime(scene, 0.0f);
	}
	else
	{
		scene->StartEditor();
	}
	for (std::size_t index = 0; index < route->GetPointCount(); ++index)
	{
		Require(route->GetPoint(index) != nullptr, "Patrol points must be usable right after they are placed");
	}
}
