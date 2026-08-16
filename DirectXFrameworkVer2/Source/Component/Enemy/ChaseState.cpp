#include "ChaseState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyMover.h"

ChaseState::ChaseState(EnemyAIContext* context)
	: context(context)
{
}

void ChaseState::EnterState()
{
	GameObject* g = context->enemyAIBlackBoard->player;
	context->enemyMover->SetDestination(g);
}


void ChaseState::UpdateState(float deltaTime)
{
	GameObject* g = context->enemyAIBlackBoard->player;
}

void ChaseState::ExitState()
{

}
