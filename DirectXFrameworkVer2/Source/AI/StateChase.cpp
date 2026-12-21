#include "StateChase.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyAnimator.h"
#include "SoundManager.h"

StateChase::StateChase(EnemyAIContext* context)
	: mContext(context)
{
}

/**
 * @brief 追跡開始時に移動先を設定し、プレイヤーを発見したときは発見音を鳴らす
 */
void StateChase::EnterState()
{
    mRepathTimer = 0.0f;

	if (mContext &&
		mContext->enemyAIBlackBoard &&
		mContext->enemyMover)
	{
		mContext->enemyMover->SetDestination(mContext->enemyAIBlackBoard->mLastKnownPlayerPosition);
		mRepathTimer = mRepathInterval;
	}
	mContext->enemyMover->SetMoveState(EnemyMoveState::Dash);

	// 攻撃を終えて追跡へ戻っただけの場合は、発見が続いているので鳴らさない。
	const bool isResumingAfterAttack = mIsResumingAfterAttack;
	mIsResumingAfterAttack = false;
	if (isResumingAfterAttack)
	{
		return;
	}

	// 視線が一瞬途切れてすぐ再発見した場合に同じ音が重なって鳴らないよう、
	// この敵の発見音が鳴っている間は鳴らし直さない。
	const GameObject* enemy = mContext->enemyMover->GetOwner();
	SoundManager& sound = SoundManager::GetInstance();
	if (!sound.IsSEPlaying(SELabel::Discovery, enemy))
	{
		sound.PlaySE(SELabel::Discovery, 1.0f, enemy);
	}
}


/**
 * @details
 * - 追跡に必要な参照がなければ終了し、プレイヤーを見失った場合は捜索へ移る
 * - 進路を塞ぐ物を壊せる場合は、対象と狙う位置を記録して攻撃へ移る
 * - 追跡を続ける場合は、一定間隔で移動先を更新する
 */
void StateChase::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;
	if (!blackboard->mCanSeePlayer)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Search);
		return;
	}

	// プレイヤーには接触して掴むまで近づき、進路を塞ぐ障害物にだけ鉈を振る。
	EnemyAttack* attack = mContext->enemyAttack;
	if (attack)
	{
		GameObject* breakTarget = attack->FindBlockingBreakable(blackboard->mLastKnownPlayerPosition);
		if (breakTarget && mContext->enemyAnimator && mContext->enemyAnimator->CanPlayAttack())
		{
			mContext->breakTarget.Set(breakTarget);
			// 攻撃に入った瞬間に同じ向きへ体を合わせられるよう、選択時の狙いを覚えておく。
			mContext->breakAimPosition = blackboard->mLastKnownPlayerPosition;
			mContext->stateMachine->ChangeState(EnemyStateType::Attack);
			return;
		}
	}

    mRepathTimer -= deltaTime;

    if (mRepathTimer <= 0.0f)
    {
        mContext->enemyMover->SetDestination(blackboard->mLastKnownPlayerPosition);

        mRepathTimer = mRepathInterval;
    }
}

void StateChase::ExitState()
{
	// 状態機械はExitStateの前に遷移先を記録するため、ここで攻撃へ移るかどうかを判定できる。
	// 攻撃の後は必ず追跡へ戻るので、そのときに発見音を鳴らし直さないよう覚えておく。
	mIsResumingAfterAttack =
		mContext &&
		mContext->stateMachine &&
		mContext->stateMachine->GetCurrentState() == EnemyStateType::Attack;
}

bool StateChase::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 視認だけで毎フレーム追跡の更新が止まらないよう、掴めるときだけ追跡を中断する。
	return interrupt == EnemyInterrupt::PlayerContact;
}
