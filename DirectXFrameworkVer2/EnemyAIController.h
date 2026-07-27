#pragma once
#include "Component.h"
#include "EnemyStateMachine.h"
#include "EnemyAIBlackBoard.h"

class EnemyAIController :public Component
{
private:
	EnemyStateMachine enemyStateMachine;
	EnemyAIBlackBoard enemyAIBlackBoard;
	EnemyAIContext enemyAIContext;

public:
	EnemyAIController(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;

	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

};

