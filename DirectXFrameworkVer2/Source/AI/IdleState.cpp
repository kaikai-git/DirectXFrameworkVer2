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
	context->enemyMover->Stop();
}


void IdleState::UpdateState(float deltaTime)
{
	if (context->enemyAIBlackBoard->canSeePlayer)
	{
		context->stateMachine->ChangeState(EnemyStateType::CHASE);
	}
 
}

void IdleState::ExitState()
{

}
