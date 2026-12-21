#include "StateAttack.h"
#include "EnemyAIContext.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyAnimator.h"
#include "Enemy/WeaponHitbox.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "PoseRecord.h"
#include "Transform.h"

StateAttack::StateAttack(EnemyAIContext* context) : mContext(context) {}

/**
 * @details
 * - 攻撃アニメーションを先頭から再生し、前の振りの命中記録を消す
 * - 敵の移動を止め、障害物を見つけたときの方向へ一度だけ向き直る
 */
void StateAttack::EnterState()
{
	mTimeWithoutPoseProgress = 0.0f;
	mLastPlaybackTime = 0.0f;
	if (mContext && mContext->enemyAnimator) mContext->enemyAnimator->RestartAttackAnimation();
	if (mContext && mContext->enemyAttack)
	{
		if (WeaponHitbox* weapon = mContext->enemyAttack->GetWeaponHitbox()) weapon->ResetSwing();
		mContext->enemyAttack->BeginSwing();
	}
	if (!mContext || !mContext->enemyMover)
	{
		return;
	}
	mContext->enemyMover->Stop();

	const DirectX::SimpleMath::Vector3 position = mContext->enemyMover->GetOwner()->GetTransform()->GetWorldPosition();
	// 障害物の中心が壁の陰にあっても、レイが通った方向へ鉈を振る。
	const DirectX::SimpleMath::Vector3 directionToAimPos = mContext->breakAimPosition - position;
	mContext->enemyMover->FaceDirectionImmediately(directionToAimPos);
}

/**
 * @details
 * - 攻撃を再生できない場合は追跡へ戻る
 * - 振り始めに選んだ障害物に刃が重なり、壁に遮られていなければ破壊を試みる
 * - 最後の姿勢の接触を処理してから自然終了を調べ、姿勢が進まないときも追跡へ戻す
 */
void StateAttack::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->stateMachine) return;
	EnemyAttack* attack = mContext->enemyAttack;
	EnemyAnimator* animator = mContext->enemyAnimator;
	if (!attack || !animator || !animator->IsAttackPlaying())
	{
		// 無効化・クリップの変更・再生の停止は次の描画を待たずに追跡へ戻す。
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
		return;
	}
	GameObject* target = mContext->breakTarget.Get();
	if (WeaponHitbox* weapon = attack->GetWeaponHitbox())
	{
		DirectX::SimpleMath::Vector3 contactPosition;
		if (weapon->TryGetContact(target, contactPosition))
		{
			attack->TryApplyWeaponHit(target, contactPosition);
		}
	}
	const PosedClipTime* pose = animator->GetDrawnAttackPose();
	if (pose && pose->playbackTime > mLastPlaybackTime)
	{
		mLastPlaybackTime = pose->playbackTime;
		mTimeWithoutPoseProgress = 0.0f;
	}
	else
	{
		mTimeWithoutPoseProgress += deltaTime;
	}

	if ((pose && pose->hasReachedEnd) || mTimeWithoutPoseProgress >= attack->GetAttackPoseTimeout())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
	}
}

void StateAttack::ExitState()
{
	// 次に攻撃へ入るまでに、前に狙った物が残って関係ない物を壊そうとしないよう、攻撃を抜けるときに消しておく。
	if (mContext)
	{
		if (mContext->enemyAttack)
		{
			if (WeaponHitbox* weapon = mContext->enemyAttack->GetWeaponHitbox()) weapon->ResetSwing();
		}
		mContext->breakTarget.Clear();
	}
}
