#include "EnemyStateMachine.h"
#include "StateChase.h"
#include "StateIdle.h"
#include "StateInvestigate.h"
#include "StateSearch.h"
#include "StatePatrol.h"
#include "StateAlert.h"
#include "StateAttack.h"
#include "StateCook.h"
#include "StateTouched.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"

const char* EnemyStateTypeToString(EnemyStateType stateType)
{
	switch (stateType)
	{
		case EnemyStateType::Patrol:
			return "Patrol";
		case EnemyStateType::Idle:
			return "Idle";
		case EnemyStateType::Chase:
			return "Chase";
		case EnemyStateType::Investigate:
			return "Investigate";
		case EnemyStateType::Search:
			return "Search";
		case EnemyStateType::Alert:
			return "Alert";
		case EnemyStateType::Attack:
			return "Attack";
		case EnemyStateType::Cook:
			return "Cook";
		case EnemyStateType::Touched:
			return "Touched";
	}
	return "Unknown";
}

void EnemyStateMachine::Init(EnemyAIContext* newContext, EnemyStateType initialState)
{
	mContext = newContext;
	RegisterStates(newContext);
    // RegisterStatesで以前のステートは作り直されて破棄済みなので、それを指したまま終了処理を呼ばないよう外す。
    mCurrentState = nullptr;
    ChangeState(initialState);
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
	mStates.emplace(EnemyStateType::Chase, std::make_unique<StateChase>(newContext));
	mStates.emplace(EnemyStateType::Investigate, std::make_unique<StateInvestigate>(newContext));
	mStates.emplace(EnemyStateType::Search, std::make_unique<StateSearch>(newContext));
	mStates.emplace(EnemyStateType::Alert, std::make_unique<StateAlert>(newContext));
	mStates.emplace(EnemyStateType::Attack, std::make_unique<StateAttack>(newContext));
	mStates.emplace(EnemyStateType::Cook, std::make_unique<StateCook>(newContext));
	mStates.emplace(EnemyStateType::Touched, std::make_unique<StateTouched>(newContext));

}


void EnemyStateMachine::Update(float deltaTime)
{
	if (!mCurrentState)
	{
		return;
	}

	// 割り込みで遷移したフレームは、遷移先の更新を行わない。
	// 遷移先のEnterStateは、割り込みの原因になったこのフレームの知覚（聞こえた位置や接触の方向）を読んで動き始める。
	// 続けて更新すると、同じ知覚を「新しく起きたもの」としてもう一度処理してしまう。
	if (TryInterrupt())
	{
		return;
	}

	mCurrentState->UpdateState(deltaTime);
}

bool EnemyStateMachine::TryInterrupt()
{
	const EnemyAIBlackBoard* blackboard = mContext ? mContext->enemyAIBlackBoard : nullptr;
	if (!blackboard)
	{
		return false;
	}

	struct InterruptRule
	{
		EnemyInterrupt interrupt;	//割り込みの種類
		bool isRaised;				//このフレームに起きているか
		EnemyStateType nextState;	//受け付けられた場合の遷移先
	};

	// 上にあるものほど優先する。
	// 発見は最も緊急なので最優先とする。
	// 接触を物音より先に見るのは、体に当たった瓶の割れる音を足元の物音として調べに行かせないため。
	const InterruptRule rules[] =
	{
		{ EnemyInterrupt::PlayerDetected, blackboard->IsPlayerDetected(), EnemyStateType::Chase },
		{ EnemyInterrupt::Touched, blackboard->mWasTouched, EnemyStateType::Touched },
		{ EnemyInterrupt::HeardSound, blackboard->mHeardSound, EnemyStateType::Investigate },
	};

	for (const InterruptRule& rule : rules)
	{
		// 現在のステートが受け付けない割り込みは見送り、より優先度の低い割り込みを受け付けるかを続けて調べる。
		// 例えば調査中は物音を自分で扱うため受け付けないが、接触には反応する。
		if (!rule.isRaised || !mCurrentState->AcceptsInterrupt(rule.interrupt))
		{
			continue;
		}

		ChangeState(rule.nextState);
		return true;
	}

	return false;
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

