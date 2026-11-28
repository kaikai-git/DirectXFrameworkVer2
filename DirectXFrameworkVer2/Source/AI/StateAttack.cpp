#include "StateAttack.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"

StateAttack::StateAttack(EnemyAIContext* context) : mContext(context) {}

/** @brief 足を止め、壊す物を狙う場合は振り下ろす前にその方向を向く */
void StateAttack::EnterState()
{
	mElapsedTime = 0.0f;
	mHasAttacked = false;
	if (!mContext || !mContext->enemyMover)
	{
		return;
	}
	mContext->enemyMover->Stop();

	// 追跡中は経路に沿って走っているので、壊す物の方を向いているとは限らない。
	// 選んだときに狙った向きへ向き直し、振り下ろすモーションと、当たりを調べるレイの向きをそろえる。
	if (!mContext->breakTarget.GetUUID().empty())
	{
		const DirectX::SimpleMath::Vector3 enemyPosition = mContext->enemyMover->GetOwner()->GetTransform()->GetWorldPosition();
		mContext->enemyMover->LookAtDirection(mContext->breakAimPosition - enemyPosition);
	}
}

/**
 * @brief 攻撃の時刻に一度だけ、狙った壊せる物かプレイヤーに攻撃し、攻撃の時間が過ぎたら追跡へ戻る
 *
 * @param deltaTime シミュレーションの経過秒数
 */
void StateAttack::UpdateState(float deltaTime)
{
	//if (!context || !context->enemyAttack || !context->enemyAIBlackBoard || !context->stateMachine) return;
	GameObject* player = mContext->enemyAIBlackBoard->mPlayer;

	mElapsedTime += deltaTime;

	//攻撃タイミングになったら一度だけ攻撃
	if (!mHasAttacked && mElapsedTime >= mContext->enemyAttack->GetHitTiming())
	{
		mHasAttacked = true;
	

		if (mContext->breakTarget.GetUUID().empty())
		{
			mContext->enemyAttack->TryHit(player);
		}
		else
		{
			mContext->enemyAttack->TryBreakTarget(mContext->breakTarget.Get(), mContext->breakAimPosition);
		}
	}

	//ステートに滞在する時間を過ぎたら状態遷移
	if (mElapsedTime >= mContext->enemyAttack->GetAttackDuration())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
	}
}

void StateAttack::ExitState()
{
	// 次に攻撃へ入るまでに、前に狙った物が残って関係ない物を壊そうとしないよう、攻撃を抜けるときに消しておく。
	if (mContext)
	{
		mContext->breakTarget.Clear();
	}
}
