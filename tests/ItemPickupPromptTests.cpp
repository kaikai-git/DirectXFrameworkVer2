#include "Component/UI/ItemPickupPrompt.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerDetector.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Gimmick/Television.h"
#include "Component/Gimmick/LightSwitch.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include "UI/RectTransform.h"
#include "UIText.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

/**
 * @brief 実際の調査レイとシーン設定を使い、UIの親子構成、取得距離、遮蔽と取得案内の表示条件を検証する
 * @return すべて成功した場合は0、検証に失敗した場合は1
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 本番シーンの敵や演出を起動せず、UIだけを同じJSONから読み込む。
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/ItemPickupPromptTests/fixture", SceneName::Title);
		GameObject* player = GameObject::Instantiate("Player");
		player->LoadGameObject({{"Name", "Player"}, {"Tag", 1}, {"Uuid", "c616a1c5-ef96c094-79026e06-6422b563"}});
		auto* detector = player->AddComponent<PlayerDetector>();
		auto* inventory = player->AddComponent<PlayerInventory>();
		GameObject* camera = GameObject::Instantiate("PlayerCamera");
		camera->AddComponent<CameraComponent>();
		camera->GetTransform()->SetParent(player->GetTransform(), false);
		GameObject* bottle = GameObject::Instantiate("Bottle");
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		bottle->SetLayer(Layer::Interactable);
		bottle->AddComponent<BoxCollider>();
		auto* item = bottle->AddComponent<ItemComponent>();
		item->LoadComponent({{"DisplayName", "空き瓶"}});
		std::ifstream file(projectDir / "Json/AlphaScene.json");
		nlohmann::json data;
		file >> data;
		float sceneDetectRange = 0.0f;
		for (const auto& object : data.at("Objects"))
		{
			// 実際に保存されたプレイヤーの設定を使い、初期値だけの検証でシーン側の反映漏れを見逃さない。
			if (object.value("Uuid", "") == player->GetUUID())
			{
				for (const auto& component : object.at("Components"))
				{
					if (component.value("Type", "") == "PlayerDetector")
					{
						sceneDetectRange = component.at("DetectRange").get<float>();
						detector->LoadComponent(component);
					}
				}
			}
			if (object.value("Name", "").starts_with("ItemPickupPrompt"))
			{
				scene->LoadGameObjectFromJson(object);
			}
		}
		Require(sceneDetectRange > 0.0f, "Scene player detect range is missing or invalid");
		// 拡張前の半分のリーチでは届かず、拡張後は届く位置を現在のシーン設定から決める。
		const float reachableDistance = sceneDetectRange * 0.75f;
		// 一辺1のColliderの手前の面も範囲外になるよう、中心をリーチより1だけ遠くに置く。
		const float unreachableDistance = sceneDetectRange + 1.0f;
		scene->StartEditor();
		auto* controller = scene->FindGameObjectByUUID("item-pickup-prompt-0001")->GetComponent<ItemPickupPrompt>();
		auto* key = scene->FindGameObjectByUUID("item-pickup-prompt-key-0001")->GetComponent<Image>();
		auto* name = scene->FindGameObjectByUUID("item-pickup-prompt-name-0001")->GetComponent<UIText>();
		auto* background = scene->FindGameObjectByUUID("item-pickup-prompt-background-0001")->GetComponent<Image>();
		auto* marker = scene->FindGameObjectByUUID("item-pickup-prompt-marker-0001")->GetComponent<Image>();
		GameObject* promptObject = controller->GetOwner();
		const std::vector<GameObject*> parts = {
			background->GetOwner(), marker->GetOwner(), key->GetOwner(), name->GetOwner()
		};
		Require(promptObject->GetChildren() == parts, "Pickup UI parts must follow the root in drawing order");
		for (GameObject* part : parts)
		{
			Require(part->GetParent() == promptObject, "Pickup UI part must belong to the prompt root");
		}
		auto* promptRect = promptObject->GetRectTransform();
		const auto originalPosition = promptRect->GetAnchoredPosition();
		std::vector<UIRect> originalRects;
		for (GameObject* part : parts)
		{
			originalRects.push_back(part->GetRectTransform()->ResolveRect(1280.0f, 720.0f));
		}
		// 親子化前の配置座標を基準に、画面上の重なりが変わっていないことを確認する。
		Require(originalRects[0].left == 670.0f && originalRects[0].top == 276.0f &&
			originalRects[1].left == 630.0f && originalRects[1].top == 330.0f &&
			originalRects[2].left == 616.0f && originalRects[2].top == 276.0f &&
			originalRects[3].left == 684.0f && originalRects[3].top == 284.0f,
			"Pickup UI layout changed after parenting");
		// 親の移動量だけ各部品が追従することを確認し、矩形計算の浮動小数点誤差だけ許容する。
		promptRect->SetAnchoredPosition({ 25.0f, -12.0f });
		for (size_t index = 0; index < parts.size(); ++index)
		{
			const UIRect moved = parts[index]->GetRectTransform()->ResolveRect(1280.0f, 720.0f);
			Require(std::fabs(moved.left - originalRects[index].left - 25.0f) < 0.001f &&
				std::fabs(moved.top - originalRects[index].top + 12.0f) < 0.001f,
				"Pickup UI part must follow root movement");
		}
		promptRect->SetAnchoredPosition(originalPosition);
		promptObject->SetActive(false);
		for (GameObject* part : parts)
		{
			Require(!part->IsActive(), "Inactive prompt root must hide its UI parts");
		}
		promptObject->SetActive(true);
		Require(key->IsEnabled() && name->IsEnabled() && background->IsEnabled() && marker->IsEnabled(), "Edit preview hidden");
		player->StartRuntime();
		bottle->StartRuntime();
		controller->StartRuntime();
		Require(!key->IsEnabled() && !name->IsEnabled() && !background->IsEnabled() && !marker->IsEnabled(), "Play start must hide all parts");
		InputAction::ChangeActionMap(ActionMap::Player);
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Fixture ray must hit item");
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled() && name->GetText() == "空き瓶" && background->IsEnabled() && marker->IsEnabled(), "Item prompt missing");
		Require(key->SaveComponent().at("ImagePass") == "prompt_pad_a", "Initial pad icon mismatch");
		// シーンに保存された拡張後の距離で、検出結果と取得案内の表示が一致することを確かめる。
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, reachableDistance);
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(detector->FindInteractableObject() == bottle && key->IsEnabled() && name->IsEnabled(),
			"Extended scene reach must detect the item and show the pickup prompt");
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, unreachableDistance);
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(!detector->CanInteract() && !key->IsEnabled() && !name->IsEnabled(),
			"Item beyond the extended reach must hide the pickup prompt");
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, reachableDistance);
		GameObject* wall = GameObject::Instantiate("Wall");
		// カメラと対象の中間に置き、対象自身の面との接触誤差ではなく途中の遮蔽を検証する。
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, reachableDistance * 0.5f);
		wall->AddComponent<BoxCollider>();
		scene->StartEditor();
		wall->StartRuntime();
		// リーチを伸ばしても、途中の壁を越えて取得できる案内を出してはならない。
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(!detector->CanInteract() && !key->IsEnabled() && !name->IsEnabled(),
			"Wall must block the pickup prompt within the extended reach");
		wall->SetActive(false);
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		detector->UpdateRuntime(0.0f);
		item->SetEnabled(false);
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled(), "Item Enable must not differ from pickup rules");
		InputAction::ChangeActionMap(ActionMap::UI);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled() && !name->IsEnabled(), "UI action map must hide prompt");
		detector->UpdateRuntime(0.0f);
		InputAction::ChangeActionMap(ActionMap::Player);
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled() && name->IsEnabled(), "Returning to the player map must restore the pickup prompt");
		detector->SetEnabled(false);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Disabled detector must hide prompt");
		detector->SetEnabled(true);
		player->SetActive(false);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Inactive detector owner must hide prompt");
		player->SetActive(true);
		controller->LoadComponent({{"DetectorObject", ""}, {"GamepadIconKey", "prompt_key_f"}});
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled() && key->SaveComponent().at("ImagePass") == "prompt_key_f", "Tag fallback or changed icon key failed");
		controller->LoadComponent({{"DetectorObject", "missing-object"}});
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Missing explicit detector must not fall back");
		controller->LoadComponent({{"DetectorObject", player->GetUUID()}});
		bottle->GetTransform()->SetLocalPosition(10.0f, 0.0f, 2.0f);
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Looking away must hide prompt");
		GameObject* television = GameObject::Instantiate("Television");
		television->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		television->SetLayer(Layer::Interactable);
		television->AddComponent<BoxCollider>();
		television->AddComponent<Television>();
		scene->StartEditor();
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "TV must remain interactable");
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Non-item interactable must not show pickup prompt");
		television->SetActive(false);

		// 電気のスイッチにも案内を出すが、名前を持たないためキーと矢印だけにし、空の帯は出さない。
		GameObject* lightSwitchObject = GameObject::Instantiate("LightSwitch");
		lightSwitchObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		lightSwitchObject->SetLayer(Layer::Interactable);
		lightSwitchObject->AddComponent<BoxCollider>();
		auto* lightSwitch = lightSwitchObject->AddComponent<LightSwitch>();
		scene->StartEditor();
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled() && marker->IsEnabled() && !name->IsEnabled() && !background->IsEnabled(),
			"Light switch must show only the key and chevron");
		// 押しても反応しない無効なスイッチには、押せるように見える案内を出さない。
		lightSwitch->SetEnabled(false);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled() && !marker->IsEnabled(), "Disabled light switch must not show the prompt");
		lightSwitchObject->SetActive(false);
		// 案内表示だけでなく、拡張したリーチの先でも検出対象を実際に取得できることを確かめる。
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, reachableDistance);
		detector->UpdateRuntime(0.0f);
		GameObject* pickupTarget = detector->FindInteractableObject();
		Require(pickupTarget == bottle, "Extended reach must select the item for pickup");
		pickupTarget->GetComponent<ItemComponent>()->OnInteracted(player);
		Require(item->IsInInventory(), "Pickup must still work for disabled ItemComponent");
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Pickup must immediately hide prompt");
		detector->UpdateRuntime(0.0f);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled() && !name->IsEnabled(), "Picked-up item must keep the pickup prompt hidden");
		name->GetOwner()->Destroy();
		key->GetOwner()->Destroy();
		controller->UpdateRuntime(0.0f);
		Require(!background->IsEnabled() && !marker->IsEnabled(), "Destroyed optional parts must be safe");

		// 案内はアイテムの位置へ追従させるため、ワールド座標を親の中心基準のUI座標へ正しく変換できることを確かめる。
		// エンジンのカメラと同じ左手系の行列で、原点から+Zを向くカメラを作る。
		{
			using DirectX::SimpleMath::Matrix;
			using DirectX::SimpleMath::Vector2;
			using DirectX::SimpleMath::Vector3;
			const Matrix view = DirectX::XMMatrixLookAtLH(
				DirectX::XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f),
				DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 1.0f),
				DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			const Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV4, 1280.0f / 720.0f, 1.0f, 1000.0f);
			const Vector2 screenCenter(640.0f, 360.0f);
			Vector2 projected;
			// カメラの真正面の点は、親の中心と同じ位置になる。
			Require(ItemPickupPrompt::TryProjectToAnchoredPosition(Vector3(0.0f, 0.0f, 10.0f), view, projection,
				1280.0f, 720.0f, screenCenter, projected) &&
				std::fabs(projected.x) < 0.01f && std::fabs(projected.y) < 0.01f,
				"Point straight ahead must project to the parent center");
			// UIは下向きが正のため、右上にある点は右（正）と上（負）の位置になる。
			Require(ItemPickupPrompt::TryProjectToAnchoredPosition(Vector3(2.0f, 1.0f, 10.0f), view, projection,
				1280.0f, 720.0f, screenCenter, projected) && projected.x > 0.0f && projected.y < 0.0f,
				"Up-right point must move the prompt right and up");
			// 親の中心が画面中心からずれている場合は、そのずれを差し引いた相対位置になる。
			Require(ItemPickupPrompt::TryProjectToAnchoredPosition(Vector3(0.0f, 0.0f, 10.0f), view, projection,
				1280.0f, 720.0f, Vector2(600.0f, 300.0f), projected) &&
				std::fabs(projected.x - 40.0f) < 0.01f && std::fabs(projected.y - 60.0f) < 0.01f,
				"Projection must be relative to the parent center");
			// カメラの背後の点は、透視除算で反対側へ映り込まないよう変換しない。
			Require(!ItemPickupPrompt::TryProjectToAnchoredPosition(Vector3(0.0f, 0.0f, -10.0f), view, projection,
				1280.0f, 720.0f, screenCenter, projected),
				"Point behind the camera must not be projected");
		}

		manager.Uninit();
		std::cout << "PASS: Edit/Play visibility, scene reach, out-of-range item, wall occlusion, ray target, name/icon, UI map, disabled/inactive detector, tag fallback, non-item, light switch, pickup, destroyed references and world anchoring\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
