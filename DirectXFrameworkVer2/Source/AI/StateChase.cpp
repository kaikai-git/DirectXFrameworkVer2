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
 * @brief 間にある壊せる物かプレイヤーに攻撃が届けば攻撃へ移り、プレイヤーを見失えば捜索へ移る
 * @param deltaTime シミュレーションの経過秒数
 */
void StateChase::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

    EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;
	EnemyAttack* attack = mContext->enemyAttack;
	if (attack)
	{
		// プレイヤーが見えている間だけ、プレイヤーとの間にある壊せる物を探す。
		// 攻撃範囲の判定は水平距離しか見ないので、先に調べないと、間にある物越しにプレイヤーを殴ってしまう。
		GameObject* breakTarget = nullptr;
		if (blackboard->mCanSeePlayer)
		{
			breakTarget = attack->FindBlockingBreakable(blackboard->mLastKnownPlayerPosition);
		}
		if ((breakTarget || attack->IsTargetInRange(blackboard->mPlayer)) &&
			mContext->enemyAnimator && mContext->enemyAnimator->CanPlayAttack(breakTarget == nullptr))
		{
			// 壊す物が無ければnullptrが入って参照が空になり、攻撃の状態ではプレイヤーを攻撃する。
			mContext->breakTarget.Set(breakTarget);
			// 攻撃に入った瞬間に同じ向きへ体を合わせられるよう、選択時の狙いを覚えておく。
			mContext->breakAimPosition = blackboard->mLastKnownPlayerPosition;
			mContext->stateMachine->ChangeState(EnemyStateType::Attack);
			return;
		}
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
	// 状態機械はExitStateの前に遷移先を記録するため、ここで攻撃へ移るかどうかを判定できる。
	// 攻撃の後は必ず追跡へ戻るので、そのときに発見音を鳴らし直さないよう覚えておく。
	mIsResumingAfterAttack =
		mContext &&
		mContext->stateMachine &&
		mContext->stateMachine->GetCurrentState() == EnemyStateType::Attack;
}
