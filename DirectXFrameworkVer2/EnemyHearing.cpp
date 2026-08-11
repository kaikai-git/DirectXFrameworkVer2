#include "EnemyHearing.h"
#include "GameObject.h"
#include "Transform.h"
#include "Physics.h"
#include "ResolvedSoundEvent.h"
#include "SoundEventSystem.h"
EnemyHearing::EnemyHearing(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyHearing";
	SoundEventSystem::GetInstance().AddObserver(this);
}

EnemyHearing::~EnemyHearing()
{
	SoundEventSystem::GetInstance().RemoveObserver(this);
}

void EnemyHearing::Start()
{
	mTransform = mOwner->GetComponent<Transform>();
}

void EnemyHearing::Update(float deltaTime)
{

}

void EnemyHearing::OnSoundEmitted(const ResolvedSoundEvent& soundEvent)
{
	//音の発生個所からエネミーまでレイを飛ばして
	//当たったコライダーの数だけ減衰させる
	Physics::Ray soundRay;
	soundRay.origin = soundEvent.position;
	soundRay.direction = mTransform->GetWorldPosition() - soundEvent.position;
	soundRay.distance = soundEvent.maxDistance;

	Physics::RaycastHit RaycastHit = Physics::Raycast(soundRay, mOwner);
	Physics::DrawRay(soundRay, Vector3(1.0f, 1.0f, 1.0f),1.0f);

	if (RaycastHit.isHit)
	{
		
	}
}

void EnemyHearing::DebugComponent()
{

}

void EnemyHearing::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json EnemyHearing::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;

	return compJson;
}
