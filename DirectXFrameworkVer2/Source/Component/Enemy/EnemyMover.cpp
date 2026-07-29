#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "Navigation/NavigationSystem.h"
#include <iostream>


EnemyMover::EnemyMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyMover";

}

void EnemyMover::Start()
{
	transform = mOwner->GetComponent<Transform>();
}

void EnemyMover::Update(float deltaTime)
{
	UpdateNavigationPath(deltaTime);
	FollowNavigationPath(deltaTime);
}

void EnemyMover::Move(float deltaTime)
{
	//一旦X軸方向に移動
	Vector3 pos = transform->GetLocalPosition();
	pos.x += enemyWalkSpeed * deltaTime;
	transform->SetLocalPosition(pos);
}

/**
 * @brief 目的地を指定する
 *
 * @param gameObject 目的地
 */
void EnemyMover::SetDestination(GameObject* gameObject)
{
	destinationPos = gameObject? gameObject->GetComponent<Transform>(): nullptr;
	navigationPath.clear();
	currentWaypointIndex = 0;
	pathRecalculationTimer = 0.0f;
	hasNavigationPath = false;
	hasReportedPathResult = false;
	hasReportedMovement = false;
}

void EnemyMover::UpdateNavigationPath(float deltaTime)
{
	if (!transform || !destinationPos)
	{
		return;
	}

	pathRecalculationTimer -= deltaTime;
	const Vector3 targetPosition = destinationPos->GetLocalPosition();
	const bool targetMoved =
		(targetPosition - lastPathDestination).LengthSquared() >=
		pathDestinationMoveThreshold * pathDestinationMoveThreshold;

	if (pathRecalculationTimer > 0.0f && !targetMoved && hasNavigationPath)
	{
		return;
	}

	std::vector<Vector3> newPath;
	hasNavigationPath = NavigationSystem::GetInstance().FindPath(
		transform->GetLocalPosition(),
		targetPosition,
		newPath);

	if (hasNavigationPath)
	{
		navigationPath = std::move(newPath);
		currentWaypointIndex = navigationPath.size() > 1 ? 1 : 0;
	}
	else
	{
		navigationPath.clear();
		currentWaypointIndex = 0;
	}

	lastPathDestination = targetPosition;
	pathRecalculationTimer = pathRecalculationInterval;

	if (!hasReportedPathResult)
	{
		std::cout
			<< "[Navigation] Enemy path: "
			<< (hasNavigationPath ? "Found" : "Not Found")
			<< ", Waypoints: " << navigationPath.size()
			<< std::endl;
		if (!hasNavigationPath)
		{
			std::cout
				<< "[Navigation] Query error: "
				<< NavigationSystem::GetInstance().GetLastQueryError()
				<< std::endl;
		}
		hasReportedPathResult = true;
	}
}

void EnemyMover::FollowNavigationPath(float deltaTime)
{
	if (!transform || !hasNavigationPath || currentWaypointIndex >= navigationPath.size())
	{
		return;
	}

	Vector3 currentPosition = transform->GetLocalPosition();

	while (currentWaypointIndex < navigationPath.size())
	{
		const Vector3 toWaypoint = navigationPath[currentWaypointIndex] - currentPosition;
		if (toWaypoint.LengthSquared() >
			waypointArrivalDistance * waypointArrivalDistance)
		{
			break;
		}
		++currentWaypointIndex;
	}

	if (currentWaypointIndex >= navigationPath.size())
	{
		return;
	}

	Vector3 toWaypoint = navigationPath[currentWaypointIndex] - currentPosition;
	const float distance = toWaypoint.Length();
	if (distance <= 0.0001f)
	{
		return;
	}

	const float moveDistance = enemyWalkSpeed * deltaTime;
	if (moveDistance >= distance)
	{
		transform->SetLocalPosition(navigationPath[currentWaypointIndex]);
		++currentWaypointIndex;
		return;
	}

	toWaypoint /= distance;
	const Vector3 nextPosition = currentPosition + toWaypoint * moveDistance;
	transform->SetLocalPosition(nextPosition);

	if (!hasReportedMovement)
	{
		std::cout
			<< "[Navigation] Enemy movement started: ("
			<< currentPosition.x << ", " << currentPosition.y << ", " << currentPosition.z
			<< ") -> ("
			<< nextPosition.x << ", " << nextPosition.y << ", " << nextPosition.z
			<< ')'
			<< std::endl;
		hasReportedMovement = true;
	}
}

/**
 * @brief 目的地に向かう
 *
 */
void EnemyMover::UpdateMoveDestination(float deltaTime)
{
	if (!transform || !destinationPos)
	{
		return;
	}

	const Vector3 currentPos = transform->GetLocalPosition();
	Vector3 toDestination = destinationPos->GetLocalPosition() - currentPos;
	const float distance = toDestination.Length();

	//距離が十分小さいなら到着したとみなす
	if (distance <= 0.001f)
	{
		return;
	}

	const float moveDistance = enemyWalkSpeed * deltaTime;

	//目的地を通りすぎるなら目的地に直接置く
	if (moveDistance >= distance)
	{
		transform->SetLocalPosition(destinationPos->GetLocalPosition());
		return;
	}

	toDestination.Normalize();
	transform->SetLocalPosition(currentPos + toDestination * moveDistance);
}

void EnemyMover::DebugComponent()
{
	ImGui::DragFloat("WalkSpeed", &enemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat(
		"Path Recalculation Interval",
		&pathRecalculationInterval,
		0.05f,
		0.05f,
		5.0f);
	ImGui::Text("Navigation Path: %s", hasNavigationPath ? "Found" : "Not Found");
	ImGui::Text("Waypoints: %zu", navigationPath.size());

}

void EnemyMover::LoadComponent(const nlohmann::json& compJson)
{
	enemyWalkSpeed = compJson.value("WalkSpeed", enemyWalkSpeed);

}

nlohmann::json EnemyMover::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["WalkSpeed"] = enemyWalkSpeed;

	return compJson;
}
