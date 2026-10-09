#include "EnemyAIBlackBoard.h"
#include "SceneManager.h"
#include <iostream>

EnemyAIBlackBoard::EnemyAIBlackBoard()
{
}

void EnemyAIBlackBoard::Init()
{
	auto* currentScene = SceneManager::GetInstance().GetCurrentScene();
	player = currentScene ? currentScene->FindGameObjectWithTag(Tag::PLAYER) : nullptr;
	if (!player)
	{
		std::cerr << "EnemyAIBlackBoard: Player with Tag::PLAYER was not found." << std::endl;
	}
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
