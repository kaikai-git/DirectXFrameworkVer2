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
	Cook,           //キッチンで調理している。古時計の鐘だけに気付いて調査へ移る
};

/**
 * @brief 敵が現在どのステートで動いているかを管理し、
 * ステートの生成・更新・切り替えを行うクラス
 */
class EnemyStateMachine
{
public:
    //void Init(EnemyAIContext* context);
    /**
     * @brief ステートを登録し、最初のステートを開始する
     * @param newContext 各ステートが参照する敵の情報
     * @param initialState 最初に開始するステート。調理から始めるかどうかなど、敵の設定によって異なる
     */
    void Init(EnemyAIContext* newContext, EnemyStateType initialState);

    void Update(float deltaTime);
    void ChangeState(EnemyStateType nextState);
    EnemyStateType GetCurrentState()const { return mCurrentStateType; }
private:
	EnemyStateType mCurrentStateType = EnemyStateType::Patrol;
    
    void RegisterStates(EnemyAIContext* newContext);

    //EnemyAIContext* context = nullptr;

    std::unordered_map<
        EnemyStateType,
        std::unique_ptr<IEnemyState>
    > mStates;

    IEnemyState* mCurrentState = nullptr;
};

