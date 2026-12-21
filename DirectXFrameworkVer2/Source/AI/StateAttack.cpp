#include "StateAttack.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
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
 * @brief 足を止めてこの振りの開始姿勢を区切り、選んだ相手の方へ一度だけ向き直る
 * @details
 * - 前の振りの標本を捨て、今回狙う相手の種類を確定する
 * - 家具は選んだときの狙い、プレイヤーは振りに入った瞬間の位置を使う
 */
void StateAttack::EnterState()
{
	mTimeWithoutPoseProgress = 0.0f;
	mLastPlaybackTime = 0.0f;
	if (mContext && mContext->enemyAnimator) mContext->enemyAnimator->RestartAttackAnimation();
	// 追跡中に選んだ家具のIDがあれば、今回の一振りは家具用。途中で家具が消えてもプレイヤーに狙いを移さない。
	mAttackTarget = AttackTarget::Player;
	if (mContext && !mContext->breakTarget.GetUUID().empty())
	{
		mAttackTarget = AttackTarget::BreakableObject;
	}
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
	DirectX::SimpleMath::Vector3 aim = position;
	if (mAttackTarget == AttackTarget::BreakableObject)
	{
		aim = mContext->breakAimPosition;
	}
	else if (mContext->enemyAIBlackBoard && mContext->enemyAIBlackBoard->mPlayer)
	{
		aim = mContext->enemyAIBlackBoard->mPlayer->GetTransform()->GetWorldPosition();
	}
	
	//攻撃対処の方向にすぐに向ける
	const DirectX::SimpleMath::Vector3 directionToAimPos = aim - position;
	mContext->enemyMover->FaceDirectionImmediately(directionToAimPos);
}

/**
 * @brief 振り始めに選んだ対象と鉈が重なったときに攻撃を適用し、振り終わると追跡へ戻る
 *
 * @details
 * - 振りの途中で家具が消えても別の対象を選ばず、選択済みの相手との接触だけを調べる
 * - 現在の刃が対象に重なり、壁に遮られていないときに攻撃を適用する
 * - 最後の姿勢の接触を処理してから自然終了を調べ、姿勢が進まないときも追跡へ戻す
 * @param deltaTime シミュレーションの経過秒数
 */
void StateAttack::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->enemyAIBlackBoard || !mContext->stateMachine) return;
	EnemyAttack* attack = mContext->enemyAttack;
	EnemyAnimator* animator = mContext->enemyAnimator;
	if (!attack || !animator || !animator->IsAttackPlaying())
	{
		// 無効化・クリップの変更・再生の停止は次の描画を待たずに追跡へ戻す。
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
		return;
	}
	GameObject* target = mContext->enemyAIBlackBoard->mPlayer;
	if (mAttackTarget == AttackTarget::BreakableObject)
	{
		target = mContext->breakTarget.Get();
	}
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
