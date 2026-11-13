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
	EnemyStateMachine mEnemyStateMachine;
	EnemyAIBlackBoard mEnemyAIBlackBoard;
	EnemyAIContext mEnemyAIContext;
	float mBaseSuspicionIncrease = 0.1f;//疑念度が上昇する速度
	float mSuspicionDecrease = 0.1f;    //疑念度が減少する速度
	void UpdatePerception(float deltaTime);
	float mMinimumVisibility = 0.2f;	//完全な暗闇でも近距離なら多少見える、最低視認係数
	float mMinimumDistanceFactor = 0.25f; //視界の最遠部でも残す最低距離係数
	bool mStartCooking = false; //Play開始時に巡回ではなく、置かれた場所で調理を始めるか
public:
	EnemyAIController(GameObject* owner, const int& updateOrder = 40);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;

	void UpdateSuspicion(float deltaTime);
	EnemyStateType GetCurrentState() const { return mEnemyStateMachine.GetCurrentState(); }
	const EnemyAIBlackBoard& GetBlackBoard() const { return mEnemyAIBlackBoard; }

	void DebugComponent()override;

};
