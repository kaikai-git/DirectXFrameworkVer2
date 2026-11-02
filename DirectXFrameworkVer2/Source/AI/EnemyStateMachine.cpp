#include "EnemyStateMachine.h"
#include "ChaseState.h"
#include "IdleState.h"
#include "InvestigateState.h"
#include "SearchState.h"
#include "PatrolState.h"
#include "AlertState.h"
#include "AttackState.h"

void EnemyStateMachine::Init(EnemyAIContext* newContext)
{
	RegisterStates(newContext);
    ChangeState(mInitState);
}

void EnemyStateMachine::Update(float deltaTime)
{
	if (mCurrentState)
	{
		mCurrentState->UpdateState(deltaTime);
	}
}

/**
 * @brief 登録されているステートの中から次に遷移するステートを指定する
 *
 * @param nextStateType　遷移するステートのenum
 */
void EnemyStateMachine::ChangeState(EnemyStateType nextStateType)
{
    const auto iterator = mStates.find(nextStateType);

    //nextstateに対応するStateが登録されていなければ処理返す
    if (iterator == mStates.end())
    {
        return;
    }

    IEnemyState* nextState = iterator->second.get();

    //現在と同じステートの場合は処理しない
    if (mCurrentState == nextState)
    {
        return;
    }

    mCurrentStateType = nextStateType;
    //現在のステートの解除処理
    if (mCurrentState)
    {
        mCurrentState->ExitState();
    }

    mCurrentState = nextState;
    mCurrentState->EnterState();
}

/**
 * @brief 敵が遷移するステートを登録する
 *
 */
void EnemyStateMachine::RegisterStates(EnemyAIContext* newContext)
{
    mStates.clear();

	mStates.emplace(EnemyStateType::Patrol, std::make_unique<PatrolState>(newContext));

    mStates.emplace(EnemyStateType::Idle, std::make_unique<IdleState>(newContext));

    mStates.emplace(EnemyStateType::Chase,std::make_unique<ChaseState>(newContext));

    mStates.emplace(EnemyStateType::Investigate, std::make_unique<InvestigateState>(newContext));

    mStates.emplace(EnemyStateType::Search,std::make_unique<SearchState>(newContext));

    mStates.emplace(EnemyStateType::Alert, std::make_unique<AlertState>(newContext));
	mStates.emplace(EnemyStateType::Attack, std::make_unique<AttackState>(newContext));

}
