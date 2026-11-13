#include "PlayerDetector.h"
#include "Physics/Physics.h"
#include "GameObject.h"
#include "CameraComponent.h"
#include "Transform.h"
#include "InputAction.h"
#include "Interact/IInteracted.h"
#include "IHoldInteracted.h"
#include "Component/Item/IItemUseTarget.h"
#include "Interact/IInteractionMarker.h"
#include "Physics/PhysicsQuery.h"
#include "BoxCollider.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
	/**
	 * @brief 調査・長押し・アイテムの使用先のいずれかとして扱えるComponentを持つか調べる
	 * @param object 調べるGameObject
	 * @return 調査レイの対象にできる場合はtrue
	 */
	bool HasInteraction(const GameObject* object)
	{
		//所持アイテムの使用先も同じレイで選ぶため、調査操作が無いギミックも受け付ける。
		for (const auto& component : object->mComponents)
		{
			if (dynamic_cast<IInteracted*>(component.get()) || dynamic_cast<IHoldInteracted*>(component.get()) ||
				dynamic_cast<IItemUseTarget*>(component.get()))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * @brief 指定した点から、OBB上で最も近い点までの距離を求める
	 * @param box ワールド空間のOBB
	 * @param point 距離を測る点
	 * @return 最も近い点までの距離。点がOBBの内側にある場合は0
	 */
	float DistanceToBox(const DirectX::BoundingOrientedBox& box, const DirectX::SimpleMath::Vector3& point)
	{
		// OBBの回転を打ち消したローカル空間では軸に沿った箱になるため、各軸を半分の大きさの範囲へ切り詰めるだけで最近点が求まる。
		const DirectX::XMVECTOR extents = DirectX::XMLoadFloat3(&box.Extents);
		const DirectX::XMVECTOR localPoint = DirectX::XMVector3InverseRotate(
			DirectX::XMVectorSubtract(point, DirectX::XMLoadFloat3(&box.Center)),
			DirectX::XMLoadFloat4(&box.Orientation));
		const DirectX::XMVECTOR closestLocal = DirectX::XMVectorClamp(localPoint, DirectX::XMVectorNegate(extents), extents);
		// 回転では長さが変わらないため、ローカル空間での差の長さがそのままワールド空間の距離になる。
		return DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVectorSubtract(localPoint, closestLocal)));
	}
}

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
	RegisterFloatProperty("AimAssistRadius", "AimAssistRadius", mAimAssistRadius, 0.1f, 0.0f, 20.0f);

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
	Physics::DrawRay(detactRay, DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f), 0.1f);

	// 照準の中心で狙えている対象を最優先し、補正によって近くの別の対象へ切り替わらないようにする。
	if (GameObject* aimedObject = FindAimedObject(detactRay))
	{
		return aimedObject;
	}

	// スイッチや小さなアイテムは照準をぴったり重ねにくいため、レイが少し外れていても拾えるよう補正する。
	return FindAimAssistedObject(detactRay);
}

GameObject* PlayerDetector::FindAimedObject(const Physics::Ray& detectRay) const
{
	//レイヤーマスクを作成して、Interactableレイヤーのオブジェクトのみを検出する
	LayerMask adminLayerMask = GetLayerMask({Layer::Interactable});
	Physics::RaycastHit hit = Physics::Raycast(detectRay, mOwner, adminLayerMask);
	if (!hit.isHit || !hit.hitObject || !HasInteraction(hit.hitObject))
	{
		return nullptr;
	}

	// 候補はInteractableレイヤーだけで選ぶため、そのままでは壁越しの対象も選ばれてしまう。
	// 候補の表面までの区間を全レイヤーで調べ直し、手前に壁などがあれば調査させない。
	Physics::Ray sightRay = detectRay;
	sightRay.distance = hit.distance;
	if (Physics::IsOccluded(sightRay, mOwner, hit.hitObject, OcclusionTolerance))
	{
		return nullptr;
	}

	return hit.hitObject;
}

GameObject* PlayerDetector::FindAimAssistedObject(const Physics::Ray& detectRay) const
{
	if (mAimAssistRadius <= 0.0f)
	{
		return nullptr;
	}

	struct Candidate
	{
		GameObject* object;
		DirectX::SimpleMath::Vector3 center;	//視線の遮蔽を調べるBoxの中心
		float missDistance;						//照準の中心からBoxの中心までのずれ
	};
	std::vector<Candidate> candidates;

	const PhysicsQueryFilter filter{ mOwner, nullptr, GetLayerMask({ Layer::Interactable }) };
	TraversePhysicsColliders(filter, [&](Collider* collider, GameObject* object, Transform* transform)
	{
		// 調査対象はすべてBoxColliderで作られているため、補正もBoxだけを対象にして判定を軽く保つ。
		const auto* box = dynamic_cast<const BoxCollider*>(collider);
		if (!box || !transform || !HasInteraction(object))
		{
			return true;
		}

		const DirectX::BoundingOrientedBox worldBox = box->GetWorldBox(transform->GetWorldMatrix());

		// Boxを各面の外側へ補正半径だけ広げ、レイがその範囲を通れば照準が合っているとみなす。
		// 半径はワールド単位で固定のため、遠くの対象ほど画面上の補正幅は小さくなり、離れた物を誤って拾いにくい。
		DirectX::BoundingOrientedBox assistBox = worldBox;
		assistBox.Extents.x += mAimAssistRadius;
		assistBox.Extents.y += mAimAssistRadius;
		assistBox.Extents.z += mAimAssistRadius;
		float assistHitDistance = 0.0f;
		if (!assistBox.Intersects(detectRay.origin, detectRay.direction, assistHitDistance))
		{
			return true;
		}
		// 広げたBoxまでの距離で射程を比べると、補正半径の分だけ届く距離まで伸びてしまう。
		// 照準の中心で狙う場合と同じ射程にするため、元のBox上でカメラに最も近い点までの距離で判定する。
		if (DistanceToBox(worldBox, detectRay.origin) > detectRay.distance)
		{
			return true;
		}

		// 中心がカメラより後ろにある対象は、真横へ近づいただけで広げた範囲に入っているため選ばない。
		const DirectX::SimpleMath::Vector3 center(worldBox.Center);
		const DirectX::SimpleMath::Vector3 toCenter = center - detectRay.origin;
		const float alongRay = toCenter.Dot(detectRay.direction);
		if (alongRay <= 0.0f)
		{
			return true;
		}

		// レイ上で中心に最も近い点からの距離を、照準の中心からのずれとして比べる。
		// 端が近いだけの大きな対象より、照準のすぐ横にある小さな対象を優先できる。
		const float missDistance = (toCenter - detectRay.direction * alongRay).Length();
		candidates.push_back({ object, center, missDistance });
		return true;
	});

	// 照準の中心に近い順に調べ、壁越しではない最初の対象を選ぶ。
	std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b)
		{
			return a.missDistance < b.missDistance;
		});
	for (const Candidate& candidate : candidates)
	{
		// 補正で選ぶ対象も壁越しには調べられないよう、Boxの中心への視線が遮られていないか確かめる。
		// 遮蔽判定もColliderを走査するため、走査の途中ではなく候補を集め終えてから行う。
		// 中心はカメラより前にあることを確認済みなので、距離は0にならず向きを正規化できる。
		const DirectX::SimpleMath::Vector3 toCenter = candidate.center - detectRay.origin;
		Physics::Ray sightRay;
		sightRay.origin = detectRay.origin;
		sightRay.distance = toCenter.Length();
		sightRay.direction = toCenter / sightRay.distance;
		if (!Physics::IsOccluded(sightRay, mOwner, candidate.object, OcclusionTolerance))
		{
			return candidate.object;
		}
	}
	return nullptr;
}

IInteractionMarker* PlayerDetector::FindInteractionMarker(const GameObject* object)
{
	if (!object)
	{
		return nullptr;
	}

	for (const auto& component : object->mComponents)
	{
		if (auto* marker = dynamic_cast<IInteractionMarker*>(component.get()))
		{
			return marker;
		}
	}
	return nullptr;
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
