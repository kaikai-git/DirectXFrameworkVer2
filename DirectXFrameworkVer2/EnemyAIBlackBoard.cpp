#include "EnemyAIBlackBoard.h"
#include "SceneManager.h"

EnemyAIBlackBoard::EnemyAIBlackBoard()
{
}

void EnemyAIBlackBoard::Init()
{
	target = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");
}
