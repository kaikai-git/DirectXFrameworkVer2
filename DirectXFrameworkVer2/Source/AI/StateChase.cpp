#include "StateChase.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "SoundManager.h"

StateChase::StateChase(EnemyAIContext* context)
	: mContext(context)
{
}

/**
 * @brief 追跡開始時に移動先を設定し、追跡用BGMへ切り替える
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

	// 更新ごとに曲が先頭へ戻らないよう、追跡状態への遷移時にだけBGMを切り替える。
	SoundManager::GetInstance().SwitchBGM(BGMLabel::Chase,0.2f);
}


void StateChase::UpdateState(float deltaTime)
{
	if (!mContext ||
		!mContext->enemyAIBlackBoard ||
		!mContext->enemyMover ||
		!mContext->stateMachine)
	{
		return;
	}

    EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;
	if (mContext->enemyAttack && mContext->enemyAttack->IsTargetInRange(blackboard->mPlayer))
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Attack);
		return;
	}

    // プレイヤーを見失った場合は、Searchへ遷移する

	if (!blackboard->mCanSeePlayer)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Search);

		return;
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
	// 状態機械はExitStateの前に遷移先を記録するため、攻撃へ移る場合は追跡BGMを維持する。
	if (mContext &&
		mContext->stateMachine &&
		mContext->stateMachine->GetCurrentState() == EnemyStateType::Attack)
	{
		return;
	}

	SoundManager::GetInstance().SwitchBGM(BGMLabel::Environment,0.8f);

}
