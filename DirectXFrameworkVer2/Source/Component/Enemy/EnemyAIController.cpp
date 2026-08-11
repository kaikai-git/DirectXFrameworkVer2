#include "EnemyAIController.h"
#include "GameObject.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
EnemyAIController::EnemyAIController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyAIController";

}

void EnemyAIController::Start()
{
	enemyAIContext.stateMachine = &enemyStateMachine;
	enemyAIContext.enemyAIBlackBoard = &enemyAIBlackBoard;
	enemyAIContext.enemyMover = mOwner->GetComponent<EnemyMover>();
	enemyAIContext.enemyVision = mOwner->GetComponent<EnemyVision>();
	enemyAIContext.enemyHearing = mOwner->GetComponent<EnemyHearing>();

	enemyAIBlackBoard.Init();
	enemyStateMachine.Init(&enemyAIContext);
}

void EnemyAIController::Update(float deltaTime)
{
	enemyStateMachine.Update(deltaTime);
}

void EnemyAIController::DebugComponent()
{
}

void EnemyAIController::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json EnemyAIController::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;

	return compJson;
}
