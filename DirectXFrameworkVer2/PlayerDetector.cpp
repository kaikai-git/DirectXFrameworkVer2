#include "PlayerDetector.h"
#include "Physics/Physics.h"
#include "GameObject.h"
#include "Transform.h"
#include "SceneManager.h"
#include "InputAction.h"
#include "IInteracted.h"

PlayerDetector::PlayerDetector(GameObject* owner, const int& updateOrder)
	:Component(owner, updateOrder)
{
	componentName = "PlayerDetector";
}

void PlayerDetector::Start()
{
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	playerCam = scene ? scene->FindGameObject("Camera0") : nullptr;
}

void PlayerDetector::Update(float deltaTime)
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

	if (!InputAction::Triggered(INTERACT))return;

	if (!detectedObject)
	{
		return;
	}

	std::cout << detectedObject->GetName() << std::endl;

	//検出したオブジェクトに付いているすべての調査可能コンポーネントへ通知する
	for (const auto& component : detectedObject->components)
	{
		if (auto* interactable = dynamic_cast<IInteracted*>(component.get()))
		{
			interactable->OnInteracted(mOwner);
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

	//レイヤー設定だけでなく、実際にインタラクト処理を持つ対象か確認する
	for (const auto& component : hit.hitObject->components)
	{
		if (dynamic_cast<IInteracted*>(component.get()))
		{
			return hit.hitObject;
		}
	}

	return nullptr;
}
void PlayerDetector::DebugComponent()
{
	ImGui::DragFloat("DetectRange", &mDetectRange, 0.1f, 0.1f, 100.0f);

}

void PlayerDetector::LoadComponent(const nlohmann::json& compJson)
{
	mDetectRange = compJson.value("DetectRange", mDetectRange);
}

nlohmann::json PlayerDetector::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["DetectRange"] = mDetectRange;

	return compJson;
}
