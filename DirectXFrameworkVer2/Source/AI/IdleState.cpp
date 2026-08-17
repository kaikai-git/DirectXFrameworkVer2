#include "IdleState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"

IdleState::IdleState(EnemyAIContext* context) : context(context)
{
}

void IdleState::EnterState()
{
	if (context && context->enemyMover)
	{
		context->enemyMover->Stop();
	}
	context->enemyMover->SetMoveState(EnemyMoveState::WALK);

}


void IdleState::UpdateState(float deltaTime)
{
	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->stateMachine)
	{
		return;
	}

	//疑念度が最大になり、プレイヤーを発見したら追跡状態にする
	if (context->enemyAIBlackBoard->IsPlayerDetected())
	{
		context->stateMachine->ChangeState(EnemyStateType::CHASE);
		return;
	}

	//物音を聞いたらその調査状態に
	if (context->enemyAIBlackBoard->heardSound)
	{
		context->stateMachine->ChangeState(EnemyStateType::INVESTIGATE);
	}
 
}

void IdleState::ExitState()
{

}
