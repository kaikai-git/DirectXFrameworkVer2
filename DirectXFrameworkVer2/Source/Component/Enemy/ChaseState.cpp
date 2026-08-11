#include "ChaseState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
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


	if (context->enemyHearing->CanHearSound())
	{
		context->enemyMover->LookAtForward();

	}

	//if (context->enemyVision->CanSeeTarget())
	//{
	//	context->enemyMover->SetDestination(g);
	//	context->enemyMover->LookAtForward();

	//}
	//else
	//{
	//	//context->enemyMover->Stop();

	//}
}

void ChaseState::ExitState()
{

}
