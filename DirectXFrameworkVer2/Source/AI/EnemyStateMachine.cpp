#include "EnemyStateMachine.h"
#include "StateChase.h"
#include "StateIdle.h"
#include "StateInvestigate.h"
#include "StateSearch.h"
#include "StatePatrol.h"
#include "StateAttack.h"
#include "StateCook.h"
#include "StateTouched.h"
#include "StateGrab.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyAttack.h"
#include "GameObject.h"
#include "Player/PlayerCapture.h"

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
	mStates.emplace(EnemyStateType::Attack, std::make_unique<StateAttack>(newContext));
	mStates.emplace(EnemyStateType::Cook, std::make_unique<StateCook>(newContext));
	mStates.emplace(EnemyStateType::Touched, std::make_unique<StateTouched>(newContext));
	mStates.emplace(EnemyStateType::Grab, std::make_unique<StateGrab>(newContext));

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

/**
 * @details
 * - Blackboard がなければ割り込みを行わずに終了する
 * - 視認中のプレイヤーに接触して掴めるか調べる
 * - 掴み、追跡、物が当たった反応、物音の調査の順に、現在のステートが受け付けた最初の割り込みで遷移する
 */
bool EnemyStateMachine::TryInterrupt()
{
	const EnemyAIBlackBoard* blackboard = mContext ? mContext->enemyAIBlackBoard : nullptr;
	if (!blackboard)
	{
		return false;
	}

	/** @brief 割り込み先を選ぶため、知覚の種類と判定結果、遷移先をまとめる */
	struct InterruptRule
	{
		EnemyInterrupt interrupt;	//割り込みの種類
		bool isRaised;				//このフレームに起きているか
		EnemyStateType nextState;	//受け付けられた場合の遷移先
	};

	GameObject* player = blackboard->mPlayer;
	const EnemyAttack* attack = mContext->enemyAttack;
	bool canGrabPlayer = false;
	if (blackboard->mCanSeePlayer && player && mContext->enemyMover && attack && attack->IsEnabled())
	{
		// 掴みからは他の行動に戻らないため、プレイヤーが掴みを受け付けるか遷移前に確認する。
		const PlayerCapture* capture = player->GetComponent<PlayerCapture>();
		canGrabPlayer = capture && capture->IsEnabled() && attack->CheackCanGrabPlayer(*player);
	}

	// 発見時にすでに接触していれば、追跡を始めずにその場で掴む。
	// プレイヤーの視認は、同時に起きた物の接触や物音より優先する。
	// 接触を物音より先に見るのは、体に当たった瓶の割れる音を足元の物音として調べに行かせないため。
	const InterruptRule rules[] =
	{
		{ EnemyInterrupt::PlayerContact, canGrabPlayer, EnemyStateType::Grab },
		{ EnemyInterrupt::PlayerDetected, blackboard->mCanSeePlayer, EnemyStateType::Chase },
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

