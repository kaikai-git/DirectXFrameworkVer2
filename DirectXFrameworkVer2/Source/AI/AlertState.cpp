#include "AlertState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
AlertState::AlertState(EnemyAIContext* context) : mContext(context)
{
}

void AlertState::EnterState()
{
	mContext->enemyMover->Stop();
    mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}

void AlertState::UpdateState(float deltaTime)
{
	EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;

    if (blackboard->mPlayer)
    {
        Transform* enemyTransform = mContext->enemyMover->GetOwner() ->GetComponent<Transform>();

        Transform* playerTransform = blackboard->mPlayer->GetComponent<Transform>();

        if (enemyTransform && playerTransform)
        {
            DirectX::SimpleMath::Vector3 direction = playerTransform->GetWorldPosition() - enemyTransform->GetWorldPosition();

            direction.y = 0.0f;

            mContext->enemyMover->LookAtDirection(direction);
        }
    }


    if (blackboard->IsPlayerDetected())
    {
        mContext->stateMachine->ChangeState(EnemyStateType::Chase);
        return;
    }

    if (!blackboard->mCanSeePlayer && blackboard->GetSuspicion() <= 0.0f)
    {
        mContext->stateMachine->ChangeState( EnemyStateType::Patrol);
    }

}

void AlertState::ExitState()
{
}
