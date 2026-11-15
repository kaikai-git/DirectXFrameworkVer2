#include "StateAlert.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
StateAlert::StateAlert(EnemyAIContext* context) : mContext(context)
{
}

void StateAlert::EnterState()
{
	mContext->enemyMover->Stop();
    mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}

void StateAlert::UpdateState(float deltaTime)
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


    if (!blackboard->mCanSeePlayer && blackboard->GetSuspicion() <= 0.0f)
    {
        mContext->stateMachine->ChangeState( EnemyStateType::Patrol);
    }

}

void StateAlert::ExitState()
{
}

bool StateAlert::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 警戒中はすでにプレイヤーの姿を捉えて見続けているので、物が当たったり音がしたりしても目を離さない。
	// 疑念度が最大になって発見に至った場合だけ、追跡へ移る。
	return interrupt == EnemyInterrupt::PlayerDetected;
}
