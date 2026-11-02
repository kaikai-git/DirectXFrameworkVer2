#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerDetector.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/UI/ItemPickupMarker.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "InputAction.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

/** @brief 条件不成立時にテストを中断し、失敗した操作を報告する */
static void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/** @brief 実際のRaycastを使い、取得マーカーの表示条件と壁越しの調査防止を検証する */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 本番シーンの敵や演出を起動しないよう、シーンJSONの無い場所で空のシーンを開く。
		const auto fixture = projectDir.parent_path() / "x64/ItemPickupMarkerTests/fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Fixture scene missing");

		// 原点のカメラが+Z方向を向くプレイヤーを用意する。
		GameObject* player = GameObject::Instantiate("Player");
		player->LoadGameObject({{"Name", "Player"}, {"Tag", 1}});
		auto* detector = player->AddComponent<PlayerDetector>();
		player->AddComponent<PlayerInventory>();
		auto* marker = player->AddComponent<ItemPickupMarker>();
		GameObject* camera = GameObject::Instantiate("PlayerCamera");
		camera->AddComponent<CameraComponent>();
		camera->GetTransform()->SetParent(player->GetTransform(), false);

		// カメラ正面2mに、ルートへ一辺1mのColliderを持つアイテムを置く。手前の面はz=1.5になる。
		GameObject* itemObject = GameObject::Instantiate("Item");
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		auto* itemCollider = itemObject->AddComponent<BoxCollider>();
		auto* item = itemObject->AddComponent<ItemComponent>();
		scene->StartEditor();
		player->StartRuntime();
		itemObject->StartRuntime();
		Require(itemObject->GetLayer() == Layer::Interactable, "Item must join the interactable layer");
		Require(marker->GetVisibleMarkers().empty(), "Marker must stay hidden before the first update");

		// 判定を1回行い、表示されたマーカーの数を返す。
		auto countMarkers = [marker]
		{
			marker->UpdateRuntime(0.0f);
			return marker->GetVisibleMarkers().size();
		};

		InputAction::ChangeActionMap(ActionMap::Player);
		Require(countMarkers() == 1, "Unblocked nearby item must show marker");
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Unblocked item must be interactable");

		// マーカーは照準を合わせていない近くのアイテムにも出す。
		itemObject->GetTransform()->SetLocalPosition(1.5f, 0.0f, 1.5f);
		Require(countMarkers() == 1, "Marker must not require aiming at the item");
		detector->UpdateRuntime(0.0f);
		Require(!detector->CanInteract(), "Fixture must place the item outside the aim ray");

		// 表示距離はプレイヤー側で一括して決め、その外では調査距離の内側でもマーカーを出さない。
		marker->LoadComponent({{"ShowDistance", 3.0f}});
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 3.5f);
		Require(countMarkers() == 0, "Item beyond marker distance must hide marker");
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Marker distance must not shorten the detect range");
		marker->LoadComponent({{"ShowDistance", 15.0f}});
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);

		// 基点が底面にあるアイテムでも、Colliderの上端の上へ、アイテムごとの大きさでマーカーを置く。
		itemCollider->SetSize(1.0f, 2.0f, 1.0f);
		itemCollider->SetCenter(0.0f, 1.0f, 0.0f);
		item->LoadComponent({{"MarkerSize", 2.0f}});
		Require(countMarkers() == 1, "Tall item must show marker");
		const ItemPickupMarker::Marker& placed = marker->GetVisibleMarkers().front();
		Require(std::fabs(placed.position.x) < 0.001f && std::fabs(placed.position.y - 3.2f) < 0.001f &&
			std::fabs(placed.position.z - 2.0f) < 0.001f, "Marker must sit above the collider top");
		Require(std::fabs(placed.size - 2.0f) < 0.001f, "Marker must use the item's size");
		itemCollider->SetSize(1.0f, 1.0f, 1.0f);
		itemCollider->SetCenter(0.0f, 0.0f, 0.0f);

		// カメラとアイテムの間の壁は、マーカーと調査の両方を遮る。
		GameObject* wall = GameObject::Instantiate("Wall");
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, 1.0f);
		auto* wallCollider = wall->AddComponent<BoxCollider>();
		wallCollider->SetSize(4.0f, 4.0f, 0.1f);
		scene->StartEditor();
		wall->StartRuntime();
		Require(countMarkers() == 0, "Wall between camera and item must hide marker");
		detector->UpdateRuntime(0.0f);
		Require(!detector->CanInteract() && !detector->FindInteractableObject(), "Wall must block interaction through it");

		// 対象の面より0.03m手前にある壁の面は、埋め込まれたスイッチなどを想定して遮蔽物にしない。
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, 1.49f);
		wallCollider->SetSize(4.0f, 4.0f, 0.04f);
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Surface within tolerance must not block interaction");
		// 許容距離0.05mより手前の壁は遮蔽物として扱う。
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, 1.42f);
		detector->UpdateRuntime(0.0f);
		Require(!detector->CanInteract(), "Surface beyond tolerance must block interaction");
		wall->SetActive(false);
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Removing the wall must restore interaction");

		// 手前にある子のColliderは、アイテム自身の一部として遮蔽物にしない。
		GameObject* cap = GameObject::Instantiate("Cap");
		cap->GetTransform()->SetParent(itemObject->GetTransform(), false);
		cap->GetTransform()->SetLocalPosition(0.0f, 0.0f, -0.8f);
		cap->AddComponent<BoxCollider>()->SetSize(0.2f, 0.2f, 0.2f);
		scene->StartEditor();
		Require(countMarkers() == 1, "Child collider of the item must not occlude it");
		detector->UpdateRuntime(0.0f);
		Require(detector->CanInteract(), "Child collider of the item must not block interaction");
		cap->SetActive(false);

		// 見えている取得可能なアイテムには、それぞれマーカーを出す。
		GameObject* secondObject = GameObject::Instantiate("SecondItem");
		secondObject->GetTransform()->SetLocalPosition(-1.5f, 0.0f, 2.0f);
		secondObject->AddComponent<BoxCollider>();
		secondObject->AddComponent<ItemComponent>();
		scene->StartEditor();
		secondObject->StartRuntime();
		Require(countMarkers() == 2, "Each visible item must show its own marker");
		secondObject->SetActive(false);
		Require(countMarkers() == 1, "Inactive item must not show marker");

		// 取得キーが効かない状態では、拾えるように見せない。
		InputAction::ChangeActionMap(ActionMap::UI);
		Require(countMarkers() == 0, "UI action map must hide marker");
		InputAction::ChangeActionMap(ActionMap::Player);
		detector->SetEnabled(false);
		Require(countMarkers() == 0, "Disabled detector must hide marker");
		detector->SetEnabled(true);
		player->SetActive(false);
		Require(countMarkers() == 0, "Inactive player must hide marker");
		player->SetActive(true);

		// アイテムごとにマーカーを止められる。
		item->LoadComponent({{"ShowMarker", false}});
		Require(countMarkers() == 0, "ShowMarker false must hide marker");
		item->LoadComponent({{"ShowMarker", true}});
		// 取得処理はEnableを条件にしないため、取得プロンプトと同じく無効なItemComponentにもマーカーを出す。
		item->SetEnabled(false);
		Require(countMarkers() == 1, "Disabled ItemComponent must follow pickup rules");
		item->SetEnabled(true);

		// 取得後は、手元に持っていてもマーカーを出さない。
		item->OnInteracted(player);
		Require(item->IsInInventory(), "Pickup must succeed");
		Require(countMarkers() == 0, "Picked-up item must hide marker");

		manager.Uninit();
		std::cout << "PASS: marker distance, collider-top anchor, item size, off-aim display, wall occlusion, tolerance, "
			"child collider, multiple items, action map, detector state, ShowMarker, disabled item, pickup\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
