#include "PlayerDetector.h"
#include "Physics/Physics.h"
#include "GameObject.h"
#include "CameraComponent.h"
#include "Transform.h"
#include "InputAction.h"
#include "Interact/IInteracted.h"
#include "IHoldInteracted.h"
#include "Component/Item/IItemUseTarget.h"
#include <cmath>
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
	mPlayerCam = nullptr;
	if (mOwner)
	{
		for (GameObject* child : mOwner->GetChildren())
		{
			if (child && child->GetComponent<CameraComponent>())
			{
				mPlayerCam = child;
				break;
			}
		}
	}
	if (!mPlayerCam)
	{
		std::cerr << "PlayerDetector: CameraComponent was not found among Player children." << std::endl;
	}
}

void PlayerDetector::UpdateRuntime(float deltaTime)
{
	if (!mIsEnabled)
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

	for (const auto& component : detectedObject->mComponents)
	{
		// 単発操作
		if (InputAction::Triggered(Action::Interact))
		{
			if (auto* interactable = dynamic_cast<IInteracted*>(component.get()))
			{
				interactable->OnInteracted(mOwner);
			}
		}

		// 長押し開始
		if (InputAction::Triggered(Action::Interact))
		{
			if (auto* holdInteractable = dynamic_cast<IHoldInteracted*>(component.get()))
			{
				holdInteractable->OnInteractStart(mOwner);
			}
		}

		// 長押し中
		if (InputAction::Pressed(Action::Interact))
		{
			if (auto* holdInteractable = dynamic_cast<IHoldInteracted*>(component.get()))
			{
				holdInteractable->OnInteracting(mOwner);
			}
		}

		// 長押し終了
		if (InputAction::Released(Action::Interact))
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
	if (!mPlayerCam)
	{
		return nullptr;
	}

	Transform* cameraTransform = mPlayerCam->GetComponent<Transform>();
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
	bool isInteractable = false;
	for (const auto& component : hit.hitObject->mComponents)
	{
		if (dynamic_cast<IInteracted*>(component.get()) || dynamic_cast<IHoldInteracted*>(component.get()) ||
			dynamic_cast<IItemUseTarget*>(component.get()))
		{
			isInteractable = true;
			break;
		}
	}
	if (!isInteractable)
	{
		return nullptr;
	}

	// 候補はInteractableレイヤーだけで選ぶため、そのままでは壁越しの対象も選ばれてしまう。
	// 候補の表面までの区間を全レイヤーで調べ直し、手前に壁などがあれば調査させない。
	Physics::Ray sightRay = detactRay;
	sightRay.distance = hit.distance;
	if (Physics::IsOccluded(sightRay, mOwner, hit.hitObject, OcclusionTolerance))
	{
		return nullptr;
	}

	return hit.hitObject;
}

Transform* PlayerDetector::GetViewTransform() const
{
	return mPlayerCam ? mPlayerCam->GetComponent<Transform>() : nullptr;
}

bool PlayerDetector::IsInteractionAvailable() const
{
	// UI操作中は調査キーが別の操作に割り当てられるため、調査できない状態として扱う。
	return mIsEnabled && mOwner && mOwner->IsActive() &&
		InputAction::GetCurrentActionMap() == ActionMap::Player;
}

bool PlayerDetector::IsTargetInView(
	const GameObject* target,
	const DirectX::SimpleMath::Vector3& targetPosition,
	float maxDistance) const
{
	Transform* viewTransform = GetViewTransform();
	if (!target || !viewTransform || maxDistance <= 0.0f)
	{
		return false;
	}

	const DirectX::SimpleMath::Vector3 origin = viewTransform->GetWorldPosition();
	const DirectX::SimpleMath::Vector3 toTarget = targetPosition - origin;
	const float distanceSquared = toTarget.LengthSquared();
	// 平方根を求める前に距離の2乗で範囲外を除外し、負荷の大きいRaycastを行う対象を減らす。
	if (distanceSquared > maxDistance * maxDistance)
	{
		return false;
	}

	// カメラと対象がほぼ重なっている場合はレイの向きを決められないが、間に遮蔽物も入り得ないため見えている扱いにする。
	constexpr float OverlapDistanceSquaredEpsilon = 0.000001f;
	if (distanceSquared <= OverlapDistanceSquaredEpsilon)
	{
		return true;
	}

	// 各Colliderのレイ判定は単位ベクトルの向きを前提とするため、対象への向きを正規化し、
	// レイの長さを対象までの距離にそろえる。
	Physics::Ray sightRay;
	sightRay.origin = origin;
	sightRay.distance = std::sqrt(distanceSquared);
	sightRay.direction = toTarget / sightRay.distance;
	return !Physics::IsOccluded(sightRay, mOwner, target, OcclusionTolerance);
}
