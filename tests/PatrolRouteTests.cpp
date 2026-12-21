#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyHearing.h"
#include "Component/Enemy/EnemyMover.h"
#include "Component/Enemy/PatrolPointComponent.h"
#include "Component/Enemy/PatrolRouteComponent.h"
#include "Component/NavMesh/NavMeshAgent.h"
#include "Component/Enemy/EnemyTouch.h"
#include "Physics/ITouchReceiver.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundEmitRequest.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	constexpr float TableTopHeight = 12.0f;
	// 巡回ステートが「すでに地点に居る」とみなす距離より少し広く取り、到着位置の誤差を許す。
	constexpr float ArrivalTolerance = 2.0f;

	/** @brief 検証に使う敵のComponentのフィクスチャ */
	struct EnemyParts
	{
		GameObject* object = nullptr;
		EnemyAIController* ai = nullptr;
		EnemyMover* mover = nullptr;
		NavMeshAgent* agent = nullptr;
		PatrolRouteComponent* route = nullptr;

		/**
		 * @brief 実際の更新順と同じく、AIの判断、旋回と速度の決定、経路に沿った移動の順に1フレーム進める
		 * @param deltaTime 経過時間
		 */
		void Update(float deltaTime) const
		{
			StepRuntime(ai, deltaTime);
			StepRuntime(mover, deltaTime);
			StepRuntime(agent, deltaTime);
		}
	};

	/**
	 * @brief 三角形を2枚並べた水平な四角形を、NavMeshの入力形状へ追加する
	 * @param minimum X・Zの最小側の角
	 * @param maximum X・Zの最大側の角
	 * @param height 面の高さ
	 * @param vertices 頂点の追加先
	 * @param indices インデックスの追加先
	 */
	void AppendNavQuad(const Vector2& minimum, const Vector2& maximum, float height, std::vector<float>& vertices, std::vector<int>& indices)
	{
		const int first = static_cast<int>(vertices.size() / 3);
		const float corners[4][2] = { { minimum.x, minimum.y }, { minimum.x, maximum.y }, { maximum.x, maximum.y }, { maximum.x, minimum.y } };
		for (const float (&corner)[2] : corners)
		{
			vertices.insert(vertices.end(), { corner[0], height, corner[1] });
		}
		// Recastは上向きの面だけを歩行可能とするため、上から見て法線が+Yになる順に並べる。
		indices.insert(indices.end(), { first, first + 1, first + 2, first, first + 2, first + 3 });
	}

	/** @brief 歩ける床と、床とつながらないテーブルの上面を持つNavMeshを作る */
	void BuildNavigation()
	{
		std::vector<float> vertices;
		std::vector<int> indices;
		AppendNavQuad(Vector2(-90.0f, -90.0f), Vector2(90.0f, 90.0f), 0.0f, vertices, indices);
		// テーブルの上面も歩行可能な面として焼かれるが、床とはつながらないため経路は作れない。
		AppendNavQuad(Vector2(-50.0f, -10.0f), Vector2(-30.0f, 10.0f), TableTopHeight, vertices, indices);
		NavigationBuildSetting settings{};
		settings.cellSize = 0.5f;
		settings.cellHeight = 0.2f;
		Require(NavigationSystem::GetInstance().Build(vertices, indices, settings), "Fixture navigation must build");
	}

	/**
	 * @brief 巡回地点を作る
	 * @param name GameObjectの名前
	 * @param position 地点のワールド座標
	 * @param waitTime 到着後の待機時間
	 * @return 作成した巡回地点
	 */
	PatrolPointComponent* MakePoint(const std::string& name, const Vector3& position, float waitTime)
	{
		GameObject* object = GameObject::Instantiate(name);
		object->GetTransform()->SetLocalPosition(position);
		PatrolPointComponent* point = object->AddComponent<PatrolPointComponent>();
		point->LoadComponent({ { "WaitTime", waitTime } });
		return point;
	}

	/**
	 * @brief 巡回経路を持つ敵を作り、指定した地点を順に登録して開始する
	 * @param scene テストシーン
	 * @param start 敵の開始位置
	 * @param points 巡回順に登録する地点。nullptrは未設定の参照として登録する
	 * @param hasRoute falseの場合はPatrolRouteComponentを付けない
	 * @return 作成した敵のComponentのフィクスチャ
	 */
	EnemyParts SpawnEnemy(Scene* scene, const Vector3& start, const std::vector<PatrolPointComponent*>& points, bool hasRoute = true)
	{
		EnemyParts enemy;
		enemy.object = GameObject::Instantiate("Enemy");
		enemy.object->GetTransform()->SetLocalPosition(start);
		enemy.agent = enemy.object->AddComponent<NavMeshAgent>();
		enemy.mover = enemy.object->AddComponent<EnemyMover>();
		enemy.object->AddComponent<EnemyHearing>();
		enemy.object->AddComponent<EnemyTouch>();
		if (hasRoute)
		{
			enemy.route = enemy.object->AddComponent<PatrolRouteComponent>();
			for (PatrolPointComponent* point : points)
			{
				enemy.route->AddPoint(point ? point->GetOwner() : nullptr);
			}
		}
		enemy.ai = enemy.object->AddComponent<EnemyAIController>();
		// 検証を短くするため歩く速さだけを上げる。経路や状態遷移には影響しない。
		enemy.mover->LoadComponent({ { "WalkSpeed", 40.0f } });
		scene->StartEditor();
		enemy.object->StartRuntime();
		return enemy;
	}

	/**
	 * @brief 敵と地点の水平距離を求める
	 * @param enemy 敵
	 * @param point 巡回地点
	 * @return 高さの差を除いた距離
	 */
	float HorizontalDistance(const EnemyParts& enemy, const PatrolPointComponent* point)
	{
		Vector3 gap = enemy.object->GetTransform()->GetWorldPosition() - point->GetPosition();
		gap.y = 0.0f;
		return gap.Length();
	}

	/**
	 * @brief 巡回を進め、目指す地点の番号が切り替わるたびに、切り替わる直前に居た地点を記録する
	 *
	 * 番号が次へ進んだ時点で敵が居た場所を調べることで、その地点へ実際に歩いて到着してから次へ向かったことを確かめる。
	 * @param enemy 敵
	 * @param points 経路に登録した地点。番号から地点を引くために使う
	 * @param frameCount 進めるフレーム数
	 * @param name 失敗メッセージに付ける検証名
	 * @return 立ち寄った地点の番号を、立ち寄った順に並べたもの
	 */
	std::vector<std::size_t> RecordVisits(const EnemyParts& enemy, const std::vector<PatrolPointComponent*>& points, int frameCount, const std::string& name)
	{
		std::vector<std::size_t> visits;
		std::size_t previousIndex = enemy.route->GetCurrentIndex();
		for (int frame = 0; frame < frameCount; ++frame)
		{
			enemy.Update(FrameTime);
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol, name + ": enemy must keep patrolling");
			const std::size_t index = enemy.route->GetCurrentIndex();
			if (index == previousIndex)
			{
				continue;
			}

			// 飛ばされた地点には立ち寄らないので、使える地点から番号が進んだときだけ到着位置を確かめる。
			if (points[previousIndex] && points[previousIndex]->IsUsable() && enemy.route->GetPoint(previousIndex))
			{
				const float distance = HorizontalDistance(enemy, points[previousIndex]);
				if (distance <= ArrivalTolerance)
				{
					visits.push_back(previousIndex);
				}
			}
			previousIndex = index;
		}
		return visits;
	}

	/** @brief 3つの地点を登録順に1→2→3→1と回り、地点ごとの待機時間だけ待つことを確認する */
	void TestVisitsPointsInOrder(Scene* scene)
	{
		BuildNavigation();
		const std::vector<PatrolPointComponent*> points = {
			MakePoint("PointA", Vector3(40.0f, 0.0f, -40.0f), 0.5f),
			MakePoint("PointB", Vector3(40.0f, 0.0f, 30.0f), 1.5f),
			MakePoint("PointC", Vector3(-40.0f, 0.0f, 30.0f), 0.5f),
		};
		const EnemyParts enemy = SpawnEnemy(scene, Vector3(0.0f, 0.0f, -60.0f), points);

		StepRuntime(enemy.ai, 0.0f);
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy with a route must patrol");
		Require(enemy.mover->HasPath(), "Patrol must start walking to the first point");
		Require(enemy.route->GetCurrentIndex() == 0, "Patrol must start from the first point");

		const std::vector<std::size_t> visits = RecordVisits(enemy, points, 60 * 30, "order");
		Require(visits.size() >= 4, "Enemy must go around the route, visits " + std::to_string(visits.size()));
		Require(visits[0] == 0 && visits[1] == 1 && visits[2] == 2 && visits[3] == 0, "Enemy must visit 1 -> 2 -> 3 -> 1 in order");

		// 待機時間は地点ごとの設定に従う。到着してから番号が進むまでの時間を、2番目の地点で測る。
		while (enemy.route->GetCurrentIndex() != 1)
		{
			enemy.Update(FrameTime);
		}
		int framesToArrive = 0;
		while (HorizontalDistance(enemy, points[1]) > ArrivalTolerance || !enemy.mover->HasArrived())
		{
			enemy.Update(FrameTime);
			Require(++framesToArrive < 60 * 30, "Enemy must reach the second point");
		}
		float waited = 0.0f;
		while (enemy.route->GetCurrentIndex() == 1)
		{
			enemy.Update(FrameTime);
			waited += FrameTime;
			Require(waited < 10.0f, "Enemy must leave the second point");
		}
		Require(std::fabs(waited - 1.5f) <= 0.1f, "Enemy must wait for the point's Wait Time, waited " + std::to_string(waited));
	}

	/** @brief 経路の地点の参照と順番、地点の設定が、保存したJSONから復元できることを確認する */
	void TestSaveAndLoad(Scene* scene)
	{
		const std::vector<PatrolPointComponent*> points = {
			MakePoint("PointA", Vector3(10.0f, 0.0f, 0.0f), 3.0f),
			MakePoint("PointB", Vector3(20.0f, 0.0f, 0.0f), 0.0f),
			MakePoint("PointC", Vector3(30.0f, 0.0f, 0.0f), 7.5f),
		};
		points[1]->SetPatrolEnabled(false);

		GameObject* routeOwner = GameObject::Instantiate("RouteOwner");
		PatrolRouteComponent* route = routeOwner->AddComponent<PatrolRouteComponent>();
		// 登録順がそのまま保存されることを確かめるため、作成順とは違う順番で登録する。
		route->AddPoint(points[2]->GetOwner());
		route->AddPoint(points[0]->GetOwner());
		route->AddPoint(points[1]->GetOwner());
		scene->StartEditor();

		const nlohmann::json routeJson = route->SaveComponent();
		Require(routeJson.contains("PatrolPoints") && routeJson["PatrolPoints"].is_array() && routeJson["PatrolPoints"].size() == 3,
			"Route must save its points as an array");
		Require(routeJson["PatrolPoints"][0] == points[2]->GetOwner()->GetUUID() &&
			routeJson["PatrolPoints"][1] == points[0]->GetOwner()->GetUUID() &&
			routeJson["PatrolPoints"][2] == points[1]->GetOwner()->GetUUID(), "Route must save point UUIDs in patrol order");

		// シーンの再読み込みと同じく、Factoryで型名から作り直したComponentへ保存内容を読み込む。
		GameObject* reloadedOwner = GameObject::Instantiate("ReloadedRouteOwner");
		Component* created = ComponentFactory::CreateComponent(PatrolRouteComponent::TypeName, reloadedOwner);
		PatrolRouteComponent* reloadedRoute = dynamic_cast<PatrolRouteComponent*>(created);
		Require(reloadedRoute != nullptr, "Factory must create PatrolRouteComponent by its type name");
		reloadedRoute->LoadComponent(routeJson);
		Require(reloadedRoute->GetPointCount() == 3, "Reloaded route must keep every point");
		Require(reloadedRoute->GetPoint(0) == points[2] && reloadedRoute->GetPoint(1) == points[0], "Reloaded route must keep the references and their order");
		Require(reloadedRoute->GetPoint(2) == nullptr, "Point disabled for patrol must be skipped by the route");

		const nlohmann::json pointJson = points[2]->SaveComponent();
		GameObject* reloadedPointObject = GameObject::Instantiate("ReloadedPoint");
		PatrolPointComponent* reloadedPoint = dynamic_cast<PatrolPointComponent*>(ComponentFactory::CreateComponent(PatrolPointComponent::TypeName, reloadedPointObject));
		Require(reloadedPoint != nullptr, "Factory must create PatrolPointComponent by its type name");
		reloadedPoint->LoadComponent(pointJson);
		Require(std::fabs(reloadedPoint->GetWaitTime() - 7.5f) < 0.0001f && reloadedPoint->IsPatrolEnabled(), "Point must restore its Wait Time");
		reloadedPoint->LoadComponent(points[1]->SaveComponent());
		Require(!reloadedPoint->IsPatrolEnabled() && reloadedPoint->GetWaitTime() == 0.0f, "Point must restore its patrol flag");

		// 壊れた保存データでも落ちず、不正な要素は使えない地点として残る。
		reloadedRoute->LoadComponent({ { "PatrolPoints", { 123, "no-such-uuid", points[0]->GetOwner()->GetUUID() } } });
		Require(reloadedRoute->GetPointCount() == 3, "Broken entries must keep their slot");
		Require(!reloadedRoute->GetPoint(0) && !reloadedRoute->GetPoint(1) && reloadedRoute->GetPoint(2) == points[0], "Broken references must be skipped safely");
	}

	/** @brief 物音の調査や接触への反応で巡回が中断されても、中断前に目指していた地点から再開することを確認する */
	void TestResumesAfterInterruption(Scene* scene)
	{
		BuildNavigation();
		const std::vector<PatrolPointComponent*> points = {
			MakePoint("PointA", Vector3(40.0f, 0.0f, -40.0f), 0.2f),
			MakePoint("PointB", Vector3(40.0f, 0.0f, 60.0f), 0.2f),
			MakePoint("PointC", Vector3(-40.0f, 0.0f, 60.0f), 0.2f),
		};
		const EnemyParts enemy = SpawnEnemy(scene, Vector3(0.0f, 0.0f, -60.0f), points);

		// 2番目の地点へ向かっている途中まで進める。
		for (int frame = 0; frame < 60 * 20 && enemy.route->GetCurrentIndex() != 1; ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(enemy.route->GetCurrentIndex() == 1, "Enemy must head for the second point");
		for (int frame = 0; frame < 20; ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(enemy.mover->HasPath() && HorizontalDistance(enemy, points[1]) > 20.0f, "Enemy must be on the way to the second point");

		// 順路から外れた場所で物音を立て、調査へ移らせる。
		SoundEmitRequest noise{};
		noise.position = Vector3(-60.0f, 0.0f, -20.0f);
		noise.seLabel = SELabel::GlassCrack;
		SoundEventSystem::GetInstance().Emit(noise);
		enemy.Update(FrameTime);
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Investigate, "Patrolling enemy must investigate the noise");

		bool leftRoute = false;
		for (int frame = 0; frame < 60 * 40 && enemy.ai->GetCurrentState() == EnemyStateType::Investigate; ++frame)
		{
			enemy.Update(FrameTime);
			Require(enemy.route->GetCurrentIndex() == 1, "Patrol target must be kept while investigating");
			leftRoute = leftRoute || HorizontalDistance(enemy, points[1]) > 100.0f;
		}
		Require(leftRoute, "Enemy must actually walk away to the noise");
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy must return to patrol after investigating");
		Require(enemy.route->GetCurrentIndex() == 1, "Patrol must resume with the point it was heading for");
		Require(enemy.mover->HasPath(), "Resumed patrol must set the destination again after it was stopped");

		// 再開後は中断前の地点へ到着してから、その次の地点へ進む。
		const std::vector<std::size_t> visits = RecordVisits(enemy, points, 60 * 20, "resume");
		Require(visits.size() >= 2 && visits[0] == 1 && visits[1] == 2, "Resumed patrol must visit the interrupted point and then the next one");

		// 体に物が当たって振り向いた場合も、同じ地点から再開する。
		for (int frame = 0; frame < 60 * 20 && !(enemy.route->GetCurrentIndex() == 1 && enemy.mover->HasPath()); ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(enemy.route->GetCurrentIndex() == 1 && enemy.mover->HasPath(), "Enemy must head for the second point again");
		TouchEvent touchEvent{};
		touchEvent.position = enemy.object->GetTransform()->GetWorldPosition() + Vector3(5.0f, 0.0f, 0.0f);
		Require(ITouchReceiver::Send(enemy.object, touchEvent), "Enemy must receive the touch");
		enemy.Update(FrameTime);
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Touched && !enemy.mover->HasPath(), "Touched enemy must stop its patrol");
		for (int frame = 0; frame < 60 * 10 && enemy.ai->GetCurrentState() == EnemyStateType::Touched; ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol && enemy.route->GetCurrentIndex() == 1 && enemy.mover->HasPath(),
			"Patrol must resume toward the same point after being touched");
	}

	/** @brief 地点が無い、1つだけ、削除・無効・NavMesh外・到達不能の地点がある場合を安全に扱うことを確認する */
	void TestHandlesUnusablePoints(Scene* scene)
	{
		BuildNavigation();
		const Vector3 start(0.0f, 0.0f, -60.0f);

		// 経路のComponentが無い敵と、地点を1つも登録していない敵は、巡回できないので待機する。
		{
			const EnemyParts enemy = SpawnEnemy(scene, start, {}, false);
			enemy.Update(FrameTime);
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Idle && !enemy.mover->HasPath(), "Enemy without a route must idle");
			enemy.object->Destroy();
		}
		{
			const EnemyParts enemy = SpawnEnemy(scene, start, {});
			enemy.Update(FrameTime);
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Idle && !enemy.mover->HasPath(), "Enemy with an empty route must idle");
			enemy.object->Destroy();
		}

		// 地点が1つだけなら、そこへ行って待ち続ける。経路探索を繰り返したり、待機へ落ちたりしない。
		{
			const std::vector<PatrolPointComponent*> points = { MakePoint("OnlyPoint", Vector3(30.0f, 0.0f, -30.0f), 0.2f) };
			const EnemyParts enemy = SpawnEnemy(scene, start, points);
			for (int frame = 0; frame < 60 * 10; ++frame)
			{
				enemy.Update(FrameTime);
				Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy with one point must keep patrolling");
			}
			Require(HorizontalDistance(enemy, points[0]) <= ArrivalTolerance, "Enemy with one point must stay at that point");
			Require(!enemy.mover->HasPath(), "Enemy at its only point must not keep searching for a path");
			enemy.object->Destroy();
			points[0]->GetOwner()->Destroy();
		}

		// 使えない地点は飛ばし、残りの地点だけを順に回る。
		{
			const std::vector<PatrolPointComponent*> points = {
				MakePoint("PointA", Vector3(40.0f, 0.0f, -40.0f), 0.2f),
				MakePoint("Deleted", Vector3(60.0f, 0.0f, 0.0f), 0.2f),
				MakePoint("Disabled", Vector3(60.0f, 0.0f, 10.0f), 0.2f),
				MakePoint("OffNavMesh", Vector3(600.0f, 0.0f, 600.0f), 0.2f),
				MakePoint("Unreachable", Vector3(-40.0f, TableTopHeight, 0.0f), 0.2f),
				nullptr,
				MakePoint("PointB", Vector3(-40.0f, 0.0f, 40.0f), 0.2f),
			};
			const EnemyParts enemy = SpawnEnemy(scene, start, points);
			points[2]->SetPatrolEnabled(false);
			// 破棄予定にしただけの地点も、シーンから取り除かれた後の地点も、どちらも飛ばされる。
			points[1]->GetOwner()->Destroy();
			Require(enemy.route->GetPoint(1) == nullptr, "Point marked for destruction must be skipped");
			scene->UpdateEditor(0.0f);
			Require(enemy.route->GetPoint(1) == nullptr, "Removed point must be skipped");

			// 削除済みの地点を指すポインタには触れないよう、番号と到着位置の確認から外す。
			std::vector<PatrolPointComponent*> livePoints = points;
			livePoints[1] = nullptr;
			const std::vector<std::size_t> visits = RecordVisits(enemy, livePoints, 60 * 30, "skip");
			Require(visits.size() >= 3, "Enemy must keep going around the usable points, visits " + std::to_string(visits.size()));
			Require(visits[0] == 0 && visits[1] == 6 && visits[2] == 0, "Enemy must visit only the usable points in order");

			// 巡回の途中で残りの地点も使えなくなったら、次の地点を決める時点で待機へ移る。
			livePoints[0]->SetPatrolEnabled(false);
			livePoints[6]->SetPatrolEnabled(false);
			int framesUntilIdle = 0;
			while (enemy.ai->GetCurrentState() == EnemyStateType::Patrol)
			{
				enemy.Update(FrameTime);
				Require(++framesUntilIdle < 60 * 30, "Enemy must idle when no point is usable");
			}
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Idle && !enemy.mover->HasPath(), "Enemy must idle safely when every point is unusable");
			enemy.object->Destroy();
		}

		// 最初から使える地点が1つも無い経路でも、経路探索を繰り返さずに待機へ移る。
		{
			const std::vector<PatrolPointComponent*> points = {
				MakePoint("OffNavMeshOnly", Vector3(600.0f, 0.0f, 600.0f), 0.2f),
				MakePoint("UnreachableOnly", Vector3(-40.0f, TableTopHeight, 0.0f), 0.2f),
			};
			const EnemyParts enemy = SpawnEnemy(scene, start, points);
			enemy.Update(FrameTime);
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Idle && !enemy.mover->HasPath(), "Enemy must idle when no point can be reached");
			enemy.object->Destroy();
		}
	}
}

/** @brief 巡回地点を登録順に回ること、設定の保存と復元、中断からの再開、使えない地点の扱いを検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/PatrolRouteTests";
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestVisitsPointsInOrder(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestSaveAndLoad(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestResumesAfterInterruption(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestHandlesUnusablePoints(scene);

		manager.Uninit();
		std::cout << "PASS: visiting 1 -> 2 -> 3 -> 1 with per-point wait, save and load of the route, "
			"resuming after investigation and touch, empty/single/deleted/disabled/off-NavMesh/unreachable points\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
