#pragma once
#include "EnemyStateMachine.h"
#include "EnemyAIBlackBoard.h"


/**
 * @brief 各ステートが必要とするオブジェクトへの参照をまとめた構造体
 */
struct  EnemyAIContext
{
	EnemyStateMachine* stateMachine = nullptr;
	EnemyAIBlackBoard* enemyAIBlackBoard = nullptr;
};

