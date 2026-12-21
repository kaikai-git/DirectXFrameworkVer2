#include "Component/Environment/VentCoverBehaviour.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Item/LighterItem.h"
#include "Component/Player/PlayerDetector.h"
#include "Component/Player/PlayerInventory.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "InputAction.h"
#include "MeshRenderer.h"
#include "Physics/Physics.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float Epsilon = 0.0001f;

	// 通気口カバーのモデル(GEO_DuctLouver)を囲む箱。モデルの原点は下端中央で、部屋側が+Z。
	const Vector3 CoverBoxCenter(0.0f, 1.575f, -0.145f);
	const Vector3 CoverBoxSize(3.55f, 3.15f, 0.41f);

	/** @brief 検証に使うプレイヤーのフィクスチャ */
	struct PlayerFixture
	{
		GameObject* player = nullptr;
		GameObject* camera = nullptr;
		PlayerDetector* detector = nullptr;
		PlayerInventory* inventory = nullptr;
	};

	/** @brief 検証に使うカバーのフィクスチャ */
	struct CoverFixture
	{
		GameObject* object = nullptr;
		VentCoverBehaviour* cover = nullptr;
		BoxCollider* collider = nullptr;
		MeshRenderer* renderer = nullptr;
	};

	/**
	 * @brief 調査レイを撃つカメラと所持品を持ったプレイヤーを作る
	 * @param name GameObjectの名前
	 * @param position プレイヤーの位置。カメラはこの位置から+Zを向く
	 * @return 作成したプレイヤーのフィクスチャ
	 */
	PlayerFixture MakePlayer(const std::string& name, const Vector3& position)
	{
		PlayerFixture fixture;
		fixture.player = GameObject::Instantiate(name);
		fixture.player->LoadGameObject({ {"Name", name}, {"Tag", 1} });
		fixture.player->GetTransform()->SetLocalPosition(position);
		fixture.detector = fixture.player->AddComponent<PlayerDetector>();
		fixture.inventory = fixture.player->AddComponent<PlayerInventory>();
		fixture.camera = GameObject::Instantiate(name + "Camera");
		fixture.camera->AddComponent<CameraComponent>();
		fixture.camera->GetTransform()->SetParent(fixture.player->GetTransform(), false);
		return fixture;
	}

	/**
	 * @brief AlphaSceneと同じ構成のカバー（見た目・箱の当たり判定・VentCoverBehaviour）を作る
	 * @param name GameObjectの名前
	 * @param position カバーの下端中央の位置
	 * @return 作成したカバーのフィクスチャ
	 */
	CoverFixture MakeCover(const std::string& name, const Vector3& position)
	{
		CoverFixture fixture;
		fixture.object = GameObject::Instantiate(name);
		fixture.object->GetTransform()->SetLocalPosition(position);
		fixture.renderer = fixture.object->AddComponent<MeshRenderer>();
		fixture.renderer->SetModel("GEO_DuctLouver", "GEO_DuctLouver");
		fixture.collider = fixture.object->AddComponent<BoxCollider>();
		fixture.collider->SetSize(CoverBoxSize.x, CoverBoxSize.y, CoverBoxSize.z);
		fixture.collider->SetCenter(CoverBoxCenter.x, CoverBoxCenter.y, CoverBoxCenter.z);
		fixture.cover = fixture.object->AddComponent<VentCoverBehaviour>();
		return fixture;
	}

	/**
	 * @brief 実際のループと同じく、調べる通知と更新を1フレーム分行う
	 * @param cover 対象のカバー
	 * @param player 調べるプレイヤー
	 * @param deltaTime フレームの経過時間
	 */
	void HoldOneFrame(VentCoverBehaviour* cover, GameObject* player, float deltaTime)
	{
		cover->OnInteracting(player);
		StepRuntime(cover, deltaTime);
	}

	/**
	 * @brief 長押しの進行・中断・取り外しと、外れた後に調査レイと移動の判定から消えることを確認する
	 * @param scene テストシーン
	 */
	void TestRemoval(Scene* scene)
	{
		// カメラの正面5mにカバーの中央が来るよう、下端を視線より1.5m下へ置く。
		const PlayerFixture playerFixture = MakePlayer("Player", Vector3::Zero);
		const CoverFixture coverFixture = MakeCover("Cover", Vector3(0.0f, -1.5f, 5.0f));
		GameObject* player = playerFixture.player;
		VentCoverBehaviour* cover = coverFixture.cover;
		Require(cover->SaveComponent().at("RemoveDuration") == 1.5f, "New covers must default to 1.5 seconds");
		cover->LoadComponent({ {"RemoveDuration", 3.0f} });

		// 生成待ちのオブジェクトは次の更新でシーンへ入り、調査レイの対象になる。
		scene->UpdateEditor(0.0f);
		player->StartRuntime();
		coverFixture.object->StartRuntime();
		InputAction::ChangeActionMap(ActionMap::Player);

		Require(coverFixture.object->GetLayer() == Layer::Interactable, "Cover must join the interactable layer");
		Require(std::fabs(cover->GetRemainingRatio() - 1.0f) < Epsilon, "Cover must start fully attached");
		Require(cover->CanHoldProgress(player), "Cover must be removable with empty hands by default");
		StepRuntime(playerFixture.detector, 0.0f);
		Require(playerFixture.detector->FindInteractableObject() == coverFixture.object, "Aim ray must find the cover");

		// 作業音は発生元ごとに管理されるため、カバーのGameObjectを指定して鳴っているかを調べる。
		SoundManager& sound = SoundManager::GetInstance();
		const auto isRemoveSoundPlaying = [&]() { return sound.IsSEPlaying(SELabel::VentCover, coverFixture.object); };
		Require(!isRemoveSoundPlaying(), "Remove sound must not play before holding");

		// 1秒調べると残量が1/3減り、手を離しても進行は残る。
		cover->OnInteractStart(player);
		HoldOneFrame(cover, player, 1.0f);
		Require(std::fabs(cover->GetRemainingRatio() - 2.0f / 3.0f) < Epsilon, "Remaining ratio must follow the elapsed time");
		Require(isRemoveSoundPlaying(), "Remove sound must play while holding");
		cover->OnInteractEnd(player);
		Require(!isRemoveSoundPlaying(), "Releasing must stop the remove sound");
		StepRuntime(cover, 1.0f);
		Require(std::fabs(cover->GetRemainingRatio() - 2.0f / 3.0f) < Epsilon, "Releasing must keep the progress but not advance it");
		Require(!isRemoveSoundPlaying(), "Remove sound must stay stopped after releasing");

		// 視線を外すと終了通知が来なくても進まず、作業音も止まる。
		HoldOneFrame(cover, player, 0.0f);
		Require(isRemoveSoundPlaying(), "Holding again must restart the remove sound");
		StepRuntime(cover, 1.0f);
		Require(std::fabs(cover->GetRemainingRatio() - 2.0f / 3.0f) < Epsilon, "Frames without OnInteracting must not advance");
		Require(!isRemoveSoundPlaying(), "Looking away must stop the remove sound");
		Require(!cover->IsRemoved(), "Cover must stay attached before the duration");
		Require(coverFixture.object->IsActive(), "Cover must stay in place before removal");

		// 残りの2秒を調べ切ると外れ、GameObjectごと非アクティブになる。
		HoldOneFrame(cover, player, 1.9f);
		Require(!cover->IsRemoved(), "Cover must not come off before the duration");
		Require(isRemoveSoundPlaying(), "Remove sound must keep playing until the cover comes off");
		HoldOneFrame(cover, player, 0.2f);
		Require(cover->IsRemoved(), "Cover must come off after the duration");
		// 非アクティブになると更新で止められないため、外れた時点で止まっている必要がある。
		Require(!isRemoveSoundPlaying(), "Removing the cover must stop the remove sound");
		Require(std::fabs(cover->GetRemainingRatio()) < Epsilon, "Removed cover must report an empty ratio");
		Require(!coverFixture.object->IsActive(), "Removed cover must be deactivated");
		Require(!cover->CanHoldProgress(player), "Removed cover must not show the hold prompt");

		// 外れたカバーは調査レイにも移動の判定にも掛からない。
		StepRuntime(playerFixture.detector, 0.0f);
		Require(playerFixture.detector->FindInteractableObject() == nullptr, "Removed cover must not be aimed at");
		Physics::Capsule capsule;
		capsule.bottom = Vector3(0.0f, -0.5f, 2.0f);
		capsule.top = Vector3(0.0f, 0.5f, 2.0f);
		capsule.radius = 0.4f;
		Require(!Physics::CapsuleCast(capsule, Vector3(0.0f, 0.0f, 6.0f), player).isHit, "Player must pass through the opened vent");

		player->Destroy();
		coverFixture.object->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 作業音の定義が、追加した音源と調べ続ける間途切れないループ設定で読み込まれていることを確認する
	 */
	void TestRemoveSoundDefinition()
	{
		Require(FindSELabel("VentCover") == SELabel::VentCover, "VentCover must be found by name");
		const SoundData& definition = SoundDataBase::GetInstance().GetDefinition(SELabel::VentCover);
		Require(definition.assetKey == "SE_VentCover", "VentCover must use SE_VentCover");
		Require(definition.loop, "VentCover must loop so long removals do not go silent");
		Require(!AssetRegistry::GetInstance().GetSoundPath("SE_VentCover").empty(), "SE_VentCover must be registered as a sound asset");
	}

	/**
	 * @brief 工具を指定した場合は、手に持つまで進まないことを確認する
	 * @param scene テストシーン
	 */
	void TestRequiredItem(Scene* scene)
	{
		const PlayerFixture playerFixture = MakePlayer("ToolPlayer", Vector3(0.0f, 100.0f, 0.0f));
		const CoverFixture coverFixture = MakeCover("ToolCover", Vector3(0.0f, 98.5f, 5.0f));
		VentCoverBehaviour* cover = coverFixture.cover;
		cover->LoadComponent({ {"RemoveDuration", 1.0f}, {"RequiredItemId", "crowbar"} });
		scene->UpdateEditor(0.0f);
		playerFixture.player->StartRuntime();
		coverFixture.object->StartRuntime();

		HoldOneFrame(cover, playerFixture.player, 5.0f);
		Require(!cover->IsRemoved() && std::fabs(cover->GetRemainingRatio() - 1.0f) < Epsilon, "Empty hands must not remove a cover that needs a tool");
		Require(!cover->CanHoldProgress(playerFixture.player), "Hold prompt must stay hidden without the tool");

		// 拾ったアイテムは手に持つ状態になる。スロットの参照はシーン内を探すため、先にシーンへ入れる。
		GameObject* crowbarObject = GameObject::Instantiate("Crowbar");
		ItemComponent* crowbar = crowbarObject->AddComponent<ItemComponent>();
		LighterItem* lighter = GameObject::Instantiate("VentLighter")->AddComponent<LighterItem>();
		crowbar->LoadComponent({ {"ItemId", "crowbar"} });
		scene->StartEditor();
		lighter->OnInteracted(playerFixture.player);
		crowbar->OnInteracted(playerFixture.player);
		Require(lighter->IsHeld() && crowbar->IsHeld() && playerFixture.inventory->GetSelectedItem() == crowbar,
			"The crowbar must remain selectable for the vent while holding the lighter");
		HoldOneFrame(cover, playerFixture.player, 1.0f);
		Require(cover->IsRemoved(), "Holding the tool must remove the cover");

		playerFixture.player->Destroy();
		coverFixture.object->Destroy();
		crowbarObject->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 設定値はシーンへ保存され、Play中の進行は保存されないことを確認する
	 * @param scene テストシーン
	 */
	void TestSerialization(Scene* scene)
	{
		const CoverFixture source = MakeCover("SaveCover", Vector3::Zero);
		source.cover->LoadComponent({ {"RemoveDuration", 4.5f}, {"RequiredItemId", "crowbar"}, {"PromptName", "vent"} });
		const nlohmann::json saved = source.cover->SaveComponent();
		Require(saved.value("RemoveDuration", 0.0f) == 4.5f, "Remove duration must be saved");
		Require(saved.value("RequiredItemId", std::string{}) == "crowbar", "Required item must be saved");
		Require(saved.value("PromptName", std::string{}) == "vent", "Prompt name must be saved");
		Require(!saved.contains("ElapsedTime") && !saved.contains("IsRemoved"), "Runtime progress must not be saved");

		const CoverFixture restored = MakeCover("LoadCover", Vector3::Zero);
		restored.cover->LoadComponent(saved);
		Require(restored.cover->GetHoldPromptName() == "vent", "Prompt name must be restored");

		source.object->Destroy();
		restored.object->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief AlphaSceneのダクト入口・出口のカバーが通行を止め、外すとダクトへ入れることを確認する
	 * @details
	 * - AlphaSceneの親子関係を反映し、監禁部屋を基準に通行判定用のカプセルを作る
	 * - 入口と出口でカバーが通行を止めることを確認し、長押しが1.5秒に達した時点で通れることを検証する
	 */
	void TestAlphaScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		// 読込直後はParentUUIDによる親子付けが済んでおらずワールド行列が単位行列のままなので、
		// エディターと同じく開始処理と1フレーム分の更新を通してから判定する。
		scene->StartEditor();
		scene->UpdateEditor(0.0f);

		GameObject* root = scene->FindGameObject("ContainmentRoot");
		Require(root != nullptr, "ContainmentRoot must exist");
		// 家の親(StageRoot)は拡大されているため、Blenderで測った寸法のまま書けるよう監禁部屋のローカル座標で指定して変換する。
		const Matrix rootWorld = root->GetTransform()->GetMutableWorldMatrix();
		const float scale = Vector3::TransformNormal(Vector3::UnitX, rootWorld).Length();

		/** @brief ダクトの高さに収まる、しゃがんだプレイヤー相当のカプセルを監禁部屋のローカル座標で作る */
		const auto makeCapsule = [&](float x, float z)
		{
			constexpr float LocalRadius = 0.4f;
			const float bottomY = -2.0615f + LocalRadius + 0.05f;
			Physics::Capsule capsule;
			capsule.bottom = Vector3::Transform(Vector3(x, bottomY, z), rootWorld);
			capsule.top = Vector3::Transform(Vector3(x, bottomY + 1.6f, z), rootWorld);
			capsule.radius = LocalRadius * scale;
			return capsule;
		};

		struct Opening
		{
			const char* coverName;
			float startX;
			float startZ;
			Vector3 localMove;	//部屋からダクトの奥へ向かう移動量
		};
		// 入口は監禁部屋から-Z、出口はサービスルームから+Xへ進むとダクトに入る。
		const Opening openings[] = {
			{ "ContainmentDuctEntranceLouver", 53.54f, 17.0f, Vector3(0.0f, 0.0f, -4.0f) },
			{ "ContainmentDuctExitLouver", 42.5f, -7.22f, Vector3(4.0f, 0.0f, 0.0f) },
		};
		for (const Opening& opening : openings)
		{
			GameObject* object = scene->FindGameObject(opening.coverName);
			Require(object != nullptr, std::string(opening.coverName) + " must exist");
			VentCoverBehaviour* cover = object->GetComponent<VentCoverBehaviour>();
			Require(cover != nullptr && object->GetComponent<BoxCollider>() != nullptr, std::string(opening.coverName) + " must be a removable cover");
			cover->StartRuntime();
			Require(object->GetLayer() == Layer::Interactable, std::string(opening.coverName) + " must be interactable");

			const Physics::Capsule capsule = makeCapsule(opening.startX, opening.startZ);
			const Vector3 movement = Vector3::TransformNormal(opening.localMove, rootWorld);
			const Physics::SweepHit blocked = Physics::CapsuleCast(capsule, movement);
			Require(blocked.isHit && blocked.hitObject == object, std::string(opening.coverName) + " must block the opening");

			HoldOneFrame(cover, nullptr, 1.25f);
			Require(!cover->IsRemoved(), std::string(opening.coverName) + " must stay attached before 1.5 seconds");
			HoldOneFrame(cover, nullptr, 0.25f);
			Require(cover->IsRemoved(), std::string(opening.coverName) + " must come off at 1.5 seconds");
			const Physics::SweepHit passed = Physics::CapsuleCast(capsule, movement);
			Require(!passed.isHit, std::string(opening.coverName) + " must let the player into the duct after removal but hit " +
				(passed.hitObject ? passed.hitObject->GetName() : std::string("(null)")));
		}
	}
}

/**
 * @brief 通気口カバーの長押しによる取り外しと、AlphaSceneでの配置を検証する
 * @return すべて成功した場合は0、それ以外は1
 */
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
		// SoundManagerは最初の利用時に全SEを読み込むため、その前に定義を読み込んでおく。
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/VentCoverBehaviourTests";
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);

		TestRemoveSoundDefinition();
		TestRemoval(scene);
		TestRequiredItem(scene);
		TestSerialization(scene);
		TestAlphaScene();

		manager.Uninit();
		std::cout << "PASS: remove sound, hold progress, release behaviour, removal, required tool, serialization, AlphaScene duct openings\n";
		std::cout.flush();
		// AlphaSceneを開いた後は静的オブジェクトの破棄でプロセスが終わらない場合があるため、ここで終える。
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
