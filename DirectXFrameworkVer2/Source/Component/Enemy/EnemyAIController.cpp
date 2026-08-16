#include "EnemyAIController.h"
#include "GameObject.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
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
 * todo後から音による疑念ド上昇も行うかも
 * @param deltaTime
 */
void EnemyAIController::UpdateSuspicion(float deltaTime)
{
	EnemyAIBlackBoard& blackboard = enemyAIBlackBoard;

	if (blackboard.canSeePlayer)
	{
		const float illuminationFactor = std::clamp(blackboard.GetIllumination(), mMinimumVisibility, 1.0f);

		const float increaseSpeed = mBaseSuspicionIncrease * illuminationFactor;

		const float suspicion =  blackboard.GetSuspicion() + increaseSpeed * deltaTime;
		blackboard.SetSuspicion(suspicion);
	}
	else
	{
		const float suspicion = blackboard.GetSuspicion() - mSuspicionDecrease * deltaTime;
		blackboard.SetSuspicion(suspicion);
	}

	blackboard.SetSuspicion(std::clamp(blackboard.GetSuspicion(), 0.0f, 1.0f));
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
	ImGui::Text("Suspicion: %.3f", enemyAIBlackBoard.GetSuspicion());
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
	}

	ImGui::Text("Current State: %s", stateName);
}

void EnemyAIController::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json EnemyAIController::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;

	return compJson;
}
