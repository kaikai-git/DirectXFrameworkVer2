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
	 playerCam = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Camera0");
}

void PlayerDetector::Update(float deltaTime)
{
	OnInteract();
}


//カメラの前方にレイを飛ばして、プレイヤーが調査できる範囲にいるか判定する
void PlayerDetector::OnInteract()
{
	if(!InputAction::Triggered(INTERACT))return;

	Physics::Ray detactRay;
	detactRay.direction = playerCam->GetComponent<Transform>()->GetForward();
	detactRay.distance = mDetectRange;
	detactRay.origin = playerCam->GetComponent<Transform>()->GetWorldPosition();

	//レイヤーマスクを作成して、Interactableレイヤーのオブジェクトのみを検出する
	LayerMask adminLayerMask = GetLayerMask({Layer::Interactable});
	Physics::RaycastHit hit = Physics::Raycast(detactRay, mOwner, adminLayerMask);
	Physics::DrawRay(detactRay, DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f), 0.1f);

	if(hit.isHit)
	{
		std::cout << hit.hitObject->GetName() << std::endl;
		if (hit.hitObject->GetTag() == Tag::TEST)
		{
			for (const auto& component : hit.hitObject->components)
			{
				Component* c = component.get();

				if (auto* t = dynamic_cast<IInteracted*>(c))
				{

					t->OnInteracted();
				}
			}
		}
	}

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
