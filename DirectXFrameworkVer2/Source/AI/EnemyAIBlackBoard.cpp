#include "EnemyAIBlackBoard.h"
#include "SceneManager.h"
#include <iostream>

EnemyAIBlackBoard::EnemyAIBlackBoard()
{
}

void EnemyAIBlackBoard::Init()
{
	auto* currentScene = SceneManager::GetInstance().GetCurrentScene();
	mPlayer = currentScene ? currentScene->FindGameObjectWithTag(Tag::Player) : nullptr;
	if (!mPlayer)
	{
		std::cerr << "EnemyAIBlackBoard: Player with Tag::PLAYER was not found." << std::endl;
	}
	ResetPerception();
}

void EnemyAIBlackBoard::ResetPerception()
{
	mCanSeePlayer = false;
	mHeardSound = false;
	mWasTouched = false;
	mSuspicion = 0.0f;
	mPlayerIllumination = 0.0f;
	mPlayerVisibility = 0.0f;
	mLastKnownPlayerPosition = DirectX::SimpleMath::Vector3::Zero;
	mLastHeardPosition = DirectX::SimpleMath::Vector3::Zero;
	mLastHeardLabel = SELabel::Max;
	mTimeSincePlayerSeen = 0.0f;
	mTimeSinceSoundHeard = 0.0f;
	mLastTouchDirection = DirectX::SimpleMath::Vector3::Zero;
	mLastTouchPosition = DirectX::SimpleMath::Vector3::Zero;
	mTimeSinceTouched = 0.0f;
}
