#pragma once
class EnemyStateMachine;
class EnemyAIBlackBoard;
class EnemyMover;
class EnemyVision;
class EnemyHearing;
class EnemyTouch;
class PatrolRouteComponent;
class EnemyAttack;
class EnemyAreaAwareness;
/**
 * @brief 各ステートが必要とするオブジェクトへの参照をまとめた構造体
 */
struct  EnemyAIContext
{
	EnemyStateMachine* stateMachine = nullptr;
	EnemyAIBlackBoard* enemyAIBlackBoard = nullptr;
	EnemyMover* enemyMover = nullptr;
	EnemyVision* enemyVision = nullptr;
	EnemyHearing* enemyHearing = nullptr;
	EnemyTouch* enemyTouch = nullptr;
	PatrolRouteComponent* patrolRoute = nullptr;	//巡回する地点の順番。付いていない敵は巡回できず待機する
	EnemyAttack* enemyAttack = nullptr;
	EnemyAreaAwareness* areaAwareness = nullptr;	//見失ったプレイヤーの居場所の推測。付いていない敵は、最後に見た位置だけを探す

	/**
	 * @brief 移動を伴うステートの更新に必要な参照がそろっているか調べる
	 * @return 感知情報・移動・状態遷移のすべてを利用できる場合はtrue
	 */
	bool CanUpdateMovingState() const
	{
		return enemyAIBlackBoard && enemyMover && stateMachine;
	}
};

