#include "EnemyStateMachine.h"
#include "StateChase.h"
#include "StateIdle.h"
#include "StateInvestigate.h"
#include "StateSearch.h"
#include "StatePatrol.h"
#include "StateAlert.h"
#include "StateAttack.h"
#include "StateCook.h"

void EnemyStateMachine::Init(EnemyAIContext* newContext, EnemyStateType initialState)
{
	RegisterStates(newContext);
    // RegisterStatesで以前のステートは作り直されて破棄済みなので、それを指したまま終了処理を呼ばないよう外す。
    mCurrentState = nullptr;
    ChangeState(initialState);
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

	mStates.emplace(EnemyStateType::Patrol, std::make_unique<StatePatrol>(newContext));

    mStates.emplace(EnemyStateType::Idle, std::make_unique<StateIdle>(newContext));

    mStates.emplace(EnemyStateType::Chase,std::make_unique<StateChase>(newContext));

    mStates.emplace(EnemyStateType::Investigate, std::make_unique<StateInvestigate>(newContext));

    mStates.emplace(EnemyStateType::Search,std::make_unique<StateSearch>(newContext));

    mStates.emplace(EnemyStateType::Alert, std::make_unique<StateAlert>(newContext));
	mStates.emplace(EnemyStateType::Attack, std::make_unique<StateAttack>(newContext));
	mStates.emplace(EnemyStateType::Cook, std::make_unique<StateCook>(newContext));

}
