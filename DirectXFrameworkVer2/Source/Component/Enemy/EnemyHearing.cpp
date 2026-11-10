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
	SoundEventSystem::GetInstance().AddObserver(this);
}

EnemyHearing::~EnemyHearing()
{
	SoundEventSystem::GetInstance().RemoveObserver(this);
}

void EnemyHearing::StartRuntime()
{
}

void EnemyHearing::UpdateRuntime(float deltaTime)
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
	mLastHeardLabel = soundEvent.seLabel;
	mHasNewSound = true;

}

bool EnemyHearing::ConsumeLastHeardSound(
	DirectX::SimpleMath::Vector3& outPosition, SELabel& outLabel)
{
	if (!mHasNewSound)
	{
		return false;
	}

	outPosition = mLastHeardPosition;
	outLabel = mLastHeardLabel;
	mHasNewSound = false;

	return true;

}
