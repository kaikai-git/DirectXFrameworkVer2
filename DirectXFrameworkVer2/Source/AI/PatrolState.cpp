#include "PatrolState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"

PatrolState::PatrolState(EnemyAIContext* context) : context(context)
{

}

void PatrolState::EnterState()
{
	//ランダムな巡回地点を保持

	TrySetNewPatrolPoint();
	arriveWaitTimer = arriveWaitTime;

}

void PatrolState::UpdateState(float deltaTime)
{

	EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

	//プレイヤーを視認したらChase
	if (blackboard->canSeePlayer)
	{
		context->stateMachine->ChangeState(EnemyStateType::CHASE);
		return;
	}

	//音を聞いたらInvestigate
	if (blackboard->heardSound)
	{
		context->stateMachine->ChangeState(EnemyStateType::INVESTIGATE);

		return;
	}



	//現在の巡回地点へNavMesh移動
	if (!context->enemyMover->HasArrived())return;

	//到着したら少し待機
	arriveWaitTimer -= deltaTime;
	
	//指定時間経過したら新しい目的地を指定
	if (arriveWaitTimer > 0.0f)return;
	arriveWaitTimer = arriveWaitTime;

	//指定回数以内に新しい目的地をセット出来なければ用意している巡回ポイントを使用
	TrySetNewPatrolPoint();

}

void PatrolState::ExitState()
{

}

/**
 * @brief 指定回数次の目的地をセットする。セットできなければ用意しているポイントを使用
 *
 */
void PatrolState::TrySetNewPatrolPoint()
{
	int currentTryNum = 0;
	while (currentTryNum < trySetNewPatrolPointNum) 
	{
		DirectX::SimpleMath::Vector3 newPatrolPoint = DirectX::SimpleMath::Vector3::Zero;


		if (context->enemyMover->SetDestination(newPatrolPoint))
		{
			patrolPoint = newPatrolPoint;
			break;
		}
		else
		{
			currentTryNum++;
		}
	}
}
