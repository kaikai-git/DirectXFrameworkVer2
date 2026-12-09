#include "Component/Item/ItemComponent.h"
#include "Component/Gimmick/LightSwitch.h"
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
#include "EngineTestSupport.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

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
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/ItemPickupMarkerTests/fixture", SceneName::Title);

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
			StepRuntime(marker, 0.0f);
			return marker->GetVisibleMarkers().size();
		};
		// 直前の判定で、取得プロンプトへ表示を引き継いだ（今すぐ拾える）マーカーの数を返す。
		auto countPickupMarkers = [marker]
		{
			size_t count = 0;
			for (const ItemPickupMarker::Marker& visible : marker->GetVisibleMarkers())
			{
				count += visible.isPickupTarget ? 1 : 0;
			}
			return count;
		};

		InputAction::ChangeActionMap(ActionMap::Player);
		Require(countMarkers() == 1, "Unblocked nearby item must show marker");
		// 照準を合わせていて今すぐ拾えるアイテムは、白い円を描かず取得プロンプトへ表示を引き継ぐ。
		Require(countPickupMarkers() == 1, "Aimed item within reach must hand over to the pickup prompt");
		StepRuntime(detector, 0.0f);
		Require(detector->CanInteract(), "Unblocked item must be interactable");

		// マーカーは照準を合わせていなくても、表示角度（既定30度）内のアイテムには出す。
		// 正面から約22.6度の位置で、照準の補正範囲（既定1.5）にも入らないようColliderの端をレイから2.0離す。
		itemObject->GetTransform()->SetLocalPosition(2.5f, 0.0f, 6.0f);
		Require(countMarkers() == 1, "Marker must not require aiming at the item");
		Require(countPickupMarkers() == 0, "Item that cannot be picked up yet must show the ring");
		StepRuntime(detector, 0.0f);
		Require(!detector->CanInteract(), "Fixture must place the item outside the aim ray");

		// 距離内で遮るものが無くても、正面から45度離れていてプレイヤーが向いていないアイテムには出さない。
		itemObject->GetTransform()->SetLocalPosition(3.0f, 0.0f, 3.0f);
		Require(countMarkers() == 0, "Item outside the view angle must hide marker");
		// 表示角度を広げれば、同じ位置でも表示される。
		marker->LoadComponent({{"ShowAngle", 50.0f}});
		Require(countMarkers() == 1, "Wider view angle must show the marker");
		marker->LoadComponent({{"ShowAngle", 30.0f}});
		// カメラの真後ろにあるアイテムには出さない。
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, -2.0f);
		Require(countMarkers() == 0, "Item behind the camera must hide marker");

		// 照準が少し外れていても、補正範囲内のアイテムは調査対象に選ぶ。Colliderの端はレイから0.7離れている。
		itemObject->GetTransform()->SetLocalPosition(1.2f, 0.0f, 2.0f);
		StepRuntime(detector, 0.0f);
		Require(detector->FindInteractableObject() == itemObject, "Aim assist must pick an item slightly off the aim ray");
		Require(countMarkers() == 1 && countPickupMarkers() == 1, "Item picked by aim assist must hand over to the pickup prompt");

		// 表示距離はプレイヤー側で一括して決め、その外では照準を合わせていないアイテムに白い円を出さない。
		marker->LoadComponent({{"ShowDistance", 3.0f}});
		itemObject->GetTransform()->SetLocalPosition(2.5f, 0.0f, 6.0f);
		Require(countMarkers() == 0, "Off-aim item beyond marker distance must hide marker");
		// 表示距離の外でも、今すぐ拾える対象は取得プロンプトへ引き継ぎ、拾えるのに何も表示されない状態にしない。
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 3.5f);
		Require(countMarkers() == 1 && countPickupMarkers() == 1, "Pickable item beyond marker distance must hand over to the pickup prompt");
		StepRuntime(detector, 0.0f);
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
		StepRuntime(detector, 0.0f);
		Require(!detector->CanInteract() && !detector->FindInteractableObject(), "Wall must block interaction through it");

		// 対象の面より0.03m手前にある壁の面は、埋め込まれたスイッチなどを想定して遮蔽物にしない。
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, 1.49f);
		wallCollider->SetSize(4.0f, 4.0f, 0.04f);
		StepRuntime(detector, 0.0f);
		Require(detector->CanInteract(), "Surface within tolerance must not block interaction");
		// 許容距離0.05mより手前の壁は遮蔽物として扱う。
		wall->GetTransform()->SetLocalPosition(0.0f, 0.0f, 1.42f);
		StepRuntime(detector, 0.0f);
		Require(!detector->CanInteract(), "Surface beyond tolerance must block interaction");
		wall->SetActive(false);
		StepRuntime(detector, 0.0f);
		Require(detector->CanInteract(), "Removing the wall must restore interaction");

		// 手前にある子のColliderは、アイテム自身の一部として遮蔽物にしない。
		GameObject* cap = GameObject::Instantiate("Cap");
		cap->GetTransform()->SetParent(itemObject->GetTransform(), false);
		cap->GetTransform()->SetLocalPosition(0.0f, 0.0f, -0.8f);
		cap->AddComponent<BoxCollider>()->SetSize(0.2f, 0.2f, 0.2f);
		scene->StartEditor();
		Require(countMarkers() == 1, "Child collider of the item must not occlude it");
		StepRuntime(detector, 0.0f);
		Require(detector->CanInteract(), "Child collider of the item must not block interaction");
		cap->SetActive(false);

		// 見えている取得可能なアイテムには、それぞれマーカーを出す。
		GameObject* secondObject = GameObject::Instantiate("SecondItem");
		// 表示角度（既定30度）に入るよう、正面から約20.6度の位置に置く。
		secondObject->GetTransform()->SetLocalPosition(-1.5f, 0.0f, 4.0f);
		secondObject->AddComponent<BoxCollider>();
		secondObject->AddComponent<ItemComponent>();
		scene->StartEditor();
		secondObject->StartRuntime();
		Require(countMarkers() == 2, "Each visible item must show its own marker");
		// 取得プロンプトへ引き継ぐのは、調べる操作で実際に拾われる1つだけにする。
		Require(countPickupMarkers() == 1, "Only the item that would be picked up must hand over to the pickup prompt");

		// 2つ目のアイテムはColliderの端がレイから1.0で補正範囲に入るが、照準の中心で当たっている対象を優先する。
		Require(detector->FindInteractableObject() == itemObject, "Exact aim must win over an item inside the assist range");
		// どちらも照準から外れている場合は、Boxの中心が照準の中心に近い方（1.2 < 1.5）を選ぶ。
		itemObject->GetTransform()->SetLocalPosition(1.2f, 0.0f, 2.0f);
		Require(detector->FindInteractableObject() == itemObject, "Aim assist must prefer the item closest to the aim center");
		itemObject->GetTransform()->SetLocalPosition(0.0f, 0.0f, 2.0f);
		secondObject->SetActive(false);
		Require(countMarkers() == 1, "Inactive item must not show marker");

		// 電気のスイッチにも、アイテムと同じ条件で白い円を出す。照準から外れた正面約22.6度の位置に置く。
		GameObject* switchObject = GameObject::Instantiate("LightSwitch");
		switchObject->GetTransform()->SetLocalPosition(-2.5f, 0.0f, 6.0f);
		switchObject->SetLayer(Layer::Interactable);
		switchObject->AddComponent<BoxCollider>();
		auto* lightSwitch = switchObject->AddComponent<LightSwitch>();
		scene->StartEditor();
		Require(countMarkers() == 2 && countPickupMarkers() == 1, "Light switch must show the ring like items");
		// 押しても反応しない無効なスイッチには、押せるように見える白い円を出さない。
		lightSwitch->SetEnabled(false);
		Require(countMarkers() == 1, "Disabled light switch must hide marker");
		switchObject->SetActive(false);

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
		std::cout << "PASS: marker distance, view angle, pickup prompt handover, collider-top anchor, item size, off-aim display, wall occlusion, tolerance, "
			"child collider, multiple items, light switch, action map, detector state, ShowMarker, disabled item, pickup\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
