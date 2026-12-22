#include "StateTouched.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"

StateTouched::StateTouched(EnemyAIContext* context) : mContext(context)
{
}

void StateTouched::EnterState()
{
	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	// 歩きながらでは進行方向へ体が向け直されるため、立ち止まってから振り向く。
	mContext->enemyMover->Stop();
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);
	BeginLooking();
}

/**
 * @details
 * - 移動に必要な参照がなければ終了し、再び物が当たった場合は振り向きをやり直す
 * - 振り向きが終わってから周囲を確認し、プレイヤーを発見せずに時間が過ぎたら巡回に戻る
 */
void StateTouched::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;

	// 様子をうかがっている間に別の方向から当てられたら、そちらへ向き直して最初から見直す。
	if (blackboard->mWasTouched)
	{
		BeginLooking();
		return;
	}

	// 振り向いている途中で時間を減らすと、背後から当てられたときに向き終える前に見終えてしまう。
	if (mContext->enemyMover->IsTurning())
	{
		return;
	}

	mLookTimer -= deltaTime;
	if (mLookTimer > 0.0f)
	{
		return;
	}

	// 視認時はEnemyStateMachineが先に掴みか追跡へ切り替える。物の接触だけでは捜索の起点が分からないため巡回へ戻る。
	mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
}

void StateTouched::ExitState()
{
}

bool StateTouched::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 再度の接触はこのステートのまま向き直すため、UpdateStateで扱う。
	// 物音は、当たった瓶が足元で割れる音に反応して自分の足元を調べに行かないよう受け付けない。
	return interrupt == EnemyInterrupt::PlayerContact || interrupt == EnemyInterrupt::PlayerDetected;
}

void StateTouched::BeginLooking()
{
	mLookTimer = mLookDuration;
	// 向きを決められなかった接触ではゼロが入っており、その場合EnemyMoverは今の向きを保つ。
	mContext->enemyMover->LookAtDirection(mContext->enemyAIBlackBoard->mLastTouchDirection);
}
