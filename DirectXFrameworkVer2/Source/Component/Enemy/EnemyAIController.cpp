#include "EnemyAIController.h"
#include "GameObject.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
#include "EnemyAttack.h"
#include "Transform.h"
/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAIController::EnemyAIController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("CanSeePlayer", "Can See Player", enemyAIBlackBoard.canSeePlayer, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterBoolProperty("HeardSound", "Heard Sound", enemyAIBlackBoard.heardSound, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("TimeSincePlayerSeen", "Time Since Player Seen", enemyAIBlackBoard.timeSincePlayerSeen, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("TimeSinceSoundHeard", "Time Since Sound Heard", enemyAIBlackBoard.timeSinceSoundHeard, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterVector3Property("LastKnownPlayerPosition", "Last Known Player Position", enemyAIBlackBoard.lastKnownPlayerPosition, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterVector3Property("LastHeardPosition", "Last Heard Position", enemyAIBlackBoard.lastHeardPosition, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);

	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("SuspicionIncrease", "Suspicion Increase", mBaseSuspicionIncrease, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("SuspicionDecrease", "Suspicion Decrease", mSuspicionDecrease, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("MinimumVisibility", "Minimum Visibility", mMinimumVisibility, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MinimumDistanceFactor", "Minimum Distance Factor", mMinimumDistanceFactor, 0.01f, 0.0f, 1.0f);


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
	Component::DebugComponent();
	ImGui::Text("Player Illumination: %.3f", enemyAIBlackBoard.GetIllumination());
	ImGui::Text("Player Visibility: %.3f", enemyAIBlackBoard.GetVisibility());
	ImGui::Text("Suspicion: %.3f", enemyAIBlackBoard.GetSuspicion());
	ImGui::ProgressBar(enemyAIBlackBoard.GetSuspicion(), ImVec2(-1.0f, 0.0f), "Suspicion");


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
