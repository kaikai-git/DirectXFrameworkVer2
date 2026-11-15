#pragma once
class EnemyStateMachine;
class EnemyAIBlackBoard;
class EnemyMover;
class EnemyVision;
class EnemyHearing;
class EnemyTouch;
class EnemyAttack;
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
	EnemyAttack* enemyAttack = nullptr;

	/**
	 * @brief 移動を伴うステートの更新に必要な参照がそろっているか調べる
	 * @return 感知情報・移動・状態遷移のすべてを利用できる場合はtrue
	 */
	bool CanUpdateMovingState() const
	{
		return enemyAIBlackBoard && enemyMover && stateMachine;
	}
};

