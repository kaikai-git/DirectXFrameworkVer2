#pragma once
#include "Component.h"
#include "AI/EnemyStateMachine.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"

/**
 * @brief 敵AI全体の起動・更新を担当し、
 * Blackboard・Context・StateMachine・各種Componentを接続する司令塔となるComponent
 */
class EnemyAIController :public Component
{
	DECLARE_COMPONENT(EnemyAIController)

private:
	EnemyStateMachine enemyStateMachine;
	EnemyAIBlackBoard enemyAIBlackBoard;
	EnemyAIContext enemyAIContext;
	float mBaseSuspicionIncrease = 0.1f;//疑念度が上昇する速度
	float mSuspicionDecrease = 0.1f;    //疑念度が減少する速度
	void UpdatePerception(float deltaTime);
	float mMinimumVisibility = 0.2f;	//完全な暗闇でも近距離なら多少見える、最低視認係数
	float mMinimumDistanceFactor = 0.25f; //視界の最遠部でも残す最低距離係数
public:
	EnemyAIController(GameObject* owner, const int& updateOrder = 40);
	void Start()override;
	void Update(float deltaTime)override;

	void UpdateSuspicion(float deltaTime);
	EnemyStateType GetCurrentState() const { return enemyStateMachine.GetCurrentState(); }

	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

};

