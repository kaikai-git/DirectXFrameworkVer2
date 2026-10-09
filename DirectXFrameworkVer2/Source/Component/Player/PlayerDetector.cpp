#include "PlayerDetector.h"
#include "Physics/Physics.h"
#include "GameObject.h"
#include "CameraComponent.h"
#include "Transform.h"
#include "InputAction.h"
#include "Interact/IInteracted.h"
#include "IHoldInteracted.h"
#include "Component/Item/IItemUseTarget.h"
#include <iostream>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerDetector::PlayerDetector(GameObject* owner, const int& updateOrder)
	:Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("DetectRange", "DetectRange", mDetectRange, 0.1f, 0.1f, 100.0f);

}

/**
 * @brief 調査レイに使うカメラを所有プレイヤーの子から取得する
 * カメラ名が変わっても別のプレイヤーのカメラを拾わないよう、所有者の階層に限定する。
 */
void PlayerDetector::StartRuntime()
{
	playerCam = nullptr;
	if (mOwner)
	{
		for (GameObject* child : mOwner->GetChildren())
		{
			if (child && child->GetComponent<CameraComponent>())
			{
				playerCam = child;
				break;
			}
		}
	}
	if (!playerCam)
	{
		std::cerr << "PlayerDetector: CameraComponent was not found among Player children." << std::endl;
	}
}

void PlayerDetector::UpdateRuntime(float deltaTime)
{
	if (!isEnabled)
	{
		mCanInteract = false;
		return;
	}

	OnInteract();
}


//カメラの前方にレイを飛ばして、プレイヤーが調査できる範囲にいるか判定する
void PlayerDetector::OnInteract()
{
	GameObject* detectedObject = FindInteractableObject();
	mCanInteract = detectedObject != nullptr;


	if (!detectedObject)
	{
		return;
	}

	for (const auto& component : detectedObject->components)
	{
		// 単発操作
		if (InputAction::Triggered(INTERACT))
		{
			if (auto* interactable = dynamic_cast<IInteracted*>(component.get()))
			{
				interactable->OnInteracted(mOwner);
			}
		}

		// 長押し開始
		if (InputAction::Triggered(INTERACT))
		{
			if (auto* holdInteractable = dynamic_cast<IHoldInteracted*>(component.get()))
			{
				holdInteractable->OnInteractStart(mOwner);
			}
		}

		// 長押し中
		if (InputAction::Pressed(INTERACT))
		{
			if (auto* holdInteractable = dynamic_cast<IHoldInteracted*>(component.get()))
			{
				holdInteractable->OnInteracting(mOwner);
			}
		}

		// 長押し終了
		if (InputAction::Released(INTERACT))
		{
			if (auto* holdInteractable = dynamic_cast<IHoldInteracted*>(component.get()))
			{
				holdInteractable->OnInteractEnd(mOwner);
			}
		}
	}
}

GameObject* PlayerDetector::FindInteractableObject() const
{
	if (!playerCam)
	{
		return nullptr;
	}

	Transform* cameraTransform = playerCam->GetComponent<Transform>();
	if (!cameraTransform)
	{
		return nullptr;
	}

	//プレイヤーカメラの位置から正面へ調査用レイを作成する
	Physics::Ray detactRay;
	detactRay.direction = cameraTransform->GetForward();
	detactRay.distance = mDetectRange;
	detactRay.origin = cameraTransform->GetWorldPosition();

	//レイヤーマスクを作成して、Interactableレイヤーのオブジェクトのみを検出する
	LayerMask adminLayerMask = GetLayerMask({Layer::Interactable});
	Physics::RaycastHit hit = Physics::Raycast(detactRay, mOwner, adminLayerMask);
	Physics::DrawRay(detactRay, DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f), 0.1f);

	if (!hit.isHit || !hit.hitObject)
	{
		return nullptr;
	}

	//所持アイテムの使用先も同じレイで選ぶため、調査操作が無いギミックも受け付ける。
	for (const auto& component : hit.hitObject->components)
	{
		if (dynamic_cast<IInteracted*>(component.get()) || dynamic_cast<IHoldInteracted*>(component.get()) ||
			dynamic_cast<IItemUseTarget*>(component.get()))
		{
			return hit.hitObject;
		}
	}

	return nullptr;
}
