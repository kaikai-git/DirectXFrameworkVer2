#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>
struct EnemyAIContext;

 enum class EnemyStateType
{
	Patrol,
    Chase,
    Idle,
    Investigate,    //音の鳴った方向に進む　 警戒度　低
    Search,         //プレイヤーを見失った 
    Alert,
	Attack,
};

/**
 * @brief 敵が現在どのステートで動いているかを管理し、
 * ステートの生成・更新・切り替えを行うクラス
 */
class EnemyStateMachine
{
public:
    //void Init(EnemyAIContext* context);
    void Init(EnemyAIContext* newContext);

    void Update(float deltaTime);
    void ChangeState(EnemyStateType nextState);
    EnemyStateType GetCurrentState()const { return mCurrentStateType; }
private:
	EnemyStateType mInitState = EnemyStateType::Patrol;
	EnemyStateType mCurrentStateType = EnemyStateType::Patrol;
    
    void RegisterStates(EnemyAIContext* newContext);

    //EnemyAIContext* context = nullptr;

    std::unordered_map<
        EnemyStateType,
        std::unique_ptr<IEnemyState>
    > mStates;

    IEnemyState* mCurrentState = nullptr;
};

