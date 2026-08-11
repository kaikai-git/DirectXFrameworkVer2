#include "EnemyAIBlackBoard.h"
#include "SceneManager.h"

EnemyAIBlackBoard::EnemyAIBlackBoard()
{
}

void EnemyAIBlackBoard::Init()
{
	player = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");
}
