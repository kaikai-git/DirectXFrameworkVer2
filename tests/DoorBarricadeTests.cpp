#include "Component/Environment/DoorBarricade.h"
#include "Component/Environment/DoorBehaviour.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Item/LighterItem.h"
#include "Component/Player/PlayerDetector.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/UI/HoldProgressPrompt.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "Prefab/PrefabInstance.h"
#include "Prefab/PrefabUtility.h"
#include "RenderTestSupport.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include "UIText.h"
#include "EngineTestSupport.h"
#include <ScreenGrab.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <wincodec.h>
#include "RuntimeTestSupport.h"
#pragma comment(lib, "windowscodecs.lib")

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr float Epsilon = 0.0001f;

	/** @brief 検証に使うプレイヤーのフィクスチャ */
	struct PlayerFixture
	{
		GameObject* player = nullptr;
		GameObject* camera = nullptr;
		PlayerDetector* detector = nullptr;
		PlayerInventory* inventory = nullptr;
	};

	/** @brief 検証に使うドアのフィクスチャ */
	struct DoorFixture
	{
		GameObject* door = nullptr;
		DoorBehaviour* behaviour = nullptr;
		DoorBarricade* barricade = nullptr;
	};

	/** @brief 検証に使うプロンプトUIのフィクスチャ */
	struct PromptFixture
	{
		GameObject* root = nullptr;
		HoldProgressPrompt* prompt = nullptr;
		Image* ring = nullptr;
		Image* keyIcon = nullptr;
		UIText* holdText = nullptr;
		UIText* nameText = nullptr;
	};

	/**
	 * @brief 同梱プレハブからプロンプトUIを作り、Play開始状態にする
	 * @param scene テストシーン
	 * @return 作成したプロンプトUIのフィクスチャ
	 */
	PromptFixture MakePrompt(Scene* scene)
	{
		PromptFixture fixture;
		fixture.root = PrefabUtility::InstantiatePrefab("HoldProgressPrompt");
		Require(fixture.root != nullptr, "Hold prompt prefab must load");
		Require(fixture.root->GetLayer() == Layer::UI, "Hold prompt must be drawn by the UI pass");
		// 参照はシーン内を探すため、生成待ちのオブジェクトをシーンへ入れてから解決する。
		scene->UpdateEditor(0.0f);
		fixture.prompt = fixture.root->GetComponent<HoldProgressPrompt>();
		GameObject* ringObject = scene->FindGameObject("HoldProgressRing");
		GameObject* holdTextObject = scene->FindGameObject("HoldProgressText");
		GameObject* nameTextObject = scene->FindGameObject("HoldProgressName");
		GameObject* keyIconObject = scene->FindGameObject("HoldProgressKeyIcon");
		Require(fixture.prompt && ringObject && holdTextObject && nameTextObject && keyIconObject, "Hold prompt prefab must contain its parts");
		fixture.ring = ringObject->GetComponent<Image>();
		fixture.keyIcon = keyIconObject->GetComponent<Image>();
		fixture.holdText = holdTextObject->GetComponent<UIText>();
		fixture.nameText = nameTextObject->GetComponent<UIText>();
		Require(fixture.ring && fixture.keyIcon && fixture.holdText && fixture.nameText, "Hold prompt parts must draw with Image and UIText");
		Require(fixture.ring->IsEnabled() && fixture.keyIcon->IsEnabled(), "Prompt must stay visible in Edit for layout");
		// キー画像は輪の手前に描くため、描画順の早い輪より後ろに並べる。
		const std::vector<GameObject*>& parts = fixture.root->GetChildren();
		const auto ringOrder = std::find(parts.begin(), parts.end(), ringObject);
		const auto keyOrder = std::find(parts.begin(), parts.end(), keyIconObject);
		Require(ringOrder != parts.end() && keyOrder != parts.end() && ringOrder < keyOrder, "Key icon must be drawn over the ring");
		fixture.root->StartRuntime();
		return fixture;
	}

	/**
	 * @brief +Zを向くカメラを子に持つプレイヤーを作る
	 * @param name GameObjectの名前。Tagで探されるため、複数作る場合も区別だけに使う
	 * @param position プレイヤーの位置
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
	 * @brief 蝶番を基点とする標準寸法のドアを、封鎖を付けて作る
	 * @param name GameObjectの名前
	 * @param position 蝶番の位置
	 * @return 作成したドアのフィクスチャ
	 */
	DoorFixture MakeDoor(const std::string& name, const Vector3& position)
	{
		DoorFixture fixture;
		fixture.door = GameObject::Instantiate(name);
		fixture.door->GetTransform()->SetLocalPosition(position);
		BoxCollider* collider = fixture.door->AddComponent<BoxCollider>();
		collider->SetSize(3.86f, 6.44f, 0.67f);
		collider->SetCenter(1.93f, 3.28f, 0.0f);
		GameObject* hinge = GameObject::Instantiate(name + "Hinge");
		hinge->GetTransform()->SetParent(fixture.door->GetTransform(), false);
		fixture.behaviour = fixture.door->AddComponent<DoorBehaviour>();
		fixture.behaviour->LoadComponent({ {"HingeObject", hinge->GetUUID()} });
		fixture.barricade = fixture.door->AddComponent<DoorBarricade>();
		return fixture;
	}

	/**
	 * @brief 指定のIDのアイテムをプレイヤーに拾わせる
	 * @param scene テストシーン
	 * @param fixture 拾うプレイヤー
	 * @param itemId アイテムのID
	 * @return 拾ったアイテム
	 */
	ItemComponent* GiveItem(Scene* scene, const PlayerFixture& fixture, const std::string& itemId)
	{
		GameObject* object = GameObject::Instantiate(itemId + "Object");
		ItemComponent* item = object->AddComponent<ItemComponent>();
		item->LoadComponent({ {"ItemId", itemId} });
		// スロットの参照はシーン内を探すため、生成待ちのままでは拾えない。
		scene->StartEditor();
		item->OnInteracted(fixture.player);
		Require(item->IsInInventory(), "Item pickup failed");
		return item;
	}

	/**
	 * @brief 実際のループと同じく、調べる通知と更新を1フレーム分行う
	 * @param barricade 対象の封鎖
	 * @param player 調べるプレイヤー
	 * @param deltaTime フレームの経過時間
	 */
	void HoldOneFrame(DoorBarricade* barricade, GameObject* player, float deltaTime)
	{
		barricade->OnInteracting(player);
		StepRuntime(barricade, deltaTime);
	}

	/**
	 * @brief 外れていない板の枚数を数える
	 * @param barricade 対象の封鎖
	 * @return 表示されている板の枚数
	 */
	int CountActivePlanks(const DoorBarricade* barricade)
	{
		int count = 0;
		for (const GameObjectReference& reference : barricade->GetPlanks())
		{
			GameObject* plank = reference.Get();
			Require(plank != nullptr, "Plank reference must resolve");
			if (plank->IsActive())
			{
				++count;
			}
		}
		return count;
	}

	/**
	 * @brief 枚数の設定に合わせて板が作られ、ドアの子として等倍で並ぶことを検証する
	 * @param scene テストシーン
	 */
	void TestPlankSync(Scene* scene)
	{
		const DoorFixture fixture = MakeDoor("SyncDoor", Vector3(0.0f, 100.0f, 0.0f));
		DoorBarricade* barricade = fixture.barricade;
		Require(barricade->GetPlanks().empty(), "Planks must not exist before the first update");

		// 生成した板は次のフレームの開始時にシーンへ入る。
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 3, "Default plank count must be three");
		Require(fixture.door->GetChildren().size() == 4, "Planks must be children of the door beside the hinge");

		float previousY = 1000.0f;
		for (const GameObjectReference& reference : barricade->GetPlanks())
		{
			GameObject* plank = reference.Get();
			Require(plank != nullptr, "Plank must resolve after the scene update");
			Require(plank->GetParent() == fixture.door, "Plank must follow the door");
			Require(plank->GetComponent<MeshRenderer>() != nullptr, "Plank must come from the plank prefab");
			// プレハブのインスタンスを子に持つとドア側をプレハブとして保存できないため、紐付けを残さない。
			Require(plank->GetComponent<PrefabInstance>() == nullptr, "Plank must not stay linked to its prefab");
			Require(Vector3::Distance(plank->GetTransform()->GetLocalScale(), Vector3::One) < Epsilon, "Plank must not double the door scale");
			const float localY = plank->GetTransform()->GetLocalPosition().y;
			Require(localY < previousY, "Planks must be arranged from the top");
			previousY = localY;
		}
		Require(PrefabUtility::CanSaveAsPrefab(fixture.door), "Door with planks must stay savable as a prefab");

		// Inspectorでの枚数変更は次の更新で反映され、減らした分は破棄される。
		barricade->LoadComponent({ {"PlankCount", 5} });
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 5, "Raising the count must add planks");
		Require(fixture.door->GetChildren().size() == 6, "Added planks must be children of the door");
		barricade->LoadComponent({ {"PlankCount", 2} });
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 2, "Lowering the count must remove planks");
		Require(fixture.door->GetChildren().size() == 3, "Removed planks must leave the door");

		// 範囲外の枚数はJSONから読み込んでも上限へ収める。
		barricade->LoadComponent({ {"PlankCount", 100} });
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 8, "Plank count must be clamped to the maximum");

		// 階層から削除された板は作り直し、設定した枚数を保つ。
		barricade->LoadComponent({ {"PlankCount", 3} });
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		barricade->GetPlanks().front().Get()->Destroy();
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 3 && CountActivePlanks(barricade) == 3, "Deleted plank must be recreated");

		fixture.door->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 工具の有無、板の外れ方、手を離したときの保持、ドアの解放を実際の視線判定込みで検証する
	 * @param scene テストシーン
	 */
	void TestPrying(Scene* scene)
	{
		// カメラ正面にドアの中央が来るよう置く。ドアの手前の面はz=9.665になる。
		const PlayerFixture playerFixture = MakePlayer("Player", Vector3::Zero);
		const DoorFixture doorFixture = MakeDoor("Door", Vector3(-1.93f, -3.28f, 10.0f));
		GameObject* player = playerFixture.player;
		DoorBarricade* barricade = doorFixture.barricade;
		DoorBehaviour* door = doorFixture.behaviour;
		barricade->LoadComponent({ {"PlankCount", 3}, {"PryDuration", 6.0f} });

		// Editのプレビューで板を作ってからPlayへ入る。
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		player->StartRuntime();
		doorFixture.door->StartRuntime();
		InputAction::ChangeActionMap(ActionMap::Player);

		const PromptFixture promptFixture = MakePrompt(scene);
		Require(!promptFixture.prompt->IsVisible() && !promptFixture.ring->IsEnabled(), "Prompt must start hidden in Play");

		/** @brief 視線判定とプロンプトUIを1フレーム更新し、プロンプトが表示されたかを返す */
		const auto isPromptShown = [&]
		{
			StepRuntime(playerFixture.detector, 0.0f);
			StepRuntime(promptFixture.prompt, 0.0f);
			return promptFixture.prompt->IsVisible();
		};

		Require(doorFixture.door->GetLayer() == Layer::Interactable, "Door must join the interactable layer");
		Require(door->IsLocked(), "Barricaded door must start locked");
		Require(std::fabs(barricade->GetRemainingRatio() - 1.0f) < Epsilon, "Barricade must start full");
		Require(CountActivePlanks(barricade) == 3, "All planks must start attached");

		// 手前の板が視線を遮ると調べられなくなるため、子の板を挟んでもドアを検出できることを確かめる。
		StepRuntime(playerFixture.detector, 0.0f);
		Require(playerFixture.detector->FindInteractableObject() == doorFixture.door, "Planks must not hide the door from the aim ray");

		// バールを持っていない間は、いくら調べても進まない。
		barricade->OnInteractStart(player);
		for (int frame = 0; frame < 600; ++frame)
		{
			HoldOneFrame(barricade, player, 1.0f / 60.0f);
		}
		barricade->OnInteractEnd(player);
		Require(barricade->GetRemovedPlankCount() == 0 && CountActivePlanks(barricade) == 3, "Empty hands must not remove planks");
		Require(std::fabs(barricade->GetRemainingRatio() - 1.0f) < Epsilon, "Empty hands must not advance");
		Require(door->IsLocked(), "Empty hands must not unlock the door");
		Require(!isPromptShown(), "Prompt must stay hidden without the tool");

		// 別のアイテムを持っていても進まない。
		ItemComponent* bottle = GiveItem(scene, playerFixture, "bottle");
		HoldOneFrame(barricade, player, 3.0f);
		Require(std::fabs(barricade->GetRemainingRatio() - 1.0f) < Epsilon, "Wrong item must not advance");
		Require(!isPromptShown(), "Prompt must stay hidden with the wrong item");

		// バールを拾うと手に持つ状態になる。視線がドアにある間だけプロンプトを出す。
		ItemComponent* crowbar = GiveItem(scene, playerFixture, "crowbar");
		Require(crowbar->IsHeld() && playerFixture.inventory->GetSelectedItem() == crowbar, "Crowbar must be in hand");
		LighterItem* lighter = GameObject::Instantiate("PryingLighter")->AddComponent<LighterItem>();
		scene->StartEditor();
		lighter->OnInteracted(player);
		Require(lighter->IsHeld() && crowbar->IsHeld() && playerFixture.inventory->GetSelectedItem() == crowbar,
			"Picking up a lighter must keep the crowbar selected for the door");
		Require(isPromptShown(), "Prompt must appear when aiming with the tool");
		Require(promptFixture.ring->IsEnabled() && promptFixture.keyIcon->IsEnabled() && promptFixture.holdText->IsEnabled() &&
			promptFixture.nameText->IsEnabled(), "Prompt must show all of its parts");
		Require(std::fabs(promptFixture.ring->GetRadialFill() - 1.0f) < Epsilon, "Ring must start full");
		Require(promptFixture.holdText->GetText() == "HOLD", "Prompt must tell the player to hold");
		// どのキーを押し続ければよいか分かるよう、調べる操作のキーを出す。テストではInputSystemを初期化しないため既定のゲームパッドになる。
		Require(InputSystem::GetActiveDevice() == DeviceType::GamePad, "Test expects the default gamepad device");
		Require(promptFixture.keyIcon->SaveComponent().at("ImagePass") == "prompt_pad_a", "Prompt must show the interact button to hold");
		Require(promptFixture.nameText->GetText() == barricade->GetHoldPromptName(), "Prompt must show the target name");

		// 持ち替えると所持していても進まず、プロンプトも消える。
		Require(playerFixture.inventory->SelectSlot(0), "Selecting the bottle slot must succeed");
		Require(bottle->IsHeld() && !crowbar->IsHeld(), "Bottle must be in hand");
		HoldOneFrame(barricade, player, 3.0f);
		Require(std::fabs(barricade->GetRemainingRatio() - 1.0f) < Epsilon, "Crowbar left in the inventory must not advance");
		Require(!isPromptShown(), "Prompt must hide when the crowbar is put away");
		Require(playerFixture.inventory->SelectSlot(1), "Selecting the crowbar slot must succeed");

		// 視線を外すとプロンプトは消え、終了通知が来なくても進まない。
		playerFixture.camera->GetTransform()->SetLocalPosition(50.0f, 0.0f, 0.0f);
		StepRuntime(barricade, 1.0f);
		Require(!isPromptShown(), "Prompt must hide when looking away");
		Require(std::fabs(barricade->GetRemainingRatio() - 1.0f) < Epsilon, "Looking away must not advance");
		playerFixture.camera->GetTransform()->SetLocalPosition(0.0f, 0.0f, 0.0f);
		StepRuntime(playerFixture.detector, 0.0f);

		// 指定時間を枚数で等分した区間ごとに1枚ずつ外れる。6秒・3枚なら2秒ごと。
		barricade->OnInteractStart(player);
		HoldOneFrame(barricade, player, 1.9f);
		Require(barricade->GetRemovedPlankCount() == 0 && CountActivePlanks(barricade) == 3, "No plank before the first interval");
		Require(std::fabs(barricade->GetRemainingRatio() - (1.0f - 1.9f / 6.0f)) < Epsilon, "Ring must follow the elapsed time");
		HoldOneFrame(barricade, player, 0.2f);
		Require(barricade->GetRemovedPlankCount() == 1 && CountActivePlanks(barricade) == 2, "First plank after the first interval");
		Require(!barricade->GetPlanks()[0].Get()->IsActive() && barricade->GetPlanks()[1].Get()->IsActive(), "Planks must come off in order");
		HoldOneFrame(barricade, player, 2.0f);
		Require(barricade->GetRemovedPlankCount() == 2 && CountActivePlanks(barricade) == 1, "Second plank after the second interval");
		Require(door->IsLocked() && !barricade->IsCleared(), "Door must stay locked while a plank remains");
		Require(isPromptShown(), "Prompt must stay while a plank remains");
		Require(std::fabs(promptFixture.ring->GetRadialFill() - barricade->GetRemainingRatio()) < Epsilon, "Ring must show the remaining ratio");

		// 手を離すと進行は止まるが、戻らない。
		barricade->OnInteractEnd(player);
		const float ratioAtRelease = barricade->GetRemainingRatio();
		for (int frame = 0; frame < 300; ++frame)
		{
			StepRuntime(barricade, 1.0f / 60.0f);
		}
		Require(std::fabs(barricade->GetRemainingRatio() - ratioAtRelease) < Epsilon, "Releasing must keep the progress");
		Require(CountActivePlanks(barricade) == 1, "Releasing must not restore removed planks");

		// 1回の通知で進むのは1フレームだけで、更新を繰り返しても進み続けない。
		barricade->OnInteractStart(player);
		HoldOneFrame(barricade, player, 0.1f);
		const float ratioAfterHold = barricade->GetRemainingRatio();
		Require(ratioAfterHold < ratioAtRelease, "Holding again must resume");
		StepRuntime(barricade, 0.1f);
		Require(std::fabs(barricade->GetRemainingRatio() - ratioAfterHold) < Epsilon, "One notification must advance a single frame");

		// 板が残っている間は、ドアを掴めない。
		const Vector3 playerStart = player->GetTransform()->GetLocalPosition();
		const Quaternion closedRotation = doorFixture.door->GetTransform()->GetWorldRotation();
		door->OnInteractStart(player);
		player->GetTransform()->SetLocalPosition(playerStart + Vector3(-5.0f, 0.0f, 0.0f));
		door->OnInteracting(player);
		Require(std::fabs(doorFixture.door->GetTransform()->GetWorldRotation().Dot(closedRotation)) > 0.9999f, "Locked door must not rotate");
		door->OnInteractEnd(player);
		player->GetTransform()->SetLocalPosition(playerStart);

		// 指定時間に達すると最後の板が外れ、ドアが解放されてプロンプトも消える。
		// 長押しのまま板が外れても、掴む処理を経ていないドアは動かさず落ちもしない。
		StepRuntime(playerFixture.detector, 0.0f);
		HoldOneFrame(barricade, player, 2.0f);
		Require(barricade->IsCleared() && barricade->GetRemovedPlankCount() == 3, "All planks must come off at the duration");
		Require(CountActivePlanks(barricade) == 0, "No plank must remain");
		Require(barricade->GetRemainingRatio() == 0.0f, "Ring must be empty when cleared");
		Require(!door->IsLocked(), "Door must unlock when cleared");
		Require(!isPromptShown(), "Prompt must hide when cleared");
		Require(!promptFixture.ring->IsEnabled() && !promptFixture.keyIcon->IsEnabled() && !promptFixture.holdText->IsEnabled() &&
			!promptFixture.nameText->IsEnabled(), "Prompt must hide all of its parts");
		door->OnInteracting(player);
		Require(std::fabs(doorFixture.door->GetTransform()->GetWorldRotation().Dot(closedRotation)) > 0.9999f, "Door must wait for a new grab");

		// 押し直すとドアが動く。
		door->OnInteractStart(player);
		player->GetTransform()->SetLocalPosition(playerStart + Vector3(-5.0f, 0.0f, 0.0f));
		door->OnInteracting(player);
		Require(std::fabs(doorFixture.door->GetTransform()->GetWorldRotation().Dot(closedRotation)) < 0.9999f, "Unlocked door must rotate");
		door->OnInteractEnd(player);
		player->GetTransform()->SetLocalPosition(playerStart);

		// 残りの板が外れた後は調べても何も起きない。
		HoldOneFrame(barricade, player, 10.0f);
		Require(barricade->IsCleared() && barricade->GetRemovedPlankCount() == 3, "Cleared barricade must stay cleared");

		// 1フレームが長くても、到達した枚数まで取りこぼさない。
		barricade->LoadComponent({ {"PryDuration", 1.0f} });
		doorFixture.door->GetTransform()->SetLocalRotation(Vector3::Zero);
		barricade->StartRuntime();
		Require(door->IsLocked() && !barricade->IsCleared() && CountActivePlanks(barricade) == 3, "Restart must restore the barricade");
		HoldOneFrame(barricade, player, 0.7f);
		Require(barricade->GetRemovedPlankCount() == 2 && CountActivePlanks(barricade) == 1, "Long frame must remove every reached plank");

		// 時間と枚数の設定がそのまま反映される。0秒に近い設定でも落ちない。
		barricade->LoadComponent({ {"PryDuration", 0.0f} });
		barricade->StartRuntime();
		HoldOneFrame(barricade, player, 1.0f);
		Require(barricade->IsCleared() && CountActivePlanks(barricade) == 0, "Tiny duration must clear immediately");

		// 無効なComponentはドアを封鎖しない。
		barricade->SetEnabled(false);
		barricade->StartRuntime();
		Require(!door->IsLocked(), "Disabled barricade must not lock the door");
		barricade->SetEnabled(true);

		// UI操作中は調査キーが効かないため、プロンプトを出さない。
		barricade->LoadComponent({ {"PryDuration", 6.0f} });
		barricade->StartRuntime();
		Require(isPromptShown(), "Fixture must show the prompt before the action map changes");
		InputAction::ChangeActionMap(ActionMap::UI);
		Require(!isPromptShown(), "UI action map must hide the prompt");
		InputAction::ChangeActionMap(ActionMap::Player);

		// プロンプトUIの範囲外の値を受けても輪の割合は0～1に収める。
		promptFixture.ring->SetRadialFill(2.0f);
		Require(promptFixture.ring->GetRadialFill() == 1.0f, "Radial fill must clamp to the full ring");
		promptFixture.ring->SetRadialFill(-1.0f);
		Require(promptFixture.ring->GetRadialFill() == 0.0f, "Radial fill must clamp to the empty ring");

		// 文字の中央揃えはInspectorで設定でき、シーンへ保存される。
		Require(promptFixture.nameText->SaveComponent().at("Centered") == true, "Centered text must be saved");

		doorFixture.door->Destroy();
		playerFixture.player->Destroy();
		promptFixture.root->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 設定の保存と復元、進行が保存されないことを検証する
	 * @param scene テストシーン
	 */
	void TestSerialization(Scene* scene)
	{
		const DoorFixture fixture = MakeDoor("SaveDoor", Vector3(0.0f, 200.0f, 0.0f));
		DoorBarricade* barricade = fixture.barricade;
		barricade->LoadComponent({
			{"PlankCount", 4},
			{"PryDuration", 9.5f},
			{"RequiredItemId", "key"},
			{"PromptName", "Test Name"},
			{"PlankLayoutCenter", {{"x", 1.0f}, {"y", 2.0f}, {"z", 3.0f}}},
			{"PlankLayoutHeight", 4.0f},
			{"PlankTiltDegrees", 7.0f} });
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);

		const nlohmann::json saved = barricade->SaveComponent();
		Require(saved.at("PlankCount") == 4 && saved.at("RequiredItemId") == "key" && saved.at("PromptName") == "Test Name", "Settings must be saved");
		Require(std::fabs(saved.at("PryDuration").get<float>() - 9.5f) < Epsilon, "Duration must be saved");
		Require(saved.at("Planks").size() == 4, "Plank references must be saved");
		Require(!saved.contains("ElapsedTime") && !saved.contains("RemovedPlankCount") && !saved.contains("IsCleared"), "Progress must not be saved");

		// ComponentFactory経由の実際の読み込みと同じ経路で復元する。
		GameObject source;
		DoorBarricade* sourceBarricade = source.AddComponent<DoorBarricade>();
		sourceBarricade->LoadComponent(saved);
		const nlohmann::json objectJson = nlohmann::json::parse(source.SaveGameObject().dump());
		GameObject restored;
		restored.LoadGameObject(objectJson);
		DoorBarricade* restoredBarricade = restored.GetComponent<DoorBarricade>();
		Require(restoredBarricade != nullptr, "Factory must restore DoorBarricade");
		Require(restoredBarricade->SaveComponent() == saved, "Settings and plank references must roundtrip");

		// 保存済みの板はそのまま使い、読み込みで増やさない。
		barricade->LoadComponent(saved);
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 4 && fixture.door->GetChildren().size() == 5, "Loading must reuse the saved planks");
		Require(barricade->SaveComponent() == saved, "Plank references must stay stable");

		// 進めても保存内容は変わらない。
		barricade->StartRuntime();
		StepRuntime(barricade, 0.0f);
		Require(barricade->SaveComponent() == saved, "Starting Play must not change the saved settings");

		// 保存された進行は無いので、旧シーンのキーが無くても既定値で動く。
		GameObject legacy;
		DoorBarricade* legacyBarricade = legacy.AddComponent<DoorBarricade>();
		legacyBarricade->LoadComponent({ {"PlankCount", 2} });
		Require(legacyBarricade->SaveComponent().at("RequiredItemId") == "crowbar", "Missing keys must keep the defaults");
		Require(legacyBarricade->SaveComponent().at("PromptName") == reinterpret_cast<const char*>(u8"打ち付けられた板"), "Default name must be UTF-8");

		fixture.door->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/**
	 * @brief 同梱プレハブが板を生成して動作することを、実際のプレハブ読み込みで検証する
	 * @param scene テストシーン
	 */
	void TestPrefab(Scene* scene)
	{
		GameObject* root = PrefabUtility::InstantiatePrefab("HouseDoor_Barricaded");
		Require(root != nullptr, "Barricaded door prefab must load");
		Require(root->GetLayer() == Layer::Interactable, "Prefab door must be interactable");
		DoorBarricade* barricade = root->GetComponent<DoorBarricade>();
		DoorBehaviour* door = root->GetComponent<DoorBehaviour>();
		Require(barricade && door, "Prefab must contain the door and the barricade");

		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		Require(barricade->GetPlanks().size() == 3, "Prefab door must build its planks");
		// プレハブから作ったドアを更新できるよう、入れ子のインスタンスを含めない。
		for (const GameObjectReference& reference : barricade->GetPlanks())
		{
			Require(reference.Get()->GetComponent<PrefabInstance>() == nullptr, "Generated plank must not be a nested instance");
			// モデルの表は-Z向きなので、+Z側へ打ち付けた板は半回転して表が手前を向く。
			Transform* plankTransform = reference.Get()->GetTransform();
			Require(plankTransform->GetLocalPosition().z > 0.0f, "Prefab planks must sit on the +Z face");
			Require(plankTransform->GetForward().z < -0.9f, "Planks on the +Z face must turn their front outward");
		}
		Require(PrefabUtility::CanSaveAsPrefab(root), "Prefab door must stay savable");

		// プレハブの蝶番の参照が解決され、解放後に掴んでも落ちない。
		barricade->StartRuntime();
		Require(door->IsLocked(), "Prefab door must lock on start");
		door->SetLocked(false);
		GameObject* grabber = GameObject::Instantiate("Grabber");
		scene->UpdateEditor(0.0f);
		door->OnInteractStart(grabber);
		door->OnInteracting(grabber);
		door->OnInteractEnd(grabber);

		// プレハブの更新で板が消えても、次の更新で作り直される。
		Require(PrefabUtility::UpdateInstance(root) != nullptr, "Prefab update must succeed");
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);
		GameObject* updatedRoot = PrefabUtility::FindInstances("HouseDoor_Barricaded").front();
		Require(updatedRoot->GetComponent<DoorBarricade>()->GetPlanks().size() == 3, "Prefab update must rebuild the planks");

		updatedRoot->Destroy();
		grabber->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/** @brief 描画結果のうち白に近いピクセルの位置 */
	struct WhiteMask
	{
		UINT width = 0;
		UINT height = 0;
		std::vector<char> pixels;

		/** @brief 指定のピクセルが白に近いかを返す @param x 列 @param y 行 @return 白に近い場合はtrue */
		bool IsWhite(UINT x, UINT y) const
		{
			return pixels[static_cast<std::size_t>(y) * width + x] != 0;
		}

		/**
		 * @brief 指定範囲の白に近いピクセルを数える
		 * @param left 範囲の左端（含む）
		 * @param right 範囲の右端（含まない）
		 * @return 白に近いピクセルの数
		 */
		int Count(UINT left, UINT right) const
		{
			int count = 0;
			for (UINT y = 0; y < height; ++y)
			{
				for (UINT x = left; x < right; ++x)
				{
					count += IsWhite(x, y) ? 1 : 0;
				}
			}
			return count;
		}

		/**
		 * @brief 中心から指定の方向へ進み、最初に白いピクセルが現れるまでの距離を求める
		 * @param startDistance 中央の文字を避けるために飛ばす距離
		 * @param stepX 1歩の列の増分
		 * @param stepY 1歩の行の増分
		 * @return 中心からの距離。見つからなければ-1
		 */
		int FindInnerRadius(int startDistance, int stepX, int stepY) const
		{
			const int centerX = static_cast<int>(width) / 2;
			const int centerY = static_cast<int>(height) / 2;
			for (int distance = startDistance; distance < centerY; ++distance)
			{
				if (IsWhite(static_cast<UINT>(centerX + stepX * distance), static_cast<UINT>(centerY + stepY * distance)))
				{
					return distance;
				}
			}
			return -1;
		}
	};

	/**
	 * @brief 描画結果を読み戻し、白に近いピクセルを求める
	 * @param target 読み戻すテクスチャ
	 * @return 白に近いピクセルの位置
	 */
	WhiteMask ReadWhiteMask(ID3D11Texture2D* target)
	{
		D3D11_TEXTURE2D_DESC desc{};
		target->GetDesc(&desc);
		WhiteMask mask;
		mask.width = desc.Width;
		mask.height = desc.Height;
		mask.pixels.resize(static_cast<std::size_t>(desc.Width) * desc.Height);
		ForEachReadbackRow(target, [&](UINT y, const std::uint8_t* row)
		{
			for (UINT x = 0; x < desc.Width; ++x)
			{
				// 描画先の形式によらず比べられるよう、BGRAの3成分がどれも十分明るいピクセルを白とする。
				mask.pixels[static_cast<std::size_t>(y) * desc.Width + x] =
					row[x * 4] > 240 && row[x * 4 + 1] > 240 && row[x * 4 + 2] > 240 ? 1 : 0;
			}
		});
		return mask;
	}

	/**
	 * @brief 本番のパス順でドアとプロンプトを描き、残量に応じて輪が欠けることをピクセルで検証する
	 * @param scene テストシーン
	 * @param outputDir 確認用の画像の保存先
	 */
	void TestRendering(Scene* scene, const std::filesystem::path& outputDir)
	{
		constexpr UINT Width = 960;
		constexpr UINT Height = 540;
		HWND window = CreateWindowExW(0, L"STATIC", L"Door barricade test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		GameObject* root = PrefabUtility::InstantiatePrefab("HouseDoor_Barricaded");
		Require(root != nullptr, "Barricaded door prefab must load");
		DoorBarricade* barricade = root->GetComponent<DoorBarricade>();
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);

		// ドアの正面の目の高さから、板の付いた+Z側の面を見る。
		const Vector3 eye(10.2f, 20.0f, 30.0f);
		const Vector3 viewDirection = -Vector3::UnitZ;
		const PlayerFixture playerFixture = MakePlayer("RenderPlayer", eye);
		playerFixture.player->GetTransform()->SetLocalRotation(0.0f, 180.0f, 0.0f);
		playerFixture.detector->LoadComponent({ {"DetectRange", 60.0f} });
		scene->UpdateEditor(0.0f);
		playerFixture.player->StartRuntime();
		root->StartRuntime();
		GiveItem(scene, playerFixture, "crowbar");
		const PromptFixture promptFixture = MakePrompt(scene);

		GameObject* lightObject = GameObject::Instantiate("RenderLight");
		lightObject->GetTransform()->SetLocalPosition(10.2f, 25.0f, 18.0f);
		LightComponent* light = lightObject->AddComponent<LightComponent>();
		nlohmann::json lightSettings = light->SaveComponent();
		lightSettings["Range"] = 70.0f;
		lightSettings["Intensity"] = 2.0f;
		light->LoadComponent(lightSettings);
		scene->UpdateEditor(0.0f);

		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + viewDirection, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(60.0f), static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		/** @brief 本番のパス順で1フレーム描き、画像へ保存して白に近いピクセルを返す */
		const auto capture = [&](const wchar_t* fileName)
		{
			StepRuntime(playerFixture.detector, 0.0f);
			StepRuntime(barricade, 0.0f);
			StepRuntime(promptFixture.prompt, 0.0f);
			RenderScenePasses(renderer, scene, view, projection);
			renderer.ApplyPostProcess(false);
			renderer.BeginUIPass();
			scene->DrawUI(&renderer);
			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
				GUID_ContainerFormatPng, (outputDir / fileName).c_str())), "Save image");
			return ReadWhiteMask(target.Get());
		};

		// 輪の範囲を画面中央の左右に分けて数える。
		constexpr UINT RingHalfWidth = 120;
		const UINT centerX = Width / 2;

		const WhiteMask full = capture(L"barricade_full.png");
		Require(promptFixture.prompt->IsVisible(), "Prompt must be visible in the render fixture");
		const int fullLeft = full.Count(centerX - RingHalfWidth, centerX);
		const int fullRight = full.Count(centerX, centerX + RingHalfWidth);
		Require(fullLeft > 500 && fullRight > 500, "Full ring must cover both sides");

		// 真円なら上下左右どの方向でも、輪の内側までの距離が等しい。輪の内側にあるHOLDの文字は飛ばして測る。
		constexpr int TextClearance = 50;
		const int innerLeft = full.FindInnerRadius(TextClearance, -1, 0);
		const int innerRight = full.FindInnerRadius(TextClearance, 1, 0);
		const int innerUp = full.FindInnerRadius(TextClearance, 0, -1);
		const int innerDown = full.FindInnerRadius(TextClearance, 0, 1);
		std::cout << "Ring inner radius: left=" << innerLeft << " right=" << innerRight << " up=" << innerUp << " down=" << innerDown << "\n";
		Require(innerLeft > 0 && innerRight > 0 && innerUp > 0 && innerDown > 0, "Ring must surround the center");
		const auto [innerMin, innerMax] = std::minmax({ innerLeft, innerRight, innerUp, innerDown });
		Require(innerMax - innerMin <= 2, "Ring must be a perfect circle");

		// 残量37%は6時の位置から時計回りに10時付近までなので、左側だけに輪が残る。
		HoldOneFrame(barricade, playerFixture.player, 6.0f * 0.63f);
		const WhiteMask partial = capture(L"barricade_partial.png");
		const int partialLeft = partial.Count(centerX - RingHalfWidth, centerX);
		const int partialRight = partial.Count(centerX, centerX + RingHalfWidth);
		Require(partialRight < fullRight - 500, "Partial ring must lose its right side");
		Require(partialLeft > partialRight, "Partial ring must stay on the left side");

		// すべて外れるとプロンプトは描かれない。
		HoldOneFrame(barricade, playerFixture.player, 6.0f);
		const WhiteMask cleared = capture(L"barricade_cleared.png");
		Require(cleared.Count(centerX - RingHalfWidth, centerX + RingHalfWidth) < 50, "Cleared door must not show the prompt");

		root->Destroy();
		playerFixture.player->Destroy();
		promptFixture.root->Destroy();
		lightObject->Destroy();
		scene->UpdateEditor(0.0f);
		DestroyWindow(window);
	}
}

namespace
{
	/**
	 * @brief 実際のAlphaSceneで、玄関が封鎖され、本物のバールで解放できることを画面まで含めて検証する
	 * @param outputDir 確認用の画像の保存先
	 */
	void TestAlphaScene(const std::filesystem::path& outputDir)
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");

		// Editの最初の更新で板が作られ、次のフレームの開始時にシーンへ入る。
		scene->UpdateEditor(0.0f);
		scene->UpdateEditor(0.0f);

		// 封鎖するのは玄関の1枚だけ。玄関は普通のドアをまとめたDoorsグループの外に置いている。
		constexpr const char* EntranceDoorId = "dda8a1e4-5ec3ee84-accdcd27-48c3f655";
		int barricadeCount = 0;
		ItemComponent* crowbar = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			barricadeCount += object->GetComponent<DoorBarricade>() ? 1 : 0;
			ItemComponent* item = object->GetComponent<ItemComponent>();
			if (item && item->GetItemID() == "crowbar")
			{
				crowbar = item;
			}
		}
		Require(barricadeCount == 1, "Only one door must be barricaded");
		Require(crowbar != nullptr && crowbar->GetOwner()->IsActive(), "Scene must contain the crowbar");

		GameObject* doorObject = scene->FindGameObjectByUUID(EntranceDoorId);
		Require(doorObject != nullptr && doorObject->IsActive(), "Entrance door must be active in the scene");
		DoorBarricade* barricade = doorObject->GetComponent<DoorBarricade>();
		DoorBehaviour* door = doorObject->GetComponent<DoorBehaviour>();
		Require(barricade && door, "Entrance door must be barricaded");
		Require(barricade->GetPlanks().size() == 3, "Entrance door must have its planks");

		// 屋内はドアの+Z側なので、プレイヤーから見える面に板が付いている。
		const float doorZ = doorObject->GetTransform()->GetWorldPosition().z;
		for (const GameObjectReference& reference : barricade->GetPlanks())
		{
			Require(reference.Get() != nullptr, "Plank must resolve in the scene");
			Require(reference.Get()->GetTransform()->GetWorldPosition().z > doorZ, "Planks must face the inside of the house");
		}

		GameObject* promptObject = scene->FindGameObjectByUUID("hold-progress-prompt-0001");
		Require(promptObject != nullptr && promptObject->GetLayer() == Layer::UI, "Scene must contain the hold prompt UI");
		HoldProgressPrompt* prompt = promptObject->GetComponent<HoldProgressPrompt>();
		GameObject* ringObject = scene->FindGameObjectByUUID("hold-progress-prompt-ring-0001");
		Require(prompt && ringObject && ringObject->GetParent() == promptObject, "Hold prompt must keep its hierarchy");
		GameObject* keyIconObject = scene->FindGameObjectByUUID("hold-progress-prompt-key-0001");
		Require(keyIconObject && keyIconObject->GetParent() == promptObject && keyIconObject->GetComponent<Image>(),
			"Scene hold prompt must contain the key icon");
		Image* ring = ringObject->GetComponent<Image>();
		Require(ring != nullptr, "Hold prompt ring must be an Image");

		// プレイヤーの本物の設定のまま、廊下から玄関の正面へ立たせる。敵などを動かさないよう必要なコンポーネントだけ開始する。
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		Require(player != nullptr, "Scene must contain the player");
		PlayerDetector* detector = player->GetComponent<PlayerDetector>();
		PlayerInventory* inventory = player->GetComponent<PlayerInventory>();
		Require(detector && inventory, "Player must be able to interact");
		player->GetTransform()->SetLocalPosition(-16.6f, 1.7f, -14.0f);
		player->GetTransform()->SetLocalRotation(0.0f, 180.0f, 0.0f);
		detector->StartRuntime();
		inventory->StartRuntime();
		barricade->StartRuntime();
		prompt->StartRuntime();
		Transform* viewTransform = detector->GetViewTransform();
		Require(viewTransform != nullptr, "Player must have a view camera");
		viewTransform->SetLocalRotation(0.0f, 0.0f, 0.0f);

		// 取得プロンプトと起床演出の暗転はこの検証の対象外なので、画面に映らないようにする。
		if (GameObject* itemPromptObject = scene->FindGameObjectByUUID("item-pickup-prompt-0001"))
		{
			itemPromptObject->SetActive(false);
		}
		if (GameObject* blackout = scene->FindGameObject("WakeUpBlackout"))
		{
			blackout->SetActive(false);
		}

		InputAction::ChangeActionMap(ActionMap::Player);
		StepRuntime(detector, 0.0f);
		Require(detector->FindInteractableObject() == doorObject, "Aim ray must reach the entrance door through the real scene");
		StepRuntime(prompt, 0.0f);
		Require(!prompt->IsVisible(), "Prompt must stay hidden before the crowbar is picked up");
		Require(door->IsLocked(), "Entrance door must start locked");

		// 本物のバールを拾って手に持つと、プロンプトが出る。
		crowbar->OnInteracted(player);
		Require(crowbar->IsHeld(), "Crowbar must be in hand");
		StepRuntime(prompt, 0.0f);
		Require(prompt->IsVisible(), "Prompt must appear with the real crowbar");

		constexpr UINT Width = 1280;
		constexpr UINT Height = 720;
		HWND window = CreateWindowExW(0, L"STATIC", L"Alpha door test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		const Vector3 eye = viewTransform->GetWorldPosition();
		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + viewTransform->GetForward(), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(60.0f), static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		/** @brief 本番のパス順とポストプロセスで1フレーム描き、画像へ保存する */
		const auto capture = [&](const wchar_t* fileName)
		{
			StepRuntime(prompt, 0.0f);
			RenderScenePasses(renderer, scene, view, projection);
			renderer.ApplyPostProcess(true);
			renderer.BeginUIPass();
			scene->DrawUI(&renderer);
			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
				GUID_ContainerFormatPng, (outputDir / fileName).c_str())), "Save image");
		};

		capture(L"alpha_entrance_full.png");
		HoldOneFrame(barricade, player, 2.2f);
		Require(barricade->GetRemovedPlankCount() == 1, "First plank must come off in the real scene");
		capture(L"alpha_entrance_one_removed.png");
		HoldOneFrame(barricade, player, 2.0f);
		Require(std::fabs(ring->GetRadialFill() - (1.0f - 2.2f / 6.0f)) < Epsilon, "Ring must have followed the first hold");
		capture(L"alpha_entrance_partial.png");

		// 玄関は回転なしで置かれているので、解放後に掴んでも向きが飛ばず、動かすと開く。
		HoldOneFrame(barricade, player, 2.0f);
		Require(barricade->IsCleared() && !door->IsLocked(), "Entrance door must unlock at the duration");
		StepRuntime(prompt, 0.0f);
		Require(!prompt->IsVisible(), "Prompt must hide when the door is free");
		const Quaternion closedRotation = doorObject->GetTransform()->GetWorldRotation();
		door->OnInteractStart(player);
		door->OnInteracting(player);
		Require(std::fabs(doorObject->GetTransform()->GetWorldRotation().Dot(closedRotation)) > 0.9999f, "Grabbing must not make the door jump");
		const Vector3 grabPosition = player->GetTransform()->GetLocalPosition();
		// 開き角度は蝶番から見たプレイヤーの回転に従う。玄関は屋内から蝶番と反対側へ動くと屋外へ開く。
		player->GetTransform()->SetLocalPosition(grabPosition + Vector3(10.0f, 0.0f, 0.0f));
		door->OnInteracting(player);
		door->OnInteractEnd(player);
		Require(std::fabs(doorObject->GetTransform()->GetWorldRotation().Dot(closedRotation)) < 0.9999f, "Freed entrance door must move");
		player->GetTransform()->SetLocalPosition(grabPosition);
		capture(L"alpha_entrance_open.png");

		DestroyWindow(window);
	}
}

/** @brief 板付きドアの工具判定・進行・解放・保存・プレハブ・描画と、実際のシーンへの配置を検証する */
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
		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/DoorBarricadeTests";
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);

		TestPlankSync(scene);
		TestSerialization(scene);
		TestPrying(scene);
		TestPrefab(scene);
		TestRendering(scene, outputDir);
		TestAlphaScene(outputDir);

		manager.Uninit();
		std::cout << "PASS: plank sync, serialization, tool requirement, plank removal, release behaviour, door unlock, prefab, ring rendering, AlphaScene placement\n";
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
