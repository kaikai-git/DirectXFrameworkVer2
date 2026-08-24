#pragma once
class EnemyStateMachine;
class EnemyAIBlackBoard;
class EnemyMover;
class EnemyVision;
class EnemyHearing;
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
	EnemyAttack* enemyAttack = nullptr;

};

