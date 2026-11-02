#include "Component/UI/ItemPickupPrompt.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerDetector.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Gimmick/Television.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "MeshRenderer.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include "UI/RectTransform.h"
#include "UIText.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

/** @brief 条件不成立時にテストを中断し、失敗した操作を報告する */
static void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/** @brief 実際の調査レイとシーン用UIを使い、親子構成と取得案内の表示条件を検証する */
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
		const auto fixture = projectDir.parent_path() / "x64/ItemPickupPromptTests/fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Fixture scene missing");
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
		// 見た目を子に分けたアイテムでも全体が縁取られることを確かめるため、子にも描画部品を置く。
		auto* bottleRenderer = bottle->AddComponent<MeshRenderer>();
		GameObject* bottleCap = GameObject::Instantiate("BottleCap");
		bottleCap->GetTransform()->SetParent(bottle->GetTransform(), false);
		auto* capRenderer = bottleCap->AddComponent<MeshRenderer>();
		auto isBottleOutlined = [bottleRenderer, capRenderer]
		{
			return bottleRenderer->GetOutlineHighlighted() && capRenderer->GetOutlineHighlighted();
		};
		auto isBottleOutlineCleared = [bottleRenderer, capRenderer]
		{
			return !bottleRenderer->GetOutlineHighlighted() && !capRenderer->GetOutlineHighlighted();
		};
		std::ifstream file(projectDir / "Json/AlphaScene.json");
		nlohmann::json data;
		file >> data;
		for (const auto& object : data.at("Objects"))
		{
			if (object.value("Name", "").starts_with("ItemPickupPrompt"))
			{
				scene->LoadGameObjectFromJson(object);
			}
		}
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
		Require(isBottleOutlined() && !bottleRenderer->IsOutlineEnabled(),
			"Focused item must be outlined without changing the saved outline setting");
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled() && name->GetText() == "空き瓶" && background->IsEnabled() && marker->IsEnabled(), "Item prompt missing");
		Require(key->SaveComponent().at("ImagePass") == "prompt_pad_a", "Initial pad icon mismatch");
		item->SetEnabled(false);
		controller->UpdateRuntime(0.0f);
		Require(key->IsEnabled(), "Item Enable must not differ from pickup rules");
		InputAction::ChangeActionMap(ActionMap::UI);
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled() && !name->IsEnabled(), "UI action map must hide prompt");
		// 取得キーが効かない間は、プロンプトと同じく縁取りも消える。
		detector->UpdateRuntime(0.0f);
		Require(isBottleOutlineCleared(), "UI action map must remove item outline");
		InputAction::ChangeActionMap(ActionMap::Player);
		detector->UpdateRuntime(0.0f);
		Require(isBottleOutlined(), "Returning to the player map must restore item outline");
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
		Require(isBottleOutlineCleared(), "Looking away must remove item outline");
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
		bottle->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		detector->UpdateRuntime(0.0f);
		Require(isBottleOutlined(), "Looking back at the item must outline it again");
		item->OnInteracted(player);
		Require(item->IsInInventory(), "Pickup must still work for disabled ItemComponent");
		controller->UpdateRuntime(0.0f);
		Require(!key->IsEnabled(), "Pickup must immediately hide prompt");
		// 手元に移ったアイテムを縁取ったまま表示しない。
		detector->UpdateRuntime(0.0f);
		Require(isBottleOutlineCleared(), "Picked-up item must lose its outline");
		name->GetOwner()->Destroy();
		key->GetOwner()->Destroy();
		controller->UpdateRuntime(0.0f);
		Require(!background->IsEnabled() && !marker->IsEnabled(), "Destroyed optional parts must be safe");
		manager.Uninit();
		std::cout << "PASS: Edit/Play visibility, ray target, name/icon, UI map, disabled/inactive detector, tag fallback, non-item, pickup, item outline and destroyed references\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
