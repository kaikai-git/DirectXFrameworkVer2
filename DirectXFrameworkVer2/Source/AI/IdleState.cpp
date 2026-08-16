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
}


void IdleState::UpdateState(float deltaTime)
{
	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->stateMachine)
	{
		return;
	}

	//プレイヤーを視認したら、追跡状態に
	if (context->enemyAIBlackBoard->canSeePlayer)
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
