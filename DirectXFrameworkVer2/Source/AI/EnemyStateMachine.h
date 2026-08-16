#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>
struct EnemyAIContext;

 enum class EnemyStateType
{
    CHASE,
    IDLE,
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
    EnemyStateType initState = EnemyStateType::IDLE;
    EnemyStateType currentStateType = EnemyStateType::IDLE;
    
    void RegisterStates(EnemyAIContext* newContext);

    //EnemyAIContext* context = nullptr;

    std::unordered_map<
        EnemyStateType,
        std::unique_ptr<IEnemyState>
    > states;

    IEnemyState* currentState = nullptr;
};

