#include "EnemyAnimator.h"
#include "System/GameLoop/GameTime.h"
#include "EnemyAIController.h"
#include "EnemyMover.h"
#include "EnemyPeekPlanner.h"
#include "FirstPersonCamera.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Asset/AssetPreloadUtility.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include "Physics/MathUtility.h"


/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @details
 * - 状態ごとのクリップ・再生速度・切り替え時間を登録する
 * - 頭を向ける骨と角度の範囲、注視対象への追従速度を登録する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAnimator::EnemyAnimator(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterStringProperty("IdleAnimation", "待機クリップ", mIdleAnimationKey);
	RegisterStringProperty("WalkAnimation", "歩きクリップ", mWalkAnimationKey);
	RegisterStringProperty("RunAnimation", "走りクリップ", mRunAnimationKey);
	RegisterStringProperty("AttackAnimation", "攻撃クリップ", mAttackAnimationKey);
	RegisterStringProperty("CookAnimation", "調理クリップ", mCookAnimationKey);
	RegisterStringProperty("CurrentAnimation", "再生中のクリップ", mCurrentAnimationKey, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("CrossFadeSeconds", "クロスフェード時間 (秒)", mCrossFadeSeconds, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("AttackCrossFadeSeconds", "攻撃へのクロスフェード時間 (秒)", mAttackCrossFadeSeconds, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("IdleAnimationSpeed", "待機の再生速度", mIdleAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("WalkAnimationSpeed", "歩きの再生速度", mWalkAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("RunAnimationSpeed", "走りの再生速度", mRunAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("AttackAnimationSpeed", "攻撃の再生速度", mAttackAnimationSpeed, 0.01f, 0.0f, 3.0f);
	RegisterFloatProperty("CookAnimationSpeed", "調理の再生速度", mCookAnimationSpeed, 0.01f, 0.0f, 3.0f);

	RegisterStringProperty("NeckBone", "首のボーン", mLookAtSettings.neckNodeName);
	RegisterStringProperty("HeadBone", "頭のボーン", mLookAtSettings.headNodeName);
	RegisterFloatProperty("NeckLookShare", "首の回転の分担", mLookAtSettings.neckShare, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MaxLookYaw", "最大ヨー角", mLookAtSettings.maxYawDegrees, 1.0f, 0.0f, 180.0f);
	RegisterFloatProperty("MaxLookPitch", "最大ピッチ角", mLookAtSettings.maxPitchDegrees, 1.0f, 0.0f, 89.0f);
	RegisterFloatProperty("LookBlendSpeed", "注視の切り替え速度", mLookBlendSpeed, 0.1f, 0.0f, 30.0f);
	RegisterFloatProperty("LookFollowSpeed", "注視位置の追従速度", mLookFollowSpeed, 0.1f, 0.0f, 30.0f);
	RegisterFloatProperty("SuspicionForFullLook", "完全に注視する疑念度", mSuspicionForFullLook, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("LookWeight", "注視の割合", mLookWeight, 0.01f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

/** @brief シーン読込中に全候補を準備し、最初の追跡・攻撃でもFBX読込を発生させない */
void EnemyAnimator::PreloadAnimations()
{
    AssetPreloadUtility::PreloadAnimations({ &mIdleAnimationKey, &mWalkAnimationKey, &mRunAnimationKey, &mAttackAnimationKey, &mCookAnimationKey });
}

/**
 * @details
 * - 保存されたクリップの登録名や再生速度などを復元する
 * - 復元した登録名でクリップをあらかじめ読み込む
 */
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

/**
 * @details
 * - 候補のクリップを準備し、AI・移動・描画・覗き込みの部品を取得する
 * - 敵の開始状態に合わせて最初の動作を選ぶ
 */
void EnemyAnimator::StartRuntime()
{
    // JSONを経由しない生成にも対応する。準備済みなら参照を取得するだけで済む。
    PreloadAnimations();
	mEnemyAIController = mOwner->GetComponent<EnemyAIController>();
	mEnemyMover = mOwner->GetComponent<EnemyMover>();
	mEnemyPeekPlanner = mOwner->GetComponent<EnemyPeekPlanner>();
	UpdateAnimation();
}

/**
 * @brief 攻撃の再生設定でクリップの時刻を進められるかを確かめる
 * @details
 * - 敵のアニメーション制御と、骨格を評価する Animator が有効かを調べる
 * - 共通の再生倍率と攻撃用の倍率がともに正で、積が有限の正の値かを返す
 */
bool EnemyAnimator::HasAttackPlaybackSpeed() const
{
	const auto* animator = mOwner->GetComponent<Animator>();
	if (!IsEnabled() || !animator || !animator->IsEnabled() || !animator->HasSkeleton()) return false;
	const float playbackSpeed = animator->GetPlaybackSpeed();
	const float speed = playbackSpeed * mAttackAnimationSpeed;
	return playbackSpeed > 0.0f && mAttackAnimationSpeed > 0.0f && std::isfinite(speed) && speed > 0.0f;
}

/**
 * @brief 追跡から攻撃へ移る前に、設定された速度とクリップで一振りを再生できるか調べる
 * @details
 * - 速度と登録名が有効なら攻撃クリップを読み、長さが有限で正かを確かめる
 * - 設定の不備が続く間は最初の一度だけ警告し、再生できるかを返す
 */
bool EnemyAnimator::CanPlayAttack()
{
	const auto clip = HasAttackPlaybackSpeed() && !mAttackAnimationKey.empty()
		? Animator::LoadAnimationClip(mAttackAnimationKey) : nullptr;
	const bool valid = clip && clip->IsValid() && std::isfinite(clip->GetDurationSeconds()) && clip->GetDurationSeconds() > 0;
	if (!valid && !mWarnedInvalidAttack) std::cerr << "Cannot play attack animation: " << mAttackAnimationKey << '\n';
	mWarnedInvalidAttack = !valid;
	return valid;
}

/**
 * @brief 同じクリップを続けて振る場合も、新しい一振りの先頭から再生する
 * @details
 * - 直前に評価した姿勢の番号を控え、前の振りと区別する
 * - ループを切り、攻撃用の速度と補間秒数で振り直す
 */
void EnemyAnimator::RestartAttackAnimation()
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!renderer) return;
	mSwingStartSerial = renderer->GetPoseRecord().serial;
	renderer->SetLoop(false);
	PlayAnimation(mAttackAnimationKey, mAttackAnimationSpeed, mAttackCrossFadeSeconds);
}

/**
 * @brief 攻撃中の停止や別クリップへの切り替えを次のAI更新で検出する
 * @details
 * - 攻撃の時刻を進められなければ false を返す
 * - 再生中のクリップの登録名が攻撃用の登録名と一致するかを返す
 */
bool EnemyAnimator::IsAttackPlaying() const
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!renderer || !HasAttackPlaybackSpeed()) return false;
	const auto* clip = renderer->GetPlayingClip();
	return clip && clip->key == mAttackAnimationKey;
}

/**
 * @brief 今回の振りで評価した攻撃姿勢だけを返す。標的や刃の形状が消えても読める
 * @details
 * - 最後に評価した姿勢の記録からクリップの時刻を読む
 * - 振り始めに控えた記録、ループ中、攻撃以外のクリップを除き、今回の振りの時刻情報を返す
 */
const PosedClipTime* EnemyAnimator::GetDrawnAttackPose() const
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!renderer) return nullptr;
	const auto& pose = renderer->GetPoseRecord();
	const auto& track = pose.currentClipTime;
	if (pose.serial == mSwingStartSerial || !track || track->isLooping || track->clipKey != mAttackAnimationKey) return nullptr;
	return &*track;
}

/**
 * @details
 * - AI の状態と移動経路に合うクリップを選ぶ
 * - 覗き込み中の手首を補正し、ゲームの経過時間に合わせて注目対象へ頭を向ける
 */
void EnemyAnimator::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	UpdateAnimation();
	UpdatePeekArm();
	UpdateHeadLook(deltaTime);
}

/**
 * @brief AI状態と移動状況から再生するアニメーションを決定する
 * @details
 * - AI と Renderer があれば、状態と移動経路から動作を選ぶ。覗き込み中はその計画のクリップを使う
 * - 選んだ動作のループを設定し、同じクリップなら速度だけを更新する
 * - クリップが変わった場合は動作に合った補間時間で切り替える
 */
void EnemyAnimator::UpdateAnimation()
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!mEnemyAIController || !renderer)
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

	// 覗き込みの最中は、捜索の歩き・待機の代わりに計画のクリップを再生する。
	// AIはクリップの長さで覗き終える時刻を決め、腕のIKもクリップの時刻で効かせるため、速さを変えず等速で再生する。
	const bool isPeeking = state != EnemyStateType::Attack && mEnemyPeekPlanner && mEnemyPeekPlanner->GetActivePeek().has_value();
	if (isPeeking)
	{
		desiredAnimationKey = mEnemyPeekPlanner->GetActivePeek()->clip.animationKey;
		desiredSpeed = 1.0f;
	}

	if (desiredAnimationKey.empty())
	{
		return;
	}
	// 振り下ろしと立て直し、覗き込みは一度だけ再生し、移動・待機へ戻ったらループを復元する。
	// 覗き込みをループさせると、AIが覗き終える前に2回目の手を伸ばす動きが始まってしまう。
	// 補間で消えていく側の再生方式は切り替え前のまま保たれるため、ここで先に変更してよい。
	renderer->SetLoop(state != EnemyStateType::Attack && !isPeeking);
	if (desiredAnimationKey == mCurrentAnimationKey)
	{
		// Inspectorで速度を調整したときに再生中のモーションへすぐ反映されるよう、切り替えが無くても毎フレーム設定し直す。
		renderer->SetAnimationSpeed(desiredSpeed);
		return;
	}

	const float fadeSeconds = state == EnemyStateType::Attack ? mAttackCrossFadeSeconds : mCrossFadeSeconds;
	PlayAnimation(desiredAnimationKey, desiredSpeed, fadeSeconds);
}

/**
 * @brief 初回は即座に、切り替え時は指定秒数で補間し、常に新しい再生を始める
 * @details
 * - 初回は Renderer の SetAnimation、それ以降は BlendToAnimation を呼んでクリップを指定する
 * - 再生を開始し、次の更新で同じクリップを選び直さないよう登録名を覚える
 */
void EnemyAnimator::PlayAnimation(const std::string& desiredAnimationKey, float desiredSpeed, float fadeSeconds)
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!renderer) return;
	if (mCurrentAnimationKey.empty())
	{
		// 最初の1回は前のモーションが無く、読み込み直後の姿勢から補間すると不自然なため即座に切り替える。
		renderer->SetAnimation(desiredAnimationKey, desiredSpeed);
	}
	else
	{
		renderer->BlendToAnimation(desiredAnimationKey, fadeSeconds, desiredSpeed);
	}
	renderer->Play();
	mCurrentAnimationKey = desiredAnimationKey;
}

/**
 * @details
 * - 覗き込みの計画と再生中のクリップが一致するときだけ接触の割合を求める
 * - 手が家具に触れる間だけ、手首のずれと補正の割合を Renderer に渡す
 */
void EnemyAnimator::UpdatePeekArm()
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!mEnemyPeekPlanner || !renderer)
	{
		return;
	}

	const std::optional<EnemyPeekPlanner::PeekPlan>& peek = mEnemyPeekPlanner->GetActivePeek();
	// 覗き込みのクリップへ切り替わる前は、別のクリップの再生時刻を読んでしまうため腕を動かさない。
	if (!peek || mCurrentAnimationKey != peek->clip.animationKey)
	{
		return;
	}

	// 補間中も、時刻は新しく始めた覗き込みのクリップのものが返る。
	const float weight = EnemyPeekPlanner::CalculateContactWeight(peek->clip, renderer->GetAnimationTime());
	// 割合がほぼ0の間（手を伸ばす前と戻した後）は、腕をアニメーションのまま描かせる。
	if (weight <= MathUtility::ZeroEpsilon)
	{
		return;
	}
	// ずれは毎フレーム今の立ち位置と向きから測り直し、立ち位置へ着いたときのわずかなずれも埋める。
	renderer->SetLimbIK(mEnemyPeekPlanner->CalculateWristCorrection(*peek), weight, mPeekArmSettings);
}

/**
 * @details
 * - 注目する位置と、そちらへ頭を向ける割合を求める
 * - 経過時間に合わせて位置と割合を目標値に近づけ、頭を向ける必要があれば Renderer に渡す
 */
void EnemyAnimator::UpdateHeadLook(float deltaTime)
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!renderer)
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
	renderer->SetLookAt(mLookPosition, mLookWeight, mLookAtSettings);
}

/**
 * @details
 * - AI の状態と視認状況を調べ、プレイヤーを見る場合は目の位置と注視の割合を返す
 * - 次に覗き込み先、物音の位置の順で選び、対象がなければ割合を 0 にする
 */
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

	// 覗き込む間は、家具の向こうの確かめている位置へ顔を向け、どこを探しているのかを分かるようにする。
	// 姿が見えた場合は上でプレイヤーへ顔を向けるため、覗き込みの途中でも見つかりかけていることが伝わる。
	if (mEnemyPeekPlanner && mEnemyPeekPlanner->GetActivePeek())
	{
		targetPosition = mEnemyPeekPlanner->GetActivePeek()->lookPosition;
		return 1.0f;
	}

	// 物音を調べに行く間は音のした位置を見て、何に反応して動いているのかを分かるようにする。
	if (state == EnemyStateType::Investigate)
	{
		targetPosition = blackboard.mLastHeardPosition;
		return 1.0f;
	}
	return 0.0f;
}

/** @brief 設定された頭の骨の名前を Renderer に渡し、評価した骨の位置と正面方向を読む */
bool EnemyAnimator::TryGetHeadPose(DirectX::SimpleMath::Vector3& position, DirectX::SimpleMath::Vector3& forward,
	bool useEvaluatedPlacement) const
{
	auto* renderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	return renderer && renderer->TryGetNodeWorldPose(mLookAtSettings.headNodeName, position, forward, useEvaluatedPlacement);
}

/**
 * @details
 * - プレイヤーの Transform があるかを確認し、対象が替わったときに子の一人称カメラを探す
 * - カメラがあればその位置、なければプレイヤー自身の位置を目の位置として返す
 */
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
