#include "EnemyAIController.h"
#include "Physics/MathUtility.h"
#include "GameObject.h"
#include "EnemyMover.h"
#include "EnemyVision.h"
#include "EnemyHearing.h"
#include "EnemyAttack.h"
#include "EnemyAreaAwareness.h"
#include "EnemyTouch.h"
#include "PatrolRouteComponent.h"
#include "Transform.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
#include "System/Debug/EnemyBehaviorDebugSettings.h"
#include "System/Debug/EnemyViewDebugSettings.h"
#include <cstdio>
#include <imgui.h>
#include <iterator>
/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAIController::EnemyAIController(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// Play中に敵へ気付かれないまま確認作業を続けるためのデバッグ用スイッチ。
	// 値はこのComponentではなくEnemyPerceptionDebugSettingsのstaticに持たせてJSONへ保存しない。
	// Stopやリトライでシーンが作り直されても効き続け、かつ無効化したままの状態がシーンデータに残らないようにするため。
	// 切り替えの効果を直下のCan See Player / Heard Soundで確かめられるよう、確認専用値より先に登録する。
	RegisterCustomProperty(PropertyFlags::Debug, []
		{
			bool isPlayerVisionBlocked = EnemyPerceptionDebugSettings::IsPlayerVisionBlocked();
			if (ImGui::Checkbox("Block Player Vision", &isPlayerVisionBlocked))
			{
				EnemyPerceptionDebugSettings::SetPlayerVisionBlocked(isPlayerVisionBlocked);
			}
			ImGui::SetItemTooltip("The enemy cannot find the player by sight.");

			bool isHearingMuted = EnemyPerceptionDebugSettings::IsHearingMuted();
			if (ImGui::Checkbox("Mute Enemy Hearing", &isHearingMuted))
			{
				EnemyPerceptionDebugSettings::SetHearingMuted(isHearingMuted);
			}
			ImGui::SetItemTooltip("The enemy ignores every sound, including the clock chime.");

			// Block Player Visionはプレイヤーの発見（EnemyAreaAwarenessで存在確率をプレイヤーの位置へ集める処理を含む）だけを止め、
			// 周りの場所の確認（未確認度を0に戻し、見えた場所の存在確率を消す処理）は続ける。
			// 場所の確認だけを止めたい場合のために、別のスイッチにする。
			bool isAreaObservationBlocked = EnemyPerceptionDebugSettings::IsAreaObservationBlocked();
			if (ImGui::Checkbox("Block Area Observation", &isAreaObservationBlocked))
			{
				EnemyPerceptionDebugSettings::SetAreaObservationBlocked(isAreaObservationBlocked);
			}
			ImGui::SetItemTooltip("The enemy stops checking places by sight, so every place keeps becoming unseen and no place is ruled out from the player's presence.");
		});

	// プレイヤーがこの敵からどう見えているかを、GameViewで操作しながらSceneViewで確かめるための切り替え。
	// 視点にする敵は知覚の無効化と同じ理由でEnemyViewDebugSettingsのstaticに持たせ、Stopやリトライをまたいで維持する。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const bool isViewTarget = EnemyViewDebugSettings::IsTarget(mOwner->GetUUID());
			if (ImGui::Button(isViewTarget ? "Exit Enemy View" : "View From This Enemy"))
			{
				if (isViewTarget)
				{
					EnemyViewDebugSettings::Clear();
				}
				else
				{
					EnemyViewDebugSettings::SetTarget(mOwner->GetUUID());
				}
			}
			ImGui::SetItemTooltip("Shows the Scene view from this enemy's eyes. The screen's left and right edges match View Angle.");
		});

	// 調理や巡回の流れを、きっかけや移動を待たずに短時間で確かめるためのデバッグ用操作。
	// 行動速度と調理の省略は知覚の無効化と同じ理由で、EnemyBehaviorDebugSettingsのstaticに持たせてJSONへ保存しない。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			float timeScale = EnemyBehaviorDebugSettings::GetTimeScale();
			if (ImGui::SliderFloat("Enemy Time Scale", &timeScale, 0.0f, GameObject::MaxTimeScale, "x%.2f"))
			{
				EnemyBehaviorDebugSettings::SetTimeScale(timeScale);
			}
			ImGui::SetItemTooltip("Multiplies the enemy's movement, animation and AI timers. 0 freezes it. Ctrl+Click to type a value.");

			// スライダーでは1倍ちょうどへ戻しにくいため、よく使う倍率をボタンで選べるようにする。
			constexpr float TimeScalePresets[] = { 0.5f, 1.0f, 2.0f, 5.0f, 10.0f };
			for (std::size_t index = 0; index < std::size(TimeScalePresets); ++index)
			{
				if (index > 0)
				{
					ImGui::SameLine();
				}
				char label[16];
				std::snprintf(label, sizeof(label), "x%g", TimeScalePresets[index]);
				if (ImGui::SmallButton(label))
				{
					EnemyBehaviorDebugSettings::SetTimeScale(TimeScalePresets[index]);
				}
			}

			bool isCookingSkipped = EnemyBehaviorDebugSettings::IsCookingSkipped();
			if (ImGui::Checkbox("Skip Cooking On Play", &isCookingSkipped))
			{
				EnemyBehaviorDebugSettings::SetCookingSkipped(isCookingSkipped);
			}
			ImGui::SetItemTooltip("Even with Start Cooking on, the enemy begins by patrolling when Play starts.");

			// ステートはPlay開始時に作られるため、Edit中は切り替える対象が無い。
			ImGui::BeginDisabled(!mOwner->IsRuntimeStarted());
			if (ImGui::Button("Start Patrol Now"))
			{
				ForcePatrol();
			}
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("Switches the enemy to Patrol and clears its suspicion. Available during Play.");
		});

	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("CanSeePlayer", "Can See Player", mEnemyAIBlackBoard.mCanSeePlayer, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterBoolProperty("HeardSound", "Heard Sound", mEnemyAIBlackBoard.mHeardSound, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterBoolProperty("WasTouched", "Was Touched", mEnemyAIBlackBoard.mWasTouched, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("TimeSincePlayerSeen", "Time Since Player Seen", mEnemyAIBlackBoard.mTimeSincePlayerSeen, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("TimeSinceSoundHeard", "Time Since Sound Heard", mEnemyAIBlackBoard.mTimeSinceSoundHeard, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterVector3Property("LastKnownPlayerPosition", "Last Known Player Position", mEnemyAIBlackBoard.mLastKnownPlayerPosition, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterVector3Property("LastHeardPosition", "Last Heard Position", mEnemyAIBlackBoard.mLastHeardPosition, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);

	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("SuspicionIncrease", "Suspicion Increase", mBaseSuspicionIncrease, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("SuspicionDecrease", "Suspicion Decrease", mSuspicionDecrease, 0.01f, 0.0f, 10.0f);
	RegisterFloatProperty("MinimumVisibility", "Minimum Visibility", mMinimumVisibility, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MinimumDistanceFactor", "Minimum Distance Factor", mMinimumDistanceFactor, 0.01f, 0.0f, 1.0f);
	RegisterBoolProperty("StartCooking", "Start Cooking", mStartCooking);

}

void EnemyAIController::StartRuntime()
{
	mEnemyAIContext.stateMachine = &mEnemyStateMachine;
	mEnemyAIContext.enemyAIBlackBoard = &mEnemyAIBlackBoard;
	mEnemyAIContext.enemyMover = mOwner->GetComponent<EnemyMover>();
	mEnemyAIContext.enemyVision = mOwner->GetComponent<EnemyVision>();
	mEnemyAIContext.enemyHearing = mOwner->GetComponent<EnemyHearing>();
	mEnemyAIContext.enemyTouch = mOwner->GetComponent<EnemyTouch>();
	mEnemyAIContext.patrolRoute = mOwner->GetComponent<PatrolRouteComponent>();
	mEnemyAIContext.enemyAttack = mOwner->GetComponent<EnemyAttack>();
	mEnemyAIContext.areaAwareness = mOwner->GetComponent<EnemyAreaAwareness>();

	// デバッグ用の行動速度を、AIだけでなく移動・アニメーション・攻撃など敵のComponent全体へまとめて掛ける。
	// AIのタイマーだけ速めると移動やアニメーションと食い違うため、GameObjectの時間倍率として渡す。
	mOwner->SetTimeScale(EnemyBehaviorDebugSettings::GetTimeScale());

	mEnemyAIBlackBoard.Init();
	// Start Cookingが有効ならキッチンに置かれた場所と向きのまま作業させ、無効なら従来どおり巡回から始める。
	// 調理中は古時計の鐘が鳴るまで巡回へ移らないため、巡回を確かめるときはデバッグ設定で調理を飛ばせるようにする。
	const bool isCookingAtStart = mStartCooking && !EnemyBehaviorDebugSettings::IsCookingSkipped();
	mEnemyStateMachine.Init(&mEnemyAIContext, isCookingAtStart ? EnemyStateType::Cook : EnemyStateType::Patrol);
}

void EnemyAIController::UpdateRuntime(float deltaTime)
{
	// Play中にInspectorで変えた行動速度を反映する。
	// GameObjectは更新を始める前に倍率を読むため、変更は次のフレームの更新から効く。
	mOwner->SetTimeScale(EnemyBehaviorDebugSettings::GetTimeScale());

	UpdatePerception(deltaTime);
	UpdateSuspicion(deltaTime);
	mEnemyStateMachine.Update(deltaTime);
}

void EnemyAIController::ForcePatrol()
{
	// ContextとステートはStartRuntimeで用意されるため、それより前は切り替える対象が無い。
	if (!mOwner->IsRuntimeStarted())
	{
		return;
	}

	// 疑念度や聞いた音が残っていると、巡回の最初の更新で追跡や調査へ戻ってしまい巡回を観察できない。
	// 知覚の蓄積を捨ててから切り替える。プレイヤーが視界に入っていれば、次の知覚の更新で改めて気付く。
	mEnemyAIBlackBoard.ResetPerception();
	mEnemyStateMachine.ChangeState(EnemyStateType::Patrol);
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
	EnemyAIBlackBoard& blackboard = mEnemyAIBlackBoard;

	if (blackboard.mCanSeePlayer)
	{
		const float illuminationFactor = std::clamp(blackboard.GetIllumination(), mMinimumVisibility, 1.0f);
		const float visibilityFactor = blackboard.GetVisibility();

		//プレイヤーの距離による疑念度上昇
		float distanceFactor = 1.0f;
		Transform* playerTransform = blackboard.mPlayer ? blackboard.mPlayer->GetComponent<Transform>() : nullptr;
		const float viewDistance = mEnemyAIContext.enemyVision ? mEnemyAIContext.enemyVision->GetViewDistance() : 0.0f;

		if (mTransform && playerTransform && viewDistance > MathUtility::ZeroEpsilon)
		{
			const DirectX::SimpleMath::Vector3 toPlayer = playerTransform->GetWorldPosition() - mTransform->GetWorldPosition();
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
 * @brief 視覚・聴覚・触覚Componentが取得した知覚情報をBlackboardへ集約する
 * @param deltaTime 前フレームからの経過時間
 */
void EnemyAIController::UpdatePerception(float deltaTime)
{
	EnemyVision* vision = mEnemyAIContext.enemyVision;
	EnemyHearing* hearing = mEnemyAIContext.enemyHearing;

	
	//視覚情報の更新
	// デバッグ設定で視覚を無効にしている間は、視覚Componentが無い場合と同じく「見えていない」として集約する。
	// 状態遷移・疑念度・アニメーションはすべてBlackboardを参照するため、ここで止めれば全ての反応が止まる。
	// EnemyVision自体は計算を続けさせ、視線RayやInspectorの値から本来なら見つかっていたかを確認できるようにする。
	const bool isVisionBlocked = EnemyPerceptionDebugSettings::IsPlayerVisionBlocked();
	if (vision && !isVisionBlocked)
	{
		mEnemyAIBlackBoard.mCanSeePlayer = vision->CanSeeTarget();
		mEnemyAIBlackBoard.SetIllumination(vision->GetTargetIllumination());
		mEnemyAIBlackBoard.SetVisibility(vision->GetTargetVisibility());

		if (mEnemyAIBlackBoard.mCanSeePlayer && mEnemyAIBlackBoard.mPlayer)
		{
			Transform* playerTransform = mEnemyAIBlackBoard.mPlayer->GetComponent<Transform>();

			if (playerTransform)
			{
				mEnemyAIBlackBoard.mLastKnownPlayerPosition = playerTransform->GetWorldPosition();
				mEnemyAIBlackBoard.mTimeSincePlayerSeen = 0.0f;
			}
		}
		else
		{
			mEnemyAIBlackBoard.mTimeSincePlayerSeen += deltaTime;
		}
	}
	else
	{
		mEnemyAIBlackBoard.mCanSeePlayer = false;
		mEnemyAIBlackBoard.SetIllumination(0.0f);
		mEnemyAIBlackBoard.SetVisibility(0.0f);

		mEnemyAIBlackBoard.mTimeSincePlayerSeen += deltaTime;
	}


	//聴覚情報の更新
	DirectX::SimpleMath::Vector3 heardPosition;
	SELabel heardLabel = SELabel::Max;
	//現在フレームで新しい音を聞いた場合だけtrueにする
	mEnemyAIBlackBoard.mHeardSound = false;
	if (hearing && hearing->ConsumeLastHeardSound(heardPosition, heardLabel))
	{
		mEnemyAIBlackBoard.mHeardSound = true;
		mEnemyAIBlackBoard.mLastHeardPosition = heardPosition;
		mEnemyAIBlackBoard.mLastHeardLabel = heardLabel;
		mEnemyAIBlackBoard.mTimeSinceSoundHeard = 0.0f;
	}
	else
	{
		mEnemyAIBlackBoard.mTimeSinceSoundHeard += deltaTime;
	}

	//触覚情報の更新
	EnemyTouch* touch = mEnemyAIContext.enemyTouch;
	DirectX::SimpleMath::Vector3 touchDirection;
	DirectX::SimpleMath::Vector3 touchPosition;
	//聴覚と同じく、現在フレームで新しく物が当たった場合だけtrueにする
	mEnemyAIBlackBoard.mWasTouched = false;
	if (touch && touch->ConsumeLastTouch(touchDirection, touchPosition))
	{
		mEnemyAIBlackBoard.mWasTouched = true;
		mEnemyAIBlackBoard.mLastTouchDirection = touchDirection;
		mEnemyAIBlackBoard.mLastTouchPosition = touchPosition;
		mEnemyAIBlackBoard.mTimeSinceTouched = 0.0f;
	}
	else
	{
		mEnemyAIBlackBoard.mTimeSinceTouched += deltaTime;
	}
}

void EnemyAIController::DebugComponent()
{
	Component::DebugComponent();
	ImGui::Text("Player Illumination: %.3f", mEnemyAIBlackBoard.GetIllumination());
	ImGui::Text("Player Visibility: %.3f", mEnemyAIBlackBoard.GetVisibility());
	ImGui::Text("Suspicion: %.3f", mEnemyAIBlackBoard.GetSuspicion());
	ImGui::ProgressBar(mEnemyAIBlackBoard.GetSuspicion(), ImVec2(-1.0f, 0.0f), "Suspicion");


	const char* stateName = "Unknown";

	switch (mEnemyStateMachine.GetCurrentState())
	{
		case EnemyStateType::Patrol:
			stateName = "Patrol";
			break;

		case EnemyStateType::Idle:
			stateName = "Idle";
			break;

		case EnemyStateType::Chase:
			stateName = "Chase";
			break;

		case EnemyStateType::Investigate:
			stateName = "Investigate";
			break;

		case EnemyStateType::Search:
			stateName = "Search";
			break;

		case EnemyStateType::Alert:
			stateName = "Alert";
			break;
		case EnemyStateType::Attack:
			stateName = "Attack";
			break;
		case EnemyStateType::Cook:
			stateName = "Cook";
			break;
		case EnemyStateType::Touched:
			stateName = "Touched";
			break;
	}

	ImGui::Text("Current State: %s", stateName);
}
