#include "AlertState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
AlertState::AlertState(EnemyAIContext* context) : context(context)
{
}

void AlertState::EnterState()
{
	context->enemyMover->Stop();
    context->enemyMover->SetMoveState(EnemyMoveState::WALK);

}

void AlertState::UpdateState(float deltaTime)
{
	EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

    if (blackboard->player)
    {
        Transform* enemyTransform = context->enemyMover->GetOwner() ->GetComponent<Transform>();

        Transform* playerTransform = blackboard->player->GetComponent<Transform>();

        if (enemyTransform && playerTransform)
        {
            DirectX::SimpleMath::Vector3 direction = playerTransform->GetWorldPosition() - enemyTransform->GetWorldPosition();

            direction.y = 0.0f;

            context->enemyMover->LookAtDirection(direction);
        }
    }


    if (blackboard->IsPlayerDetected())
    {
        context->stateMachine->ChangeState(EnemyStateType::CHASE);
        return;
    }

    if (!blackboard->canSeePlayer && blackboard->GetSuspicion() <= 0.0f)
    {
        context->stateMachine->ChangeState( EnemyStateType::PATROL);
    }

}

void AlertState::ExitState()
{
}
