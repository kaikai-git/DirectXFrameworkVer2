#include "EnemyAIController.h"

EnemyAIController::EnemyAIController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyAIController";

}

void EnemyAIController::Start()
{
	enemyAIContext.stateMachine = &enemyStateMachine;
	enemyAIContext.enemyAIBlackBoard = &enemyAIBlackBoard;

	enemyStateMachine.Initialize(&enemyAIContext);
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
