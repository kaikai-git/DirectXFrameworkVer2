#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Component/Enemy/EnemyVision.h"
#include "ComponentFactory.h"
#include "EngineTestSupport.h"
#include "GameObject.h"
#include "InputAction.h"
#include "Player/PlayerColliderMarker.h"
#include "Player/PlayerMover.h"
#include "Renderer.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	// PlayerMoverの既定のしゃがみ遷移時間。1フレームあたりの進行率の上限を求めるのに使う。
	constexpr float SquatDuration = 0.3f;
	// AlphaSceneのプレイヤーと同じ寸法。足元はカプセルの中心2.5から全高29.3の半分を引いた-12.15になる。
	constexpr float CapsuleCenterY = 2.5f;
	constexpr float CapsuleHeight = 29.3f;
	constexpr float CapsuleRadius = 3.2f;
	constexpr float StandingHeight = 12.0f;
	constexpr float SquatHeight = 0.0f;
	constexpr float FloorHeight = CapsuleCenterY - CapsuleHeight * 0.5f;
	constexpr int MarkerCount = 4;
	// AlphaSceneのHead・Left・Right・Bottomの順の立ち姿勢でのローカル座標。
	// 頭は立ち姿勢の視点の高さ、左右はカプセル中心の高さで、マーカーの箱（大きさ1）がカプセル半径からはみ出さない横位置、
	// 下部は足元にカプセル半径を足した下側の半球の中心に置き、体の形に沿わせている。
	const std::array<Vector3, MarkerCount> StandingMarkers = {
		Vector3(0.0f, StandingHeight, 0.0f),
		Vector3(-(CapsuleRadius - 0.5f), CapsuleCenterY, 0.0f),
		Vector3(CapsuleRadius - 0.5f, CapsuleCenterY, 0.0f),
		Vector3(0.0f, FloorHeight + CapsuleRadius, 0.0f) };
	const std::array<const char*, MarkerCount> MarkerNames = { "HeadMarker", "LeftMarker", "RightMarker", "BottomMarker" };

	bool squatRequested = false;

	bool Near(float a, float b, float tolerance = 0.0001f)
	{
		return std::fabs(a - b) <= tolerance;
	}

	/**
	 * @brief しゃがみ量から、足元を基準に縮めたマーカーの期待するローカルの高さを求める
	 *
	 * テスト側では実装と独立に、足元から視点までの高さの比を体の縮み具合として計算する。
	 * @param standingY 立ち姿勢でのマーカーの高さ
	 * @param crouchAmount PlayerMover::GetCrouchAmountの値
	 * @return 期待するマーカーの高さ
	 */
	float ExpectedMarkerY(float standingY, float crouchAmount)
	{
		const float crouchedRate = (SquatHeight - FloorHeight) / (StandingHeight - FloorHeight);
		const float heightRate = 1.0f + (crouchedRate - 1.0f) * crouchAmount;
		return FloorHeight + (standingY - FloorHeight) * heightRate;
	}

	/** @brief 合成シーンで使うプレイヤー・マーカー・敵・家具のフィクスチャ */
	struct Fixture
	{
		Scene* scene = nullptr;
		GameObject* player = nullptr;
		PlayerMover* mover = nullptr;
		CapsuleCollider* capsule = nullptr;
		PlayerColliderMarker* markerRoot = nullptr;
		std::array<Transform*, MarkerCount> markers{};
		EnemyVision* vision = nullptr;
		GameObject* furniture = nullptr;
	};

	/**
	 * @brief しゃがみボタンを押した1フレームを進める
	 *
	 * 敵の視覚もマーカーのUpdateRuntimeより先に更新し、マーカー側の更新順に頼らず最新の姿勢が判定へ届くことを確かめる。
	 * @param fixture 更新するフィクスチャ
	 * @param pressSquat このフレームでしゃがみボタンを押すか
	 */
	void Step(const Fixture& fixture, bool pressSquat = false)
	{
		squatRequested = pressSquat;
		StepRuntime(fixture.mover, FrameTime);
		squatRequested = false;
		StepRuntime(fixture.vision, FrameTime);
	}

	/**
	 * @brief 全マーカーが、現在のしゃがみ量に対応する位置にあり、横と奥行きの位置を保っていることを確かめる
	 * @param fixture 確認するフィクスチャ
	 * @param message 失敗時のメッセージ
	 */
	void RequireMarkersFollowCrouch(const Fixture& fixture, const std::string& message)
	{
		const float crouchAmount = fixture.mover->GetCrouchAmount();
		for (int i = 0; i < MarkerCount; ++i)
		{
			const Vector3 local = fixture.markers[i]->GetLocalPosition();
			Require(Near(local.y, ExpectedMarkerY(StandingMarkers[i].y, crouchAmount)),
				message + ": " + MarkerNames[i] + " y=" + std::to_string(local.y) + " amount=" + std::to_string(crouchAmount));
			Require(local.x == StandingMarkers[i].x && local.z == StandingMarkers[i].z, message + ": " + MarkerNames[i] + " must keep its side");
		}
		// 頭が最も高く、左右が同じ高さで、下部が最も低いという役割の並びを保つ。
		const float head = fixture.markers[0]->GetLocalPosition().y;
		const float left = fixture.markers[1]->GetLocalPosition().y;
		const float right = fixture.markers[2]->GetLocalPosition().y;
		const float bottom = fixture.markers[3]->GetLocalPosition().y;
		Require(head > left && left == right && right > bottom, message + ": marker order must stay head > sides > bottom");
	}

	/**
	 * @brief 全マーカーが立ち姿勢の配置と厳密に一致していることを確かめる
	 * @param fixture 確認するフィクスチャ
	 * @param message 失敗時のメッセージ
	 */
	void RequireStandingMarkers(const Fixture& fixture, const std::string& message)
	{
		for (int i = 0; i < MarkerCount; ++i)
		{
			const Vector3 local = fixture.markers[i]->GetLocalPosition();
			Require(local == StandingMarkers[i], message + ": " + MarkerNames[i] + " y=" + std::to_string(local.y));
		}
	}

	/**
	 * @brief しゃがみ・立ち上がりの遷移を最後まで進め、途中のマーカーが視点と同じ割合で滑らかに動くことを確かめる
	 * @param fixture 更新するフィクスチャ
	 * @param expectCrouch しゃがむ遷移ならtrue、立ち上がる遷移ならfalse
	 */
	void RunTransition(const Fixture& fixture, bool expectCrouch)
	{
		const float totalHeadMove = std::fabs(ExpectedMarkerY(StandingMarkers[0].y, 1.0f) - StandingMarkers[0].y);
		float previousAmount = fixture.mover->GetCrouchAmount();
		float previousHead = fixture.markers[0]->GetLocalPosition().y;
		Step(fixture, true);
		int frames = 1;
		while (true)
		{
			const float amount = fixture.mover->GetCrouchAmount();
			const float head = fixture.markers[0]->GetLocalPosition().y;
			RequireMarkersFollowCrouch(fixture, expectCrouch ? "Crouch transition" : "Stand transition");
			// 1フレームで動くのは遷移全体の1フレーム分だけで、瞬間移動しない。
			Require(std::fabs(head - previousHead) <= totalHeadMove * (FrameTime / SquatDuration) * 1.01f,
				"Markers must move smoothly: frame " + std::to_string(frames));
			Require(expectCrouch ? amount >= previousAmount : amount <= previousAmount, "Transition must progress one way");
			const bool isFinished = expectCrouch ? amount == 1.0f : amount == 0.0f;
			if (isFinished)
			{
				break;
			}
			// 遷移の途中では、マーカーが立ち姿勢としゃがみ姿勢の間にある。
			Require(amount > 0.0f && amount < 1.0f, "Transition must pass through intermediate crouch amounts");
			previousAmount = amount;
			previousHead = head;
			Step(fixture);
			Require(++frames < 120, "Transition must finish");
		}
		Require(frames > 5, "Transition must take several frames");
	}

	/**
	 * @brief 指定した高さを上面とする家具を、敵とプレイヤーの間へ置き直し、敵の視覚を判定し直す
	 * @param fixture 更新するフィクスチャ
	 * @param topY 家具の上面のワールド座標
	 * @return 見えているマーカーの割合
	 */
	float MeasureVisibilityBehind(const Fixture& fixture, float topY)
	{
		// 箱の高さは10なので、中心を上面から5下げると上面がtopYになる。
		fixture.furniture->GetTransform()->SetLocalPosition(Vector3(0.0f, topY - 5.0f, 8.0f));
		StepRuntime(fixture.vision, 0.0f);
		return fixture.vision->GetTargetVisibility();
	}

	/**
	 * @brief AlphaSceneと同じ寸法のプレイヤー・マーカー・敵・家具を、空のシーンに作る
	 * @param projectDir プロジェクトのフォルダー
	 * @return 作成したフィクスチャ
	 */
	Fixture CreateFixture(const std::filesystem::path& projectDir)
	{
		Fixture fixture;
		fixture.scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/PlayerMarkerPostureTests/fixture", SceneName::DebugScene);

		fixture.player = GameObject::Instantiate("Player");
		fixture.player->LoadGameObject({ {"Name", "Player"}, {"Tag", static_cast<int>(Tag::Player)} });
		fixture.capsule = fixture.player->AddComponent<CapsuleCollider>();
		fixture.capsule->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", CapsuleCenterY}, {"z", 0.0f}}}, {"Height", CapsuleHeight}, {"Radius", CapsuleRadius} });
		GameObject* cameraObject = GameObject::Instantiate("Camera");
		cameraObject->GetTransform()->SetParent(fixture.player->GetTransform(), false);
		fixture.mover = fixture.player->AddComponent<PlayerMover>();
		fixture.mover->LoadComponent({ {"PlayerCamera", cameraObject->GetUUID()}, {"standingHeight", StandingHeight},
			{"squatHeight", SquatHeight}, {"standingCollisionHeight", 18.0f}, {"squattingCollisionHeight", 5.0f} });

		GameObject* markerRootObject = GameObject::Instantiate("PlayerMarkerCollider");
		markerRootObject->GetTransform()->SetParent(fixture.player->GetTransform(), false);
		fixture.markerRoot = markerRootObject->AddComponent<PlayerColliderMarker>();
		for (int i = 0; i < MarkerCount; ++i)
		{
			GameObject* marker = GameObject::Instantiate(MarkerNames[i]);
			marker->LoadGameObject({ {"Name", MarkerNames[i]}, {"Tag", static_cast<int>(Tag::PlayerMarker)} });
			marker->GetTransform()->SetParent(markerRootObject->GetTransform(), false);
			marker->GetTransform()->SetLocalPosition(StandingMarkers[i]);
			marker->AddComponent<BoxCollider>()->SetSize(1.0f, 1.0f, 1.0f);
			fixture.markers[i] = marker->GetTransform();
		}

		// 敵はプレイヤーの40前方からプレイヤーの方を向き、プレイヤーの立ち姿勢の視点と同じ高さ12から見る。
		constexpr float EyeWorldY = StandingHeight;
		constexpr float EnemyEyeHeight = 16.0f;
		GameObject* enemy = GameObject::Instantiate("Enemy");
		enemy->GetTransform()->SetLocalPosition(Vector3(0.0f, EyeWorldY - EnemyEyeHeight, 40.0f));
		enemy->GetTransform()->SetLocalRotation(0.0f, 180.0f, 0.0f);
		fixture.vision = enemy->AddComponent<EnemyVision>();
		fixture.vision->LoadComponent({ {"ViewDistance", 60.0f}, {"EyeHeight", EnemyEyeHeight} });
		fixture.vision->SetTarget(fixture.player);

		// 敵とプレイヤーの間に置く家具。最初は視線にかからない深さへ沈めておく。
		fixture.furniture = GameObject::Instantiate("Furniture");
		fixture.furniture->GetTransform()->SetLocalPosition(Vector3(0.0f, -100.0f, 8.0f));
		fixture.furniture->AddComponent<BoxCollider>()->SetSize(20.0f, 10.0f, 4.0f);
		return fixture;
	}

	/**
	 * @brief 合成シーンで、マーカーの姿勢追従・繰り返し・遮蔽・立ち上がりの中断・Edit中の不変を検証する
	 * @param projectDir プロジェクトのフォルダー
	 */
	void TestSyntheticScene(const std::filesystem::path& projectDir)
	{
		Fixture fixture = CreateFixture(projectDir);

		// Edit中は、判定側が回収してもマーカーを動かさない。
		fixture.scene->StartEditor();
		fixture.scene->UpdateEditor(FrameTime);
		fixture.markerRoot->CollectCollider();
		RequireStandingMarkers(fixture, "Edit mode must not move markers");

		fixture.scene->StartRuntime();
		Require(fixture.vision->GetTarget() == fixture.player, "Vision must target the fixture player");
		StepRuntime(fixture.vision, 0.0f);

		// 1. 立ち状態では保存された配置のまま。
		Require(fixture.mover->GetCrouchAmount() == 0.0f, "Player must start standing");
		RequireStandingMarkers(fixture, "Standing markers must keep the saved layout");

		// 2・3. しゃがむと、遷移中は視点と同じ割合で滑らかに下がり、しゃがみ切ると身体に合わせた位置になる。
		RunTransition(fixture, true);
		RequireMarkersFollowCrouch(fixture, "Crouched markers");
		const float crouchedHead = fixture.markers[0]->GetLocalPosition().y;
		const float crouchedBottom = fixture.markers[3]->GetLocalPosition().y;
		// 頭のマーカーは立ち姿勢の視点に置いているため、しゃがみ切るとしゃがみ姿勢の視点にちょうど重なる。
		// 足元を固定して縮めるため、足元に近い下部は頭より小さく下がる。
		Require(Near(crouchedHead, SquatHeight), "Head marker must follow the crouched eye: " + std::to_string(crouchedHead));
		Require(StandingMarkers[3].y - crouchedBottom < StandingMarkers[0].y - crouchedHead, "Lower markers must move less than the head");
		Require(crouchedBottom > FloorHeight, "Markers must stay above the floor");
		std::cout << "Crouched marker heights: head " << crouchedHead << ", sides " << fixture.markers[1]->GetLocalPosition().y
			<< ", bottom " << crouchedBottom << " (floor " << FloorHeight << ")\n";

		// カプセルのデバッグ描画はGetWorldCapsuleの形状をそのまま描くため、その上端がしゃがみで下がることも確かめる。
		const float crouchedCapsuleTop = fixture.capsule->GetWorldCapsule().top.y + CapsuleRadius;
		Require(Near(crouchedCapsuleTop, FloorHeight + CapsuleRadius * 2.0f, 0.001f),
			"Drawn capsule must shrink to the crouched height: " + std::to_string(crouchedCapsuleTop));

		// 4. 立ち上がると元の配置へ厳密に戻る。
		RunTransition(fixture, false);
		RequireStandingMarkers(fixture, "Stand up must restore the saved layout");

		// 5. しゃがみと立ち上がりを繰り返しても、毎回同じ位置になりずれない。
		std::array<Vector3, MarkerCount> firstCrouched{};
		for (int cycle = 0; cycle < 10; ++cycle)
		{
			RunTransition(fixture, true);
			for (int i = 0; i < MarkerCount; ++i)
			{
				if (cycle == 0)
				{
					firstCrouched[i] = fixture.markers[i]->GetLocalPosition();
				}
				Require(fixture.markers[i]->GetLocalPosition() == firstCrouched[i], "Crouched layout must not drift: cycle " + std::to_string(cycle));
			}
			RunTransition(fixture, false);
			RequireStandingMarkers(fixture, "Standing layout must not drift: cycle " + std::to_string(cycle));
		}

		// 6. 立ち姿勢の胴体より低く、しゃがんだ頭より高い家具の裏では、しゃがむと全マーカーが遮られる。
		// 敵の視線（高さ12）からのレイは、立ち姿勢の左右へは家具の奥の面（z=6）でも約3.93を通って家具を越え、
		// しゃがんだ頭へは手前の面（z=10）で約3.0を通って家具に当たる。立ち姿勢の下部は家具に隠れる。
		constexpr float CoverTop = 3.5f;
		Require(Near(MeasureVisibilityBehind(fixture, CoverTop), 0.75f), "Standing upper body must be seen over the cover");
		RunTransition(fixture, true);
		Require(Near(MeasureVisibilityBehind(fixture, CoverTop), 0.0f), "Crouched player must hide behind the cover");

		// 7. 家具が低く、しゃがんでも頭だけ出ている場合は、その分だけ従来どおり見える。
		// しゃがんだ頭へのレイは奥の面でも約1.8を通り、しゃがんだ左右へのレイは手前の面で約-0.58を通る。
		constexpr float LowCoverTop = 0.6f;
		Require(Near(MeasureVisibilityBehind(fixture, LowCoverTop), 0.25f), "Exposed head must still be seen");
		MeasureVisibilityBehind(fixture, -100.0f);

		// 8. 立ち上がりの途中で頭上が塞がれると、そこからしゃがみへ戻り、マーカーはその時点のしゃがみ量に従う。
		Step(fixture, true);
		for (int i = 0; i < 5; ++i)
		{
			Step(fixture);
		}
		const float interruptedAmount = fixture.mover->GetCrouchAmount();
		Require(interruptedAmount > 0.0f && interruptedAmount < 1.0f, "Stand up must be in progress");
		RequireMarkersFollowCrouch(fixture, "Rising markers");
		GameObject* ceiling = GameObject::Instantiate("Ceiling");
		ceiling->GetTransform()->SetLocalPosition(Vector3(0.0f, 6.0f, 0.0f));
		ceiling->AddComponent<BoxCollider>()->SetSize(20.0f, 4.0f, 20.0f);
		// 実行中に作ったオブジェクトはシーンの開始処理で配置しないと、Castの探索対象に入らない。
		fixture.scene->StartRuntime();
		Step(fixture);
		Require(fixture.mover->GetCrouchAmount() >= interruptedAmount - 0.0001f, "Blocked stand up must turn back to crouching");
		RequireMarkersFollowCrouch(fixture, "Markers after the blocked stand up");
		for (int i = 0; i < 60; ++i)
		{
			Step(fixture);
			RequireMarkersFollowCrouch(fixture, "Markers returning to crouch");
		}
		Require(fixture.mover->GetCrouchAmount() == 1.0f, "Blocked stand up must end crouched");
		Require(fixture.markers[0]->GetLocalPosition() == firstCrouched[0], "Returned crouch must match the normal crouch layout");
	}

	/**
	 * @brief AlphaSceneの実データで、Play中のしゃがみにマーカーと描画されるカプセルが追従し、Stopで保存配置へ戻ることを確かめる
	 */
	void TestAlphaScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();

		auto findMarkers = [](Scene* target)
		{
			std::array<Transform*, MarkerCount> result{};
			for (int i = 0; i < MarkerCount; ++i)
			{
				GameObject* marker = target->FindGameObject(MarkerNames[i]);
				Require(marker != nullptr, std::string("AlphaScene must contain ") + MarkerNames[i]);
				result[i] = marker->GetTransform();
			}
			return result;
		};
		std::array<Transform*, MarkerCount> markers = findMarkers(scene);
		for (int i = 0; i < MarkerCount; ++i)
		{
			Require(markers[i]->GetLocalPosition() == StandingMarkers[i], std::string("AlphaScene layout changed: ") + MarkerNames[i]);
		}

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		StepRuntime(scene, 0.0f);
		markers = findMarkers(scene);
		GameObject* player = scene->FindGameObject("Player");
		GameObject* markerRootObject = scene->FindGameObject("PlayerMarkerCollider");
		Require(player && markerRootObject, "AlphaScene must contain the player and its marker root");
		PlayerMover* mover = player->GetComponent<PlayerMover>();
		PlayerColliderMarker* markerRoot = markerRootObject->GetComponent<PlayerColliderMarker>();
		Require(mover && markerRoot, "AlphaScene player must have PlayerMover and PlayerColliderMarker");

		// PlayerMoverが高さを変えるのは最初のCapsuleColliderだけなので、別のカプセルがあると立ち姿勢のまま残り、
		// デバッグ表示や他の判定でしゃがみが反映されない。プレイヤーのカプセルは1つだけで、それが描画されていなければならない。
		std::vector<CapsuleCollider*> drawnCapsules;
		int capsuleCount = 0;
		for (const std::unique_ptr<Component>& component : player->mComponents)
		{
			CapsuleCollider* capsule = dynamic_cast<CapsuleCollider*>(component.get());
			if (!capsule)
			{
				continue;
			}
			++capsuleCount;
			if (capsule->IsDrawColliderEnabled())
			{
				drawnCapsules.push_back(capsule);
			}
		}
		Require(capsuleCount == 1, "AlphaScene player must have only the capsule resized by PlayerMover");
		Require(drawnCapsules.size() == 1 && drawnCapsules[0] == player->GetComponent<CapsuleCollider>(),
			"The capsule resized by PlayerMover must be drawn");
		const float standingTop = drawnCapsules[0]->GetWorldCapsule().top.y;

		// 起床演出などシーン全体の更新に左右されないよう、しゃがみの遷移はPlayerMoverを直接進める。
		squatRequested = true;
		mover->RequestSquat();
		squatRequested = false;
		mover->UpdateSquat(1.0f);
		Require(mover->GetCrouchAmount() == 1.0f, "AlphaScene player must crouch");
		markerRoot->CollectCollider();
		const float floor = player->GetComponent<CapsuleCollider>()->GetCenter().y - player->GetComponent<CapsuleCollider>()->GetHeight() * 0.5f;
		const float crouchedRate = (mover->GetSquatHeight() - floor) / (mover->GetStandingHeight() - floor);
		for (int i = 0; i < MarkerCount; ++i)
		{
			const Vector3 local = markers[i]->GetLocalPosition();
			const float expectedY = floor + (StandingMarkers[i].y - floor) * crouchedRate;
			Require(Near(local.y, expectedY) && local.x == StandingMarkers[i].x, std::string("AlphaScene crouched marker: ") + MarkerNames[i]);
			std::cout << "AlphaScene " << MarkerNames[i] << ": " << StandingMarkers[i].y << " -> " << local.y << '\n';
		}
		const float crouchedTop = drawnCapsules[0]->GetWorldCapsule().top.y;
		std::cout << "AlphaScene drawn capsule top sphere center: " << standingTop << " -> " << crouchedTop << '\n';
		Require(crouchedTop < standingTop - 1.0f, "Drawn capsule must shrink while crouching");

		// しゃがんだままStopしても、Edit側の配置は保存されたJSONのまま戻る。
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		markers = findMarkers(manager.GetCurrentScene());
		for (int i = 0; i < MarkerCount; ++i)
		{
			Require(markers[i]->GetLocalPosition() == StandingMarkers[i], std::string("Stop must restore the saved layout: ") + MarkerNames[i]);
		}
	}
}

// OS入力だけを置き換え、しゃがみの入力をテストから直接与える。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Triggered(Action action) { return sIsEnabled && action == Action::Squat && squatRequested; }
bool InputAction::Pressed(Action) { return false; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return { 0.0f, 0.0f }; }

/**
 * @brief しゃがみ姿勢に視認マーカーが追従し、敵の視覚の遮蔽判定へ反映されることを検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		TestSyntheticScene(projectDir);
		TestAlphaScene();

		SceneManager::GetInstance().Uninit();
		std::cout << "PASS: edit untouched, standing layout, smooth crouch/stand, no drift, cover hides crouch, exposed head seen, "
			"blocked stand up, drawn capsule shrinks, AlphaScene data, stop restores layout\n";
		std::cout.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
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
