#pragma once
#include "Component.h"
#include "AI/EnemyStateMachine.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"

/**
 * @brief 敵AI全体の起動・更新を担当し、
 * Blackboard・Context・StateMachine・各種Componentを接続する司令塔となるComponent
 */
class EnemyAIController :public Component
{
	DECLARE_COMPONENT(EnemyAIController)

private:
	EnemyStateMachine mEnemyStateMachine;
	EnemyAIBlackBoard mEnemyAIBlackBoard;
	EnemyAIContext mEnemyAIContext;

	/**
	 * @brief 視覚・聴覚・触覚の結果と最後に知覚した位置をBlackboardへ記録する
	 * @param deltaTime 前フレームからの経過時間（秒）
	 */
	void UpdatePerception(float deltaTime);
	bool mStartCooking = false; //Play開始時に巡回ではなく、置かれた場所で調理を始めるか
public:
	EnemyAIController(GameObject* owner, int updateOrder = 40);
	void StartRuntime()override;
	void UpdateRuntime()override;
	void UpdateUnscaled() override;

	/**
	 * @brief デバッグ用に、現在のステートに関係なく巡回ステートへ切り替える
	 *
	 * 調理中のように、古時計の鐘などのきっかけが無いと巡回へ移らない状態から、巡回の動きをすぐに確かめるために使う。
	 * 最後に見た位置や聞いた音などの記憶を消し、何にも気付いていない状態から巡回を始めさせる。
	 * Play開始前は切り替えるステートが無いため何もしない。
	 */
	void ForcePatrol();

	EnemyStateType GetCurrentState() const { return mEnemyStateMachine.GetCurrentState(); }
	const EnemyAIBlackBoard& GetBlackBoard() const { return mEnemyAIBlackBoard; }

	void DebugComponent()override;

};
