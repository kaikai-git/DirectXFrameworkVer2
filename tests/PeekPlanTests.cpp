#include "Asset/AssetRegistry.h"
#include "Component/Enemy/EnemyPeekPlanner.h"
#include "ComponentFactory.h"
#include "Enemy/PeekPointComponent.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Property/EnumUtility.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	// 高い家具用クリップ（v40）の設定と同じ値。テストではこの値から、ちょうど立てるはずの掌の点を逆算する。
	const Vector3 HighContactOffset(-17.0f, 130.6f, 40.0f);
	constexpr float HighMinPalmHeight = 114.0f;
	constexpr float HighMaxPalmHeight = 140.0f;

	// 位置の許容誤差（ゲーム内の単位）。立ち位置は掌の点から計算で戻すため、浮動小数点の誤差だけを許す。
	constexpr float PositionTolerance = 0.1f;
	// 掌の高さの許容誤差（モデルの単位）。上の位置の誤差を縮尺0.1694で割った大きさ。
	constexpr float PalmHeightTolerance = 1.0f;
	// 覗き場所を置く向き。斜めにして、右・前の向きの回し方を間違えたときに位置がずれるようにする。
	constexpr float PointYawDegrees = 30.0f;

	/** @brief テストで使う、AlphaSceneのWardenと、その足元の床 */
	struct Fixture
	{
		EnemyPeekPlanner* planner = nullptr;
		Vector3 floor;			// Wardenの足元の点。計画は床の高さにこの高さを使う
		float modelScale = 1.0f;	// モデルの単位からゲーム内の長さへの倍率
	};

	/**
	 * @brief 立ち位置が床の点になるよう、クリップの接触オフセットから掌の点を逆算する
	 * @param fixture 床と縮尺
	 * @param facing 覗き場所の水平な向き
	 * @param contactOffset 足元から見た手首の位置（モデルの単位）。上の成分を変えると、掌の高さが変わる
	 * @return 掌の点（ワールド座標）
	 */
	Vector3 CalculatePalmForFloor(const Fixture& fixture, const Vector3& facing, const Vector3& contactOffset)
	{
		// 上方向と正面のCross積は正面に対して右を向く。立ち位置の計算と逆に、足元へ右・上・前を足せば掌の点になる。
		const Vector3 right = Vector3::Up.Cross(facing);
		return fixture.floor
			+ right * (contactOffset.x * fixture.modelScale)
			+ Vector3::Up * (contactOffset.y * fixture.modelScale)
			+ facing * (contactOffset.z * fixture.modelScale);
	}

	// テストで作る覗き場所の名前に付ける印。シーンに置いてある覗き場所と見分けるために使う。
	const std::string TestPointPrefix = "Test_";

	/**
	 * @brief 覗き場所を1つ作る
	 * @param name GameObjectの名前。シーンの覗き場所と見分けられるよう、先頭にTestPointPrefixを付けて作る
	 * @param palm 掌の点（ワールド座標）
	 * @return 作った覗き場所
	 */
	PeekPointComponent* CreatePeekPoint(const std::string& name, const Vector3& palm)
	{
		GameObject* object = GameObject::Instantiate(TestPointPrefix + name);
		object->GetTransform()->SetLocalPosition(palm);
		object->GetTransform()->SetLocalRotation(Quaternion::CreateFromYawPitchRoll(DirectX::XMConvertToRadians(PointYawDegrees), 0.0f, 0.0f));
		return object->AddComponent<PeekPointComponent>();
	}

	/**
	 * @brief 覗き場所の水平な向きを取得する
	 * @param point 覗き場所
	 * @return 水平な単位ベクトル
	 */
	Vector3 GetFacing(const PeekPointComponent& point)
	{
		Vector3 facing;
		Require(point.TryGetFacingDirection(facing), "A test peek point must have a facing");
		return facing;
	}

	/**
	 * @brief 計画を立て、理由を表示する
	 * @param fixture Wardenのコンポーネント
	 * @param point 覗き場所
	 * @param label 表示に付ける場面の名前
	 * @return 立てた計画
	 */
	EnemyPeekPlanner::PeekPlan Plan(const Fixture& fixture, const PeekPointComponent& point, const char* label)
	{
		EnemyPeekPlanner::PeekPlan plan;
		fixture.planner->TryPlanPeek(point, plan);
		std::cout << label << ": " << EnumUtility::GetName(plan.status) << ", palm height " << plan.palmHeight
			<< ", clip " << (plan.clip.animationKey.empty() ? "(none)" : plan.clip.animationKey) << '\n';
		return plan;
	}

	/**
	 * @brief 計画の立ち位置の水平な位置が、期待する位置と一致するか調べる
	 * @param plan 計画
	 * @param expected 期待する立ち位置
	 * @return 水平な距離が許容誤差以内ならtrue
	 */
	bool IsStandNear(const EnemyPeekPlanner::PeekPlan& plan, const Vector3& expected)
	{
		Vector3 difference = plan.standPosition - expected;
		difference.y = 0.0f;
		return difference.Length() <= PositionTolerance;
	}

	/** @brief ちょうど届く高さの覗き場所では、床の上の逆算した位置に、覗き場所の向きで立つことを確かめる */
	void TestReadyPlan(const Fixture& fixture)
	{
		PeekPointComponent* point = CreatePeekPoint("ReadyPeekPoint", Vector3::Zero);
		const Vector3 facing = GetFacing(*point);
		point->GetOwner()->GetTransform()->SetLocalPosition(CalculatePalmForFloor(fixture, facing, HighContactOffset));

		const EnemyPeekPlanner::PeekPlan plan = Plan(fixture, *point, "Ready");
		Require(plan.status == EnemyPeekPlanner::PeekPlanStatus::Ready, "A point at the clip's contact height must be ready");
		Require(plan.clip.animationKey == "Warden_Ledge_Peek_v40", "The high clip must be chosen");
		Require(IsStandNear(plan, fixture.floor), "The stand position must be the floor point the palm was built from");
		Require(std::fabs(plan.standPosition.y - fixture.floor.y) <= PositionTolerance, "The stand position must be on the floor");
		Require(std::fabs(plan.palmHeight - HighContactOffset.y) <= PalmHeightTolerance, "The palm height must be measured from the floor in model units");
		Require((plan.facing - facing).Length() <= PositionTolerance, "The Warden must face the peek point's direction");
	}

	/**
	 * @brief 手が届かない低さ・高さの覗き場所では、「NavMeshの外」ではなく「高さに合うクリップが無い」となることを確かめる
	 *
	 * 立ち位置はNavMeshの上にあるので、理由を取り違えていないかまで確かめる。
	 * 立ち位置の目安と掌の高さは、計画が立たなくてもデバッグ表示に使うため、値が入っていることも確かめる。
	 */
	void TestHeightOutOfRange(const Fixture& fixture)
	{
		/** @brief 手のひらの高さが範囲外となるテストの名前と高さをまとめる */
		struct HeightCase { const char* label; float palmHeight; };
		const HeightCase cases[] = {
			{ "Too low", HighMinPalmHeight - 14.0f },
			{ "Too high", HighMaxPalmHeight + 30.0f },
		};
		for (const HeightCase& testCase : cases)
		{
			PeekPointComponent* point = CreatePeekPoint(testCase.label, Vector3::Zero);
			const Vector3 facing = GetFacing(*point);
			const Vector3 offset(HighContactOffset.x, testCase.palmHeight, HighContactOffset.z);
			point->GetOwner()->GetTransform()->SetLocalPosition(CalculatePalmForFloor(fixture, facing, offset));

			const EnemyPeekPlanner::PeekPlan plan = Plan(fixture, *point, testCase.label);
			Require(plan.status == EnemyPeekPlanner::PeekPlanStatus::NoMatchingClip, std::string(testCase.label) + ": must have no matching clip");
			Require(std::fabs(plan.palmHeight - testCase.palmHeight) <= PalmHeightTolerance, std::string(testCase.label) + ": the palm height must still be measured");
			Require(IsStandNear(plan, fixture.floor), std::string(testCase.label) + ": the stand position must still be shown at the floor");
		}
	}

	/** @brief 立ち位置の真下にNavMeshが無い場所と、使えない覗き場所では、計画が立たず理由が区別されることを確かめる */
	void TestUnplannablePoints(const Fixture& fixture)
	{
		// 家から遠く離れた所には床もNavMeshも無い。
		PeekPointComponent* outside = CreatePeekPoint("OutsidePeekPoint", Vector3::Zero);
		const Vector3 farFloor = fixture.floor + Vector3(10000.0f, 0.0f, 0.0f);
		const Fixture farFixture{ fixture.planner, farFloor, fixture.modelScale };
		outside->GetOwner()->GetTransform()->SetLocalPosition(CalculatePalmForFloor(farFixture, GetFacing(*outside), HighContactOffset));
		Require(Plan(fixture, *outside, "Outside").status == EnemyPeekPlanner::PeekPlanStatus::OutsideNavMesh, "A stand position without NavMesh must be outside");

		PeekPointComponent* disabled = CreatePeekPoint("DisabledPeekPoint", Vector3::Zero);
		disabled->GetOwner()->GetTransform()->SetLocalPosition(CalculatePalmForFloor(fixture, GetFacing(*disabled), HighContactOffset));
		disabled->SetPeekEnabled(false);
		Require(Plan(fixture, *disabled, "Disabled").status == EnemyPeekPlanner::PeekPlanStatus::PointUnusable, "A disabled point must be unusable");
	}

	/**
	 * @brief 低い家具用の枠を入れると、高さに合う方のクリップが選ばれ、両方合うときは手をつく高さが近い方が選ばれることを確かめる
	 *
	 * 低い家具用のクリップはまだ無いため、v39を低いクリップに見立てて設定する。
	 */
	void TestClipChoice(const Fixture& fixture)
	{
		fixture.planner->LoadComponent({
			{ "PeekLowAnimation", "Warden_Ledge_Peek_v39" },
			{ "PeekLowContactOffset", { { "x", -17.0f }, { "y", 80.0f }, { "z", 40.0f } } },
			{ "PeekLowMinPalmHeight", 60.0f },
			{ "PeekLowMaxPalmHeight", 125.0f },
		});

		// 100は低い枠の範囲（60〜125）だけに入る。
		PeekPointComponent* low = CreatePeekPoint("LowPeekPoint", Vector3::Zero);
		const Vector3 lowFacing = GetFacing(*low);
		low->GetOwner()->GetTransform()->SetLocalPosition(
			CalculatePalmForFloor(fixture, lowFacing, Vector3(HighContactOffset.x, 100.0f, HighContactOffset.z)));
		const EnemyPeekPlanner::PeekPlan lowPlan = Plan(fixture, *low, "Low only");
		Require(lowPlan.status == EnemyPeekPlanner::PeekPlanStatus::Ready && lowPlan.clip.animationKey == "Warden_Ledge_Peek_v39",
			"A point only the low clip reaches must use the low clip");

		// 120は両方の範囲に入る。手をつく高さは高い枠が130.6、低い枠が80なので、近い高い枠を選ぶ。
		PeekPointComponent* both = CreatePeekPoint("BothPeekPoint", Vector3::Zero);
		const Vector3 bothFacing = GetFacing(*both);
		both->GetOwner()->GetTransform()->SetLocalPosition(
			CalculatePalmForFloor(fixture, bothFacing, Vector3(HighContactOffset.x, 120.0f, HighContactOffset.z)));
		const EnemyPeekPlanner::PeekPlan bothPlan = Plan(fixture, *both, "Both");
		Require(bothPlan.status == EnemyPeekPlanner::PeekPlanStatus::Ready && bothPlan.clip.animationKey == "Warden_Ledge_Peek_v40",
			"When both clips reach, the clip with the closer contact height must be chosen");

		// ほかのテストに低い枠が残らないよう、空に戻す。
		fixture.planner->LoadComponent({ { "PeekLowAnimation", "" } });
	}

	/**
	 * @brief AlphaSceneに置いた覗き場所は、どれも立ち位置がNavMeshの上に取れることを確かめる
	 *
	 * 覗き場所の位置や高さはエディターで調整されるため、クリップが選ばれるかどうかは決め打ちしない。
	 * 立ち位置が壁や家具の中に入っていないこと（NavMeshの外にならないこと）だけを確かめる。
	 * 低い家具の覗き場所は、高さに合うクリップが無いと計画がNavMeshを調べる前に戻るため、目安の立ち位置をここでNavMeshに問い合わせる。
	 * 壁際の家具などで、シーン側で使わないと決めた（PeekEnabledを外した）覗き場所は確かめない。
	 * @param fixture Wardenのコンポーネント
	 */
	void TestScenePeekPoints(const Fixture& fixture)
	{
		int scenePointCount = 0;
		for (const PeekPointComponent* point : PeekPointComponent::GetInstances())
		{
			// このテストで作った覗き場所は、わざとNavMeshの外や使えない状態にしたものがあるので除く。
			if (point->GetOwner()->GetName().rfind(TestPointPrefix, 0) == 0)
			{
				continue;
			}
			// 同じ名前の覗き場所が家具ごとにあるため、表示には家具の名前を付ける。
			std::string label = point->GetOwner()->GetName();
			if (const GameObject* furniture = point->GetOwner()->GetParent())
			{
				label = furniture->GetName() + "/" + label;
			}
			// 使わないと決めた覗き場所は、立ち位置が壁の中にあっても選ばれないので確かめない。
			if (!point->IsUsable())
			{
				std::cout << label << ": skipped (not usable)\n";
				continue;
			}
			++scenePointCount;
			const EnemyPeekPlanner::PeekPlan plan = Plan(fixture, *point, label.c_str());
			Require(plan.status == EnemyPeekPlanner::PeekPlanStatus::Ready || plan.status == EnemyPeekPlanner::PeekPlanStatus::NoMatchingClip,
				label + ": the stand position must be on the NavMesh");
			// 計画と同じ大きさの箱で、立ち位置（高さに合うクリップが無いときは目安の位置）の真下にNavMeshがあるかを確かめる。
			Vector3 navMeshPoint;
			Require(NavigationSystem::GetInstance().FindNearestPointWithinExtents(plan.standPosition, Vector3(1.0f, 2.0f, 1.0f), navMeshPoint),
				label + ": the stand position must be on the NavMesh even without a matching clip");
		}
		Require(scenePointCount > 0, "AlphaScene must have a peek point");
	}

	/**
	 * @brief AlphaSceneを開き、Wardenと、その足元の床を用意する
	 * @return テストで使うコンポーネント
	 */
	Fixture OpenAlphaScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);
		Require(NavigationSystem::GetInstance().IsReady(), "AlphaScene must have a NavMesh");

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		Fixture fixture;
		fixture.planner = enemy->GetComponent<EnemyPeekPlanner>();
		Require(fixture.planner != nullptr, "The enemy must have an EnemyPeekPlanner");
		// Wardenは親を持たないので、Transformの縮尺がそのままモデルの単位からゲーム内の長さへの倍率になる。
		fixture.modelScale = enemy->GetTransform()->GetLocalScale().y;

		// 計画は床の高さにWardenの足元の高さを使うため、足元の点をそのまま立てるはずの床にする。
		// その点に立てる（NavMeshの上にある）ことは、計画と同じ大きさの箱で確かめておく。
		fixture.floor = enemy->GetTransform()->GetWorldPosition();
		Vector3 navMeshPoint;
		Require(NavigationSystem::GetInstance().FindNearestPointWithinExtents(fixture.floor, Vector3(1.0f, 2.0f, 1.0f), navMeshPoint),
			"The enemy must stand on the NavMesh");
		std::cout << "Enemy feet y " << fixture.floor.y << ", NavMesh y " << navMeshPoint.y << '\n';
		return fixture;
	}
}

/** @brief 覗き場所から立ち位置とクリップを決める計画を、AlphaSceneのWardenとNavMeshで検証する */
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

		const Fixture fixture = OpenAlphaScene();
		TestReadyPlan(fixture);
		TestHeightOutOfRange(fixture);
		TestUnplannablePoints(fixture);
		TestClipChoice(fixture);
		TestScenePeekPoints(fixture);

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		manager.Uninit();
		std::cout << "PASS: ready plan, height out of range, outside NavMesh and unusable point, clip choice, scene peek points\n";
		std::cout.flush();
		std::_Exit(0);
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
