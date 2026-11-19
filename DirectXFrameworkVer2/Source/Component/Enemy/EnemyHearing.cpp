#include "EnemyHearing.h"
#include "GameObject.h"
#include "Transform.h"
#include "Physics/Physics.h"
#include "ResolvedSoundEvent.h"
#include "SoundEventSystem.h"
#include "Enemy/EnemyMover.h"
#include "SceneBuilder.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
EnemyHearing::EnemyHearing(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// ロード画面の裏で生成中のシーンの敵は、まだ音を聞く必要がない。
	// SoundEventSystemはロックを持たず、ワーカーから登録すると更新中のメインスレッドとぶつかるため、有効化時のStartRuntimeまで遅らせる。
	if (!SceneBuilder::IsBuildingOnThisThread())
	{
		SoundEventSystem::GetInstance().AddObserver(this);
	}
}

EnemyHearing::~EnemyHearing()
{
	SoundEventSystem::GetInstance().RemoveObserver(this);
}

void EnemyHearing::StartRuntime()
{
	// ワーカーで生成された敵は、シーンが有効化されるここで初めて登録される。登録済みなら何もしない。
	SoundEventSystem::GetInstance().AddObserver(this);
}

void EnemyHearing::UpdateRuntime(float deltaTime)
{

}

void EnemyHearing::OnSoundEmitted(const ResolvedSoundEvent& soundEvent)
{
	//遮蔽物を考慮しない距離での音判断

	if (!mTransform || soundEvent.source == mOwner)return;	//自分の出した音は無視する

	// デバッグ設定で聴覚を無効にしている間は、音を記録しない。
	// 記録してしまうと無効中に聞いた音が残り、無効化を解除した直後にその古い音へ反応して調べに行ってしまう。
	if (EnemyPerceptionDebugSettings::IsHearingMuted())
	{
		return;
	}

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
	DirectX::SimpleMath::Vector3& outPosition, std::optional<SELabel>& outLabel)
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
