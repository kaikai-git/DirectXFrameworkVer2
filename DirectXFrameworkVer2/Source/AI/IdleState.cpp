#include "IdleState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"

IdleState::IdleState(EnemyAIContext* context) : context(context)
{
}

void IdleState::EnterState()
{
	GameObject* g = context->enemyAIBlackBoard->player;
	context->enemyMover->SetDestination(g);
}


void IdleState::UpdateState(float deltaTime)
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

void IdleState::ExitState()
{

}
