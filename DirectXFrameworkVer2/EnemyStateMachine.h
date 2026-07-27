#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>

 enum EnemyStateType
{
    Chase,
    B,
};
class EnemyStateMachine
{
public:
    //void Initialize(EnemyAIContext* context);
    void Initialize();

    void Update(float deltaTime);
    void ChangeState(EnemyStateType nextState);

private:
    EnemyStateType initState = Chase;

    void RegisterStates();

    //EnemyAIContext* context = nullptr;

    std::unordered_map<
        EnemyStateType,
        std::unique_ptr<IEnemyState>
    > states;

    IEnemyState* currentState = nullptr;
};

