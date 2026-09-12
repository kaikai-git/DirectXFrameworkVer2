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
    ChangeState(initState);
}

void EnemyStateMachine::Update(float deltaTime)
{
	if (currentState)
	{
		currentState->UpdateState(deltaTime);
	}
}

/**
 * @brief 登録されているステートの中から次に遷移するステートを指定する
 *
 * @param nextStateType　遷移するステートのenum
 */
void EnemyStateMachine::ChangeState(EnemyStateType nextStateType)
{
    const auto iterator = states.find(nextStateType);

    //nextstateに対応するStateが登録されていなければ処理返す
    if (iterator == states.end())
    {
        return;
    }

    IEnemyState* nextState = iterator->second.get();

    //現在と同じステートの場合は処理しない
    if (currentState == nextState)
    {
        return;
    }

    currentStateType = nextStateType;
    //現在のステートの解除処理
    if (currentState)
    {
        currentState->ExitState();
    }

    currentState = nextState;
    currentState->EnterState();
}

/**
 * @brief 敵が遷移するステートを登録する
 *
 */
void EnemyStateMachine::RegisterStates(EnemyAIContext* newContext)
{
    states.clear();

	states.emplace(EnemyStateType::PATROL, std::make_unique<PatrolState>(newContext));

    states.emplace(EnemyStateType::IDLE, std::make_unique<IdleState>(newContext));

    states.emplace(EnemyStateType::CHASE,std::make_unique<ChaseState>(newContext));

    states.emplace(EnemyStateType::INVESTIGATE, std::make_unique<InvestigateState>(newContext));

    states.emplace(EnemyStateType::SEARCH,std::make_unique<SearchState>(newContext));

    states.emplace(EnemyStateType::ALERT, std::make_unique<AlertState>(newContext));
	states.emplace(EnemyStateType::ATTACK, std::make_unique<AttackState>(newContext));

}
