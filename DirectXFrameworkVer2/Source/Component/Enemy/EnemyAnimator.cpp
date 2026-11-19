#include "EnemyAnimator.h"
#include "EnemyAIController.h"
#include "EnemyMover.h"
#include "EnemyDoorHandler.h"
#include "FirstPersonCamera.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"
#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include "Physics/MathUtility.h"


/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAnimator::EnemyAnimator(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterStringProperty("IdleAnimation", "IdleAnimation", mIdleAnimationKey);
	RegisterStringProperty("WalkAnimation", "WalkAnimation", mWalkAnimationKey);
	RegisterStringProperty("RunAnimation", "RunAnimation", mRunAnimationKey);
	RegisterStringProperty("AttackAnimation", "AttackAnimation", mAttackAnimationKey);
	RegisterStringProperty("CookAnimation", "CookAnimation", mCookAnimationKey);
	RegisterStringProperty("DoorPushAnimation", "DoorPushAnimation", mDoorPushAnimationKey);
	RegisterStringProperty("DoorBurstAnimation", "DoorBurstAnimation", mDoorBurstAnimationKey);
	RegisterFloatProperty("DoorAnimationSpeed", "Door Animation Speed", mDoorAnimationSpeed, 0.05f, 0.0f, 5.0f);
	RegisterStringProperty("CurrentAnimation", "CurrentAnimation", mCurrentAnimationKey, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("CrossFadeSeconds", "Cross Fade Seconds", mCrossFadeSeconds, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("AttackCrossFadeSeconds", "Attack Cross Fade Seconds", mAttackCrossFadeSeconds, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("IdleAnimationSpeed", "Idle Animation Speed", mIdleAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("WalkAnimationSpeed", "Walk Animation Speed", mWalkAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("RunAnimationSpeed", "Run Animation Speed", mRunAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("AttackAnimationSpeed", "Attack Animation Speed", mAttackAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("CookAnimationSpeed", "Cook Animation Speed", mCookAnimationSpeed, 0.01f, 0.0f, 3.0f);

	RegisterStringProperty("NeckBone", "Neck Bone", mLookAtSettings.neckNodeName);
	RegisterStringProperty("HeadBone", "Head Bone", mLookAtSettings.headNodeName);
	RegisterFloatProperty("NeckLookShare", "Neck Look Share", mLookAtSettings.neckShare, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MaxLookYaw", "Max Look Yaw", mLookAtSettings.maxYawDegrees, 1.0f, 0.0f, 180.0f);
	RegisterFloatProperty("MaxLookPitch", "Max Look Pitch", mLookAtSettings.maxPitchDegrees, 1.0f, 0.0f, 89.0f);
	RegisterFloatProperty("LookBlendSpeed", "Look Blend Speed", mLookBlendSpeed, 0.1f, 0.0f, 30.0f);
	RegisterFloatProperty("LookFollowSpeed", "Look Follow Speed", mLookFollowSpeed, 0.1f, 0.0f, 30.0f);
	RegisterFloatProperty("SuspicionForFullLook", "Suspicion For Full Look", mSuspicionForFullLook, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("LookWeight", "Look Weight", mLookWeight, 0.01f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

/** @brief シーン読込中に全候補を準備し、最初の追跡・攻撃でもFBX読込を発生させない */
void EnemyAnimator::PreloadAnimations()
{
    auto& assets = AssetRegistry::GetInstance();
    for (const auto* key : { &mIdleAnimationKey, &mWalkAnimationKey, &mRunAnimationKey, &mAttackAnimationKey, &mCookAnimationKey,
        &mDoorPushAnimationKey, &mDoorBurstAnimationKey })
    {
        if (!key->empty()) ResourceManager::LoadAnimation(assets.GetModelPath(*key));
    }
}

void EnemyAnimator::LoadComponent(const nlohmann::json& compJson)
{
    Component::LoadComponent(compJson);
    PreloadAnimations();
}

void EnemyAnimator::StartEditor()
{
    // エディターで新規作成された敵も、Play開始前に既定の候補を準備する。
    PreloadAnimations();
}

void EnemyAnimator::StartRuntime()
{
    // JSONを経由しない生成にも対応する。準備済みなら参照を取得するだけで済む。
    PreloadAnimations();
	mEnemyAIController = mOwner->GetComponent<EnemyAIController>();
	mEnemyMover = mOwner->GetComponent<EnemyMover>();
	mEnemyDoorHandler = mOwner->GetComponent<EnemyDoorHandler>();
	mSkeletalMeshRenderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	UpdateAnimation();
}

void EnemyAnimator::UpdateRuntime(float deltaTime)
{
	UpdateAnimation();
	UpdateHeadLook(deltaTime);
}

/**
 * @brief AI状態と移動状況から再生するアニメーションを決定する
 */
void EnemyAnimator::UpdateAnimation()
{
	if (!mEnemyAIController || !mSkeletalMeshRenderer)
	{
		return;
	}

	std::string desiredAnimationKey = mIdleAnimationKey;
	float desiredSpeed = mIdleAnimationSpeed;
	const EnemyStateType state = mEnemyAIController->GetCurrentState();

	if (state == EnemyStateType::Chase)
	{
		desiredAnimationKey = mRunAnimationKey;
		desiredSpeed = mRunAnimationSpeed;
	}
	else if (state == EnemyStateType::Attack)
	{
		desiredAnimationKey = mAttackAnimationKey;
		desiredSpeed = mAttackAnimationSpeed;
	}
	else if (state == EnemyStateType::Patrol || state == EnemyStateType::Investigate || state == EnemyStateType::Search)
	{
		const bool isWalking = mEnemyMover && mEnemyMover->HasPath();
		desiredAnimationKey = isWalking ? mWalkAnimationKey : mIdleAnimationKey;
		desiredSpeed = isWalking ? mWalkAnimationSpeed : mIdleAnimationSpeed;
	}
	else if (state == EnemyStateType::Cook)
	{
		desiredAnimationKey = mCookAnimationKey;
		desiredSpeed = mCookAnimationSpeed;
	}

	// ドアを開け閉めしている間は経路を保ったまま立ち止まっているため、歩きではなくドアの動作を見せる。
	bool isDoorAnimation = false;
	if (mEnemyDoorHandler)
	{
		const EnemyDoorHandler::DoorAction doorAction = mEnemyDoorHandler->GetDoorAction();
		if (doorAction == EnemyDoorHandler::DoorAction::Opening)
		{
			desiredAnimationKey = mDoorPushAnimationKey;
			// 追跡中は勢いよく開けるため、体ごとぶつかるような動きにする。
			if (mEnemyDoorHandler->IsRushing())
			{
				desiredAnimationKey = mDoorBurstAnimationKey;
			}
			desiredSpeed = mDoorAnimationSpeed;
			isDoorAnimation = true;
		}
		// 閉めるアニメーションはまだ無いため、振り返って立ち止まる姿で閉める。
		else if (doorAction == EnemyDoorHandler::DoorAction::Closing)
		{
			desiredAnimationKey = mIdleAnimationKey;
			desiredSpeed = mIdleAnimationSpeed;
		}
	}

	if (desiredAnimationKey.empty())
	{
		return;
	}
	if (desiredAnimationKey == mCurrentAnimationKey)
	{
		// Inspectorで速度を調整したときに再生中のモーションへすぐ反映されるよう、切り替えが無くても毎フレーム設定し直す。
		mSkeletalMeshRenderer->SetAnimationSpeed(desiredSpeed);
		return;
	}

	// 振り下ろしと立て直しを一度だけ再生し、移動・待機へ戻ったらループを復元する。
	// 補間で消えていく側の再生方式は切り替え前のまま保たれるため、ここで先に変更してよい。
	// ドアを開ける動きも一度だけ再生し、開け終えて歩き出したらループに戻す。
	mSkeletalMeshRenderer->SetLoop(state != EnemyStateType::Attack && !isDoorAnimation);
	if (mCurrentAnimationKey.empty())
	{
		// 最初の1回は前のモーションが無く、読み込み直後の姿勢から補間すると不自然なため即座に切り替える。
		mSkeletalMeshRenderer->SetAnimation(desiredAnimationKey, desiredSpeed);
	}
	else
	{
		const float fadeSeconds = state == EnemyStateType::Attack ? mAttackCrossFadeSeconds : mCrossFadeSeconds;
		mSkeletalMeshRenderer->BlendToAnimation(desiredAnimationKey, fadeSeconds, desiredSpeed);
	}
	mSkeletalMeshRenderer->Play();
	mCurrentAnimationKey = desiredAnimationKey;
}

void EnemyAnimator::UpdateHeadLook(float deltaTime)
{
	if (!mSkeletalMeshRenderer)
	{
		return;
	}

	// 注目対象が無い間も、顔を戻し終えるまでは最後に見ていた位置を見たまま補間率だけを下げる。
	DirectX::SimpleMath::Vector3 targetPosition = mLookPosition;
	const float targetWeight = DecideLookTarget(targetPosition);

	// 顔を向け始める時点の見る位置は前回の注目対象のまま古いため、新しい注目対象へ直接合わせる。
	// 補間率は0から上がっていくので、見る位置を飛ばしても首の向きは滑らかに変わる。
	if (mLookWeight <= MathUtility::ZeroEpsilon)
	{
		mLookPosition = targetPosition;
	}
	else
	{
		// フレームレートによらず同じ時間で目標へ近づくよう、経過時間から補間係数を求める。
		const float followRate = MathUtility::CalculateFollowRate(mLookFollowSpeed, deltaTime);
		mLookPosition = DirectX::SimpleMath::Vector3::Lerp(mLookPosition, targetPosition, followRate);
	}

	const float blendRate = MathUtility::CalculateFollowRate(mLookBlendSpeed, deltaTime);
	mLookWeight += (targetWeight - mLookWeight) * blendRate;

	// 補間率がほぼ0の間は、首の姿勢を書き換えずアニメーションのまま描画させる。
	if (mLookWeight <= MathUtility::ZeroEpsilon)
	{
		return;
	}
	mSkeletalMeshRenderer->SetLookAt(mLookPosition, mLookWeight, mLookAtSettings);
}

float EnemyAnimator::DecideLookTarget(DirectX::SimpleMath::Vector3& targetPosition)
{
	if (!mEnemyAIController)
	{
		return 0.0f;
	}

	const EnemyAIBlackBoard& blackboard = mEnemyAIController->GetBlackBoard();
	const EnemyStateType state = mEnemyAIController->GetCurrentState();
	DirectX::SimpleMath::Vector3 playerEyePosition;
	const bool hasPlayer = TryGetPlayerEyePosition(blackboard, playerEyePosition);

	// 追跡・攻撃・警戒中はプレイヤーを狙っているので、物陰で一瞬視線が切れても顔を向け続ける。
	if (hasPlayer &&
		(state == EnemyStateType::Chase || state == EnemyStateType::Attack || state == EnemyStateType::Alert))
	{
		targetPosition = playerEyePosition;
		return 1.0f;
	}

	// 調理などの途中で姿が見えた場合は、疑念度が高まるほど顔を向け、気付かれかけていることをプレイヤーへ伝える。
	if (hasPlayer && blackboard.mCanSeePlayer)
	{
		targetPosition = playerEyePosition;
		// 0以下の設定値で割らないよう、その場合は見えた瞬間に完全に顔を向ける。
		return mSuspicionForFullLook > 0.0f
			? std::clamp(blackboard.GetSuspicion() / mSuspicionForFullLook, 0.0f, 1.0f)
			: 1.0f;
	}

	// 物音を調べに行く間は音のした位置を見て、何に反応して動いているのかを分かるようにする。
	if (state == EnemyStateType::Investigate)
	{
		targetPosition = blackboard.mLastHeardPosition;
		return 1.0f;
	}
	return 0.0f;
}

bool EnemyAnimator::TryGetHeadPose(DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Vector3& forward) const
{
	return mSkeletalMeshRenderer &&
		mSkeletalMeshRenderer->TryGetNodeWorldPose(mLookAtSettings.headNodeName, position, forward);
}

bool EnemyAnimator::TryGetPlayerEyePosition(const EnemyAIBlackBoard& blackboard, DirectX::SimpleMath::Vector3& eyePosition)
{
	GameObject* player = blackboard.mPlayer;
	Transform* playerTransform = player ? player->GetComponent<Transform>() : nullptr;
	if (!playerTransform)
	{
		return false;
	}

	// 子の一覧は値で返り毎回確保されるため、プレイヤーが替わったときだけ一人称カメラを探す。
	if (player != mEyeSearchedPlayer)
	{
		mEyeSearchedPlayer = player;
		mPlayerEyeTransform = nullptr;
		if (FirstPersonCamera* camera = player->GetComponentInChildren<FirstPersonCamera>())
		{
			mPlayerEyeTransform = camera->GetOwner()->GetComponent<Transform>();
		}
	}

	// しゃがみでカメラの高さが変わっても目を見続けられるよう、足元ではなく一人称カメラの位置を使う。
	eyePosition = mPlayerEyeTransform ? mPlayerEyeTransform->GetWorldPosition() : playerTransform->GetWorldPosition();
	return true;
}
