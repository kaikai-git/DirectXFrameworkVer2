#include "EnemyAIBlackBoard.h"
#include "SceneManager.h"

EnemyAIBlackBoard::EnemyAIBlackBoard()
{
}

void EnemyAIBlackBoard::Init()
{
	auto* currentScene = SceneManager::GetInstance().GetCurrentScene();
	player = currentScene ? currentScene->FindGameObject("Player") : nullptr;
	ResetPerception();
}

void EnemyAIBlackBoard::ResetPerception()
{
	canSeePlayer = false;
	heardSound = false;
	suspicion = 0.0f;
	playerIllumination = 0.0f;
	playerVisibility = 0.0f;
	lastKnownPlayerPosition = DirectX::SimpleMath::Vector3::Zero;
	lastHeardPosition = DirectX::SimpleMath::Vector3::Zero;
	timeSincePlayerSeen = 0.0f;
	timeSinceSoundHeard = 0.0f;
}
