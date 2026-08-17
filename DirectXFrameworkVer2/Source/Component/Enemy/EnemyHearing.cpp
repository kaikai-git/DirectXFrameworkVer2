#include "EnemyHearing.h"
#include "GameObject.h"
#include "Transform.h"
#include "Physics/Physics.h"
#include "ResolvedSoundEvent.h"
#include "SoundEventSystem.h"
#include "Enemy/EnemyMover.h"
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
	//遮蔽物を考慮しない距離での音判断

	if (!mTransform || soundEvent.source == mOwner)return;	//自分の出した音は無視する
	const Vector3 enemyPosition = mTransform->GetWorldPosition();
	const Vector3 toEnemyFromSoundPos = enemyPosition - soundEvent.position;

	const float distanceToEnemy = toEnemyFromSoundPos.Length();

	if (distanceToEnemy > soundEvent.maxDistance)
	{
		return;
	}

	//todo 距離減衰と遮蔽物判定も入れる

	mLastHeardPosition = soundEvent.position;
	mHasNewSound = true;

}

bool EnemyHearing::ConsumeLastHeardPosition(
	DirectX::SimpleMath::Vector3& outPosition)
{
	if (!mHasNewSound)
	{
		return false;
	}

	outPosition = mLastHeardPosition;
	mHasNewSound = false;

	return true;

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
