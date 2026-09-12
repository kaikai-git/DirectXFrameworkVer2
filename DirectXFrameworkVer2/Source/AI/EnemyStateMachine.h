#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>
struct EnemyAIContext;

 enum class EnemyStateType
{
	PATROL,
    CHASE,
    IDLE,
    INVESTIGATE,    //音の鳴った方向に進む　 警戒度　低
    SEARCH,         //プレイヤーを見失った 
    ALERT,
	ATTACK,
};

/**
 * @brief 敵が現在どのステートで動いているかを管理し、
 * ステートの生成・更新・切り替えを行うクラス
 */
class EnemyStateMachine
{
public:
    //void Initialize(EnemyAIContext* context);
    void Init(EnemyAIContext* newContext);

    void Update(float deltaTime);
    void ChangeState(EnemyStateType nextState);
    EnemyStateType GetCurrentState()const { return currentStateType; }
private:
	EnemyStateType initState = EnemyStateType::PATROL;
	EnemyStateType currentStateType = EnemyStateType::PATROL;
    
    void RegisterStates(EnemyAIContext* newContext);

    //EnemyAIContext* context = nullptr;

    std::unordered_map<
        EnemyStateType,
        std::unique_ptr<IEnemyState>
    > states;

    IEnemyState* currentState = nullptr;
};

