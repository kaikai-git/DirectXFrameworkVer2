#include "EnemyAnimator.h"
#include "EnemyAIController.h"
#include "EnemyMover.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"
#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include <array>

namespace
{
	// Warden_Kitchen_Work_Loop_v26（60tick毎秒、600tick＝10秒のループ）で、鉈がまな板に当たる時刻（秒）。1ループに4回振り下ろす。
	// 鉈のボーン（prop_cleaver）が振り上げた後に最も低くなるtickを、エンジンと同じく先頭を0秒として秒へ直した値。
	// 調理アニメーションを別のクリップへ差し替えた場合は、そのクリップに合わせて求め直す必要がある。
	constexpr std::array<float, 4> CookChopTimes = { 104.0f / 60.0f, 198.0f / 60.0f, 288.0f / 60.0f, 532.0f / 60.0f };
}

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAnimator::EnemyAnimator(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterStringProperty("IdleAnimation", "IdleAnimation", mIdleAnimationKey);
	RegisterStringProperty("WalkAnimation", "WalkAnimation", mWalkAnimationKey);
	RegisterStringProperty("RunAnimation", "RunAnimation", mRunAnimationKey);
	RegisterStringProperty("AttackAnimation", "AttackAnimation", mAttackAnimationKey);
	RegisterStringProperty("CookAnimation", "CookAnimation", mCookAnimationKey);
	RegisterStringProperty("CurrentAnimation", "CurrentAnimation", mCurrentAnimationKey, PropertyFlags::Debug | PropertyFlags::ReadOnly);

}

/** @brief シーン読込中に全候補を準備し、最初の追跡・攻撃でもFBX読込を発生させない */
void EnemyAnimator::PreloadAnimations()
{
    auto& assets = AssetRegistry::GetInstance();
    for (const auto* key : { &mIdleAnimationKey, &mWalkAnimationKey, &mRunAnimationKey, &mAttackAnimationKey, &mCookAnimationKey })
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
	mSkeletalMeshRenderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	UpdateAnimation();
}

void EnemyAnimator::UpdateRuntime(float deltaTime)
{
	UpdateAnimation();
	EmitCookingCuts();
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
	const EnemyStateType state = mEnemyAIController->GetCurrentState();

	if (state == EnemyStateType::Chase)
	{
		desiredAnimationKey = mRunAnimationKey;
	}
	else if (state == EnemyStateType::Attack)
	{
		desiredAnimationKey = mAttackAnimationKey;
	}
	else if (state == EnemyStateType::Patrol || state == EnemyStateType::Investigate || state == EnemyStateType::Search)
	{
		desiredAnimationKey = mEnemyMover && mEnemyMover->HasPath() ? mWalkAnimationKey : mIdleAnimationKey;
	}
	else if (state == EnemyStateType::Cook)
	{
		desiredAnimationKey = mCookAnimationKey;
	}

	if (desiredAnimationKey.empty() || desiredAnimationKey == mCurrentAnimationKey)
	{
		return;
	}

	// 振り下ろしと立て直しを一度だけ再生し、移動・待機へ戻ったらループを復元する。
	mSkeletalMeshRenderer->SetLoop(state != EnemyStateType::Attack);
	mSkeletalMeshRenderer->SetAnimation(desiredAnimationKey);
	mSkeletalMeshRenderer->Play();
	mCurrentAnimationKey = desiredAnimationKey;
	// クリップを切り替えると再生時刻が先頭へ戻るので、振り下ろしの判定も先頭から数え直す。
	mPreviousCookTime = 0.0f;
}

void EnemyAnimator::EmitCookingCuts()
{
	if (!mSkeletalMeshRenderer || mCurrentAnimationKey.empty() || mCurrentAnimationKey != mCookAnimationKey)
	{
		return;
	}

	const float currentTime = mSkeletalMeshRenderer->GetAnimationTime();
	// ループの終わりから先頭へ折り返すと、再生時刻は前回より小さくなる。
	const bool hasWrapped = currentTime < mPreviousCookTime;
	for (const float chopTime : CookChopTimes)
	{
		// 前回から今回までの間に振り下ろしの時刻が入っていれば鳴らす。
		// 折り返した場合は、前回からループの終わりまでと、先頭から今回までの両方を調べる。
		const bool hasPassed = hasWrapped
			? (chopTime > mPreviousCookTime || chopTime <= currentTime)
			: (chopTime > mPreviousCookTime && chopTime <= currentTime);
		if (!hasPassed)
		{
			continue;
		}

		SoundEmitRequest cutSound{};
		cutSound.seLabel = mNextCutIsA ? SELabel::CuttingA : SELabel::CuttingB;
		cutSound.position = mTransform ? mTransform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero;
		// 発生源を自分にし、自分の聴覚が包丁の音を物音として拾わないようにする。
		cutSound.source = mOwner;
		SoundEventSystem::GetInstance().Emit(cutSound);
		mNextCutIsA = !mNextCutIsA;
	}
	mPreviousCookTime = currentTime;
}
