#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include <vector>

class Transform;

/**
 * @brief 敵の移動を扱うクラス
 */
class EnemyMover : public Component
{
public:
	EnemyMover(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;

	void SetDestination(GameObject* gameObject);

	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	float enemyWalkSpeed = 5.0f;
	Transform* transform = nullptr;
	void Move(float deltaTime);
	void UpdateMoveDestination(float deltaTime);
	void UpdateNavigationPath(float deltaTime);
	void FollowNavigationPath(float deltaTime);

	Transform* destinationPos = nullptr;
	std::vector<DirectX::SimpleMath::Vector3> navigationPath;
	std::size_t currentWaypointIndex = 0;
	DirectX::SimpleMath::Vector3 lastPathDestination =
		DirectX::SimpleMath::Vector3::Zero;
	float pathRecalculationTimer = 0.0f;
	float pathRecalculationInterval = 0.5f;
	float pathDestinationMoveThreshold = 1.0f;
	float waypointArrivalDistance = 0.25f;
	bool hasNavigationPath = false;
	bool hasReportedPathResult = false;
	bool hasReportedMovement = false;
};

