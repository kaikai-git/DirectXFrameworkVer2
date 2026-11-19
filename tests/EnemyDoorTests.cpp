#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyDoorHandler.h"
#include "Component/Enemy/EnemyMover.h"
#include "Component/Environment/DoorBehaviour.h"
#include "Component/NavMesh/NavMeshAgent.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;

	/** @brief ドアと、その戸口を挟んだ両側のNavMesh上の点 */
	struct DoorSides
	{
		DoorBehaviour* door = nullptr;
		DirectX::BoundingOrientedBox closedBox;
		Vector3 nearPoint;	// 戸口の手前側の点
		Vector3 farPoint;	// 戸口の向こう側の点
	};

	/**
	 * @brief ドアの閉じた位置の板の面の法線（戸口を通り抜ける向き）を求める
	 * @param closedBox ドアの閉じた位置の箱
	 * @return 水平な単位ベクトル
	 */
	Vector3 DoorNormal(const DirectX::BoundingOrientedBox& closedBox)
	{
		const Quaternion orientation(closedBox.Orientation);
		Vector3 normal = Vector3::Transform(Vector3::UnitZ, orientation);
		if (closedBox.Extents.x < closedBox.Extents.z)
		{
			normal = Vector3::Transform(Vector3::UnitX, orientation);
		}
		normal.y = 0.0f;
		normal.Normalize();
		return normal;
	}

	/**
	 * @brief 戸口を挟んだ両側に、ドアの回る範囲より外の点を置き、NavMesh上へ合わせる
	 * @param door 調べるドア
	 * @param outSides 求めた点の格納先
	 * @return 両側ともNavMesh上の点が見つかった場合true
	 */
	bool FindDoorSides(DoorBehaviour* door, DoorSides& outSides)
	{
		outSides.door = door;
		if (!door->TryGetClosedWorldBox(outSides.closedBox))
		{
			return false;
		}
		// ドアの幅より外まで離し、通り抜けた敵がドアを閉められる位置まで歩かせる。
		const float doorWidth = 2.0f * (std::max)(outSides.closedBox.Extents.x, outSides.closedBox.Extents.z);
		const float offset = doorWidth + 10.0f;
		const Vector3 center(outSides.closedBox.Center);
		const Vector3 normal = DoorNormal(outSides.closedBox);
		dtPolyRef polyRef = 0;
		auto& navigation = NavigationSystem::GetInstance();
		return navigation.FindNearestPoint(center + normal * offset, outSides.nearPoint, polyRef) &&
			navigation.FindNearestPoint(center - normal * offset, outSides.farPoint, polyRef);
	}

	/**
	 * @brief 経路の折れ線が、ドアの閉じた位置の板を横切るか調べる
	 * @param path 経路の通過地点
	 * @param closedBox ドアの閉じた位置の箱
	 * @return 横切る場合true
	 */
	bool PathCrossesDoor(const std::vector<Vector3>& path, const DirectX::BoundingOrientedBox& closedBox)
	{
		for (size_t index = 1; index < path.size(); ++index)
		{
			Vector3 segment = path[index] - path[index - 1];
			segment.y = 0.0f;
			const float length = segment.Length();
			if (length <= 0.0f)
			{
				continue;
			}
			segment /= length;
			const Vector3 origin(path[index - 1].x, closedBox.Center.y, path[index - 1].z);
			float hitDistance = 0.0f;
			if (closedBox.Intersects(origin, segment, hitDistance) && hitDistance <= length)
			{
				return true;
			}
		}
		return false;
	}

	/** @brief シーンのドアをすべて集める */
	std::vector<DoorBehaviour*> CollectDoors(Scene* scene)
	{
		std::vector<DoorBehaviour*> doors;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (DoorBehaviour* door = object->GetComponent<DoorBehaviour>())
			{
				doors.push_back(door);
			}
		}
		return doors;
	}

	/**
	 * @brief 焼き直したNavMeshで、開いているドアの戸口は通れて、板で塞がれたドアの戸口は通らないことを確かめる
	 * @param doors シーンのドア
	 */
	void TestDoorwayPaths(const std::vector<DoorBehaviour*>& doors)
	{
		int lockedCount = 0;
		for (DoorBehaviour* door : doors)
		{
			DoorSides sides;
			const std::string name = door->GetOwner()->GetName() + " (" + door->GetOwner()->GetUUID() + ")";
			if (!FindDoorSides(door, sides))
			{
				// 屋外へ出る玄関のように、片側にNavMeshが無いドアは戸口の経路を確かめられない。
				std::cout << "skip doorway path (no NavMesh on both sides): " << name << '\n';
				continue;
			}

			std::vector<Vector3> path;
			const bool found = NavigationSystem::GetInstance().FindPath(sides.nearPoint, sides.farPoint, path);
			const bool crosses = found && PathCrossesDoor(path, sides.closedBox);
			std::cout << "doorway " << name << " locked=" << door->IsLocked() << " found=" << found << " crosses=" << crosses << '\n';
			if (door->IsLocked())
			{
				++lockedCount;
				Require(!crosses, "A path must not go through a barricaded doorway: " + name);
				continue;
			}
			Require(found && crosses, "A path must go through an open doorway: " + name);
		}
		std::cout << "locked doorways checked: " << lockedCount << '\n';
	}

	/**
	 * @brief ドアを施錠すると戸口が通行止めになって迂回し、解除するとまた通れることを確かめる
	 *
	 * 玄関は戸口の外側にNavMeshがつながっておらず、板を外しても屋外へは出られないため、普通のドアを一時的に施錠して確かめる。
	 * @param doors シーンのドア
	 */
	void TestBlockAndUnblockDoorway(const std::vector<DoorBehaviour*>& doors)
	{
		for (DoorBehaviour* door : doors)
		{
			DoorSides sides;
			if (door->IsLocked() || !FindDoorSides(door, sides))
			{
				continue;
			}
			door->SetLocked(true);
			std::vector<Vector3> blockedPath;
			const bool foundBlocked = NavigationSystem::GetInstance().FindPath(sides.nearPoint, sides.farPoint, blockedPath);
			Require(!foundBlocked || !PathCrossesDoor(blockedPath, sides.closedBox), "Locking a door must block its doorway");

			door->SetLocked(false);
			std::vector<Vector3> path;
			const bool found = NavigationSystem::GetInstance().FindPath(sides.nearPoint, sides.farPoint, path);
			Require(found && PathCrossesDoor(path, sides.closedBox), "Unlocking a door must let paths through its doorway again");
			std::cout << "block/unblock " << door->GetOwner()->GetUUID() << ": blockedFound=" << foundBlocked << " reopened=" << found << '\n';
		}
	}

	/**
	 * @brief 巡回中の敵が経路の先の閉じたドアの前で止まって開け、通り抜けた後に閉めることを確かめる
	 * @param scene Play中のAlphaScene
	 * @param doors シーンのドア
	 */
	void TestEnemyOpensAndClosesDoor(Scene* scene, const std::vector<DoorBehaviour*>& doors)
	{
		GameObject* enemy = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object->GetComponent<EnemyDoorHandler>())
			{
				enemy = object;
				break;
			}
		}
		Require(enemy != nullptr, "AlphaScene enemy must have an EnemyDoorHandler");
		auto* ai = enemy->GetComponent<EnemyAIController>();
		auto* mover = enemy->GetComponent<EnemyMover>();
		auto* agent = enemy->GetComponent<NavMeshAgent>();
		auto* handler = enemy->GetComponent<EnemyDoorHandler>();

		// 戸口の両側にNavMeshがある、施錠されていないドアで確かめる。
		DoorSides sides;
		bool hasDoor = false;
		for (DoorBehaviour* door : doors)
		{
			if (!door->IsLocked() && FindDoorSides(door, sides))
			{
				hasDoor = true;
				break;
			}
		}
		Require(hasDoor, "AlphaScene must have an unlocked door with NavMesh on both sides");

		// 巡回させてからAIの判断を止め、決めた目的地へ歩かせる。止めてもステートは巡回のまま残る。
		ai->ForcePatrol();
		ai->SetEnabled(false);
		Require(ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy must be patrolling");
		enemy->GetTransform()->SetWorldPosition(sides.nearPoint);
		scene->UpdateRuntime(0.0f);
		Require(mover->SetDestination(sides.farPoint), "Enemy must find a path through the doorway");
		Require(std::fabs(sides.door->GetOpenAngle()) < 1.0f, "Door must start closed");

		bool sawOpening = false;
		bool pausedAtDoor = false;
		float maxOpenAngle = 0.0f;
		bool sawClosing = false;
		const int frames = static_cast<int>(25.0f / FrameTime);
		for (int frame = 0; frame < frames; ++frame)
		{
			scene->UpdateRuntime(FrameTime);
			const EnemyDoorHandler::DoorAction action = handler->GetDoorAction();
			if (action == EnemyDoorHandler::DoorAction::Opening)
			{
				sawOpening = true;
				pausedAtDoor = pausedAtDoor || agent->IsPaused();
			}
			if (action == EnemyDoorHandler::DoorAction::Closing)
			{
				sawClosing = true;
			}
			maxOpenAngle = (std::max)(maxOpenAngle, std::fabs(sides.door->GetOpenAngle()));
			// 閉め終えて歩き出したら確かめ終える。
			if (sawClosing && action == EnemyDoorHandler::DoorAction::None)
			{
				break;
			}
		}

		const Vector3 enemyPosition = enemy->GetTransform()->GetWorldPosition();
		const Vector3 normal = DoorNormal(sides.closedBox);
		const float startSide = (sides.nearPoint - Vector3(sides.closedBox.Center)).Dot(normal);
		const float endSide = (enemyPosition - Vector3(sides.closedBox.Center)).Dot(normal);
		std::cout << "enemy door: opening=" << sawOpening << " paused=" << pausedAtDoor << " maxAngle=" << maxOpenAngle
			<< " closing=" << sawClosing << " finalAngle=" << sides.door->GetOpenAngle()
			<< " startSide=" << startSide << " endSide=" << endSide << '\n';
		Require(sawOpening && pausedAtDoor, "Enemy must stop at the closed door to open it");
		Require(maxOpenAngle >= 70.0f, "Enemy must open the door wide enough to pass");
		Require(startSide * endSide < 0.0f, "Enemy must pass through the doorway");
		Require(sawClosing, "Patrolling enemy must turn back to close the door it opened");
		Require(std::fabs(sides.door->GetOpenAngle()) < 1.0f, "Patrolling enemy must close the door behind it");
		ai->SetEnabled(true);
	}
}

int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		// 板で打ち付けたドアの施錠はPlay開始時に決まるため、Playを始めてから確かめる。
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		scene->UpdateRuntime(0.0f);
		scene->UpdateRuntime(0.0f);
		Require(NavigationSystem::GetInstance().IsReady(), "NavMesh must be loaded");

		const std::vector<DoorBehaviour*> doors = CollectDoors(scene);
		Require(doors.size() == 5, "AlphaScene must contain five doors");
		TestDoorwayPaths(doors);
		TestBlockAndUnblockDoorway(doors);
		TestEnemyOpensAndClosesDoor(scene, doors);

		manager.Uninit();
		std::cout << "PASS: doorway paths, barricaded doorway detour, block and unblock, enemy opens and closes a door while patrolling\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
