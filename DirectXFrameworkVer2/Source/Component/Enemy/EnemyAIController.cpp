#include "EnemyAIController.h"
#include "GameObject.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
#include "EnemyAttack.h"
#include "Transform.h"
EnemyAIController::EnemyAIController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyAIController";

}

void EnemyAIController::Start()
{
	enemyAIContext.stateMachine = &enemyStateMachine;
	enemyAIContext.enemyAIBlackBoard = &enemyAIBlackBoard;
	enemyAIContext.enemyMover = mOwner->GetComponent<EnemyMover>();
	enemyAIContext.enemyVision = mOwner->GetComponent<EnemyVision>();
	enemyAIContext.enemyHearing = mOwner->GetComponent<EnemyHearing>();
	enemyAIContext.enemyAttack = mOwner->GetComponent<EnemyAttack>();

	enemyAIBlackBoard.Init();
	enemyStateMachine.Init(&enemyAIContext);
}

void EnemyAIController::Update(float deltaTime)
{
	UpdatePerception(deltaTime);
	UpdateSuspicion(deltaTime);
	enemyStateMachine.Update(deltaTime);
}

/**
 * @brief 疑念度の計算
 *プレイヤーがどれくらいライトから照らされているか、
 * プレイヤーからの距離に応じて,疑念度上昇速度変動
 * todo後から音による疑念ド上昇も行うかも
 * @param deltaTime
 */
void EnemyAIController::UpdateSuspicion(float deltaTime)
{
	EnemyAIBlackBoard& blackboard = enemyAIBlackBoard;

	if (blackboard.canSeePlayer)
	{
		const float illuminationFactor = std::clamp(blackboard.GetIllumination(), mMinimumVisibility, 1.0f);
		const float visibilityFactor = blackboard.GetVisibility();

		//プレイヤーの距離による疑念度上昇
		float distanceFactor = 1.0f;
		Transform* enemyTransform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
		Transform* playerTransform = blackboard.player ? blackboard.player->GetComponent<Transform>() : nullptr;
		const float viewDistance = enemyAIContext.enemyVision ? enemyAIContext.enemyVision->GetViewDistance() : 0.0f;

		if (enemyTransform && playerTransform && viewDistance > 0.0001f)
		{
			const DirectX::SimpleMath::Vector3 toPlayer = playerTransform->GetWorldPosition() - enemyTransform->GetWorldPosition();
			const float normalizedDistance = std::clamp(toPlayer.Length() / viewDistance, 0.0f, 1.0f);

			//近距離で1、視界の最遠部でmMinimumDistanceFactorになる
			distanceFactor = 1.0f - normalizedDistance * (1.0f - mMinimumDistanceFactor);
		}

		const float increaseSpeed = mBaseSuspicionIncrease * illuminationFactor * distanceFactor * visibilityFactor;

		const float suspicion = blackboard.GetSuspicion() + increaseSpeed * deltaTime;
		blackboard.SetSuspicion(suspicion);
	}
	else
	{
		const float suspicion = blackboard.GetSuspicion() - mSuspicionDecrease * deltaTime;
		blackboard.SetSuspicion(suspicion);
	}

}

/**
 * @brief 視覚・聴覚Componentが取得した知覚情報をBlackboardへ集約する
 * @param deltaTime 前フレームからの経過時間
 */
void EnemyAIController::UpdatePerception(float deltaTime)
{
	EnemyVision* vision = enemyAIContext.enemyVision;
	EnemyHearing* hearing = enemyAIContext.enemyHearing;

	
	//視覚情報の更新
	if (vision)
	{
		enemyAIBlackBoard.canSeePlayer = vision->CanSeeTarget();
		enemyAIBlackBoard.SetIllumination(vision->GetTargetIllumination());
		enemyAIBlackBoard.SetVisibility(vision->GetTargetVisibility());

		if (enemyAIBlackBoard.canSeePlayer && enemyAIBlackBoard.player)
		{
			Transform* playerTransform = enemyAIBlackBoard.player->GetComponent<Transform>();

			if (playerTransform)
			{
				enemyAIBlackBoard.lastKnownPlayerPosition = playerTransform->GetWorldPosition();
				enemyAIBlackBoard.timeSincePlayerSeen = 0.0f;
			}
		}
		else
		{
			enemyAIBlackBoard.timeSincePlayerSeen += deltaTime;
		}
	}
	else
	{
		enemyAIBlackBoard.canSeePlayer = false;
		enemyAIBlackBoard.SetIllumination(0.0f);
		enemyAIBlackBoard.SetVisibility(0.0f);

		enemyAIBlackBoard.timeSincePlayerSeen += deltaTime;
	}


	//聴覚情報の更新
	DirectX::SimpleMath::Vector3 heardPosition;
	//現在フレームで新しい音を聞いた場合だけtrueにする
	enemyAIBlackBoard.heardSound = false;
	if (hearing && hearing->ConsumeLastHeardPosition(heardPosition))
	{
		enemyAIBlackBoard.heardSound = true;
		enemyAIBlackBoard.lastHeardPosition = heardPosition;
		enemyAIBlackBoard.timeSinceSoundHeard = 0.0f;
	}
	else
	{
		enemyAIBlackBoard.timeSinceSoundHeard += deltaTime;
	}
}

void EnemyAIController::DebugComponent()
{
	ImGui::Text("Can See Player: %s",
		enemyAIBlackBoard.canSeePlayer ? "true" : "false");
	ImGui::Text("Heard Sound: %s",
		enemyAIBlackBoard.heardSound ? "true" : "false");
	ImGui::Text("Player Illumination: %.3f", enemyAIBlackBoard.GetIllumination());
	ImGui::Text("Player Visibility: %.3f", enemyAIBlackBoard.GetVisibility());
	ImGui::Text("Suspicion: %.3f", enemyAIBlackBoard.GetSuspicion());
	ImGui::ProgressBar(enemyAIBlackBoard.GetSuspicion(), ImVec2(-1.0f, 0.0f), "Suspicion");
	ImGui::DragFloat("Suspicion Increase", &mBaseSuspicionIncrease, 0.01f, 0.0f, 10.0f);
	ImGui::DragFloat("Suspicion Decrease", &mSuspicionDecrease, 0.01f, 0.0f, 10.0f);
	ImGui::SliderFloat("Minimum Visibility", &mMinimumVisibility, 0.0f, 1.0f);
	ImGui::SliderFloat("Minimum Distance Factor", &mMinimumDistanceFactor, 0.0f, 1.0f);
	ImGui::Text("Time Since Player Seen: %.2f",
		enemyAIBlackBoard.timeSincePlayerSeen);
	ImGui::Text("Time Since Sound Heard: %.2f",
		enemyAIBlackBoard.timeSinceSoundHeard);

	ImGui::Text("Last Known Player Position: %.2f, %.2f, %.2f",
		enemyAIBlackBoard.lastKnownPlayerPosition.x,
		enemyAIBlackBoard.lastKnownPlayerPosition.y,
		enemyAIBlackBoard.lastKnownPlayerPosition.z);

	ImGui::Text("Last Heard Position: %.2f, %.2f, %.2f",
		enemyAIBlackBoard.lastHeardPosition.x,
		enemyAIBlackBoard.lastHeardPosition.y,
		enemyAIBlackBoard.lastHeardPosition.z);


	const char* stateName = "Unknown";

	switch (enemyStateMachine.GetCurrentState())
	{
		case EnemyStateType::PATROL:
			stateName = "Patrol";
			break;

		case EnemyStateType::IDLE:
			stateName = "Idle";
			break;

		case EnemyStateType::CHASE:
			stateName = "Chase";
			break;

		case EnemyStateType::INVESTIGATE:
			stateName = "Investigate";
			break;

		case EnemyStateType::SEARCH:
			stateName = "Search";
			break;

		case EnemyStateType::ALERT:
			stateName = "Alert";
			break;
		case EnemyStateType::ATTACK:
			stateName = "Attack";
			break;
	}

	ImGui::Text("Current State: %s", stateName);
}

void EnemyAIController::LoadComponent(const nlohmann::json& compJson)
{
	mBaseSuspicionIncrease = compJson.value("SuspicionIncrease", mBaseSuspicionIncrease);
	mSuspicionDecrease = compJson.value("SuspicionDecrease", mSuspicionDecrease);
	mMinimumVisibility = compJson.value("MinimumVisibility", mMinimumVisibility);
	mMinimumDistanceFactor = compJson.value("MinimumDistanceFactor", mMinimumDistanceFactor);

	mBaseSuspicionIncrease = (std::max)(mBaseSuspicionIncrease, 0.0f);
	mSuspicionDecrease = (std::max)(mSuspicionDecrease, 0.0f);
	mMinimumVisibility = std::clamp(mMinimumVisibility, 0.0f, 1.0f);
	mMinimumDistanceFactor = std::clamp(mMinimumDistanceFactor, 0.0f, 1.0f);
}

nlohmann::json EnemyAIController::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["SuspicionIncrease"] = mBaseSuspicionIncrease;
	compJson["SuspicionDecrease"] = mSuspicionDecrease;
	compJson["MinimumVisibility"] = mMinimumVisibility;
	compJson["MinimumDistanceFactor"] = mMinimumDistanceFactor;

	return compJson;
}
