#include "PlayerAnimator.h"

#include "Asset/AssetRegistry.h"
#include "CapsuleCollider.h"
#include "GameObject.h"
#include "PlayerMover.h"
#include "ResourceManager.h"
#include "SkeletalMeshRenderer.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include "Physics/MathUtility.h"

using namespace DirectX::SimpleMath;

namespace
{
	// 以下の寸法はCaptiveモデルとそのクリップを測った値（モデル単位）。
	// モデルやクリップを差し替えた場合は、そのモデルに合わせて測り直す必要がある。

	// 待機時に靴底から目までを測った高さ。カプセル底面から立位の視点までの高さと比べ、モデルの縮尺を決める。
	constexpr float ModelEyeHeight = 1.635f;

	// 片足の接地中に体が進む距離（StepLength）と、1周期のうち片足が接地している時間の割合（StanceRatio）。
	// 移動幅を接地時間率で割ると、クリップ1周期分の移動距離になる。
	constexpr float WalkStepLength = 0.59f;
	constexpr float WalkStanceRatio = 0.60f;
	constexpr float RunStepLength = 0.83f;
	constexpr float RunStanceRatio = 0.39f;
	constexpr float CrouchStepLength = 0.30f;
	constexpr float CrouchStanceRatio = 0.60f;

	// モデル原点（足元）から目までの前方向の距離。しゃがみ姿勢では上体が前へ倒れるため長くなる。
	constexpr float StandingEyeForward = 0.125f;
	constexpr float CrouchEyeForward = 0.218f;
	// 目を視点からどれだけ後ろへずらして置くか。
	constexpr float EyeBehindCamera = 0.045f;

	// 静止中の衝突補正による微小な揺れでは歩行を開始しないよう、これ未満の速さ（モデル単位/秒）は静止とみなす。
	constexpr float MinWalkingSpeed = 0.015f;

	// 腰のひねりの上限と、目標のひねりへ近づく速さ（1/秒）。
	constexpr float MaxBodyYaw = DirectX::XM_PIDIV4;
	constexpr float BodyTurnSpeed = 7.0f;

	// 設定ミスで視点が床より下になっても、縮尺が0や負にならないようにする下限。
	constexpr float MinBodyScale = 0.01f;
}

PlayerAnimator::PlayerAnimator(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterStringProperty("IdleAnimation", "Idle Animation", mIdleAnimationKey);
	RegisterStringProperty("WalkAnimation", "Walk Animation", mWalkAnimationKey);
	RegisterStringProperty("RunAnimation", "Run Animation", mRunAnimationKey);
	RegisterStringProperty("CrouchIdleAnimation", "Crouch Idle Animation", mCrouchIdleAnimationKey);
	RegisterStringProperty("CrouchWalkAnimation", "Crouch Walk Animation", mCrouchWalkAnimationKey);
	RegisterStringProperty("CrouchTransitionAnimation", "Crouch Transition Animation", mCrouchTransitionAnimationKey);
	RegisterStringProperty("CurrentAnimation", "Current Animation", mCurrentAnimationKey, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("CrossFadeSeconds", "Cross Fade Seconds", mCrossFadeSeconds, 0.01f, 0.0f, 2.0f);
}

void PlayerAnimator::PreloadAnimations()
{
	auto& assets = AssetRegistry::GetInstance();
	for (const std::string* key : { &mIdleAnimationKey, &mWalkAnimationKey, &mRunAnimationKey,
		&mCrouchIdleAnimationKey, &mCrouchWalkAnimationKey, &mCrouchTransitionAnimationKey })
	{
		if (!key->empty()) ResourceManager::LoadAnimation(assets.GetModelPath(*key));
	}
}

void PlayerAnimator::InitBody()
{
	mMover = mOwner->GetComponent<PlayerMover>();
	mRenderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	const auto* capsule = mOwner->GetComponent<CapsuleCollider>();
	if (mMover && capsule)
	{
		// 高さ遷移でも足元は固定されるため、立位の保存形状から底面を一度求める。
		mFloorHeight = capsule->GetCenter().y - capsule->GetHeight() * 0.5f;
		// カプセル底面から立位の視点までの高さが、モデルの靴底から目までの高さと一致するよう縮尺を決める。
		mBodyScale = (std::max)(MinBodyScale, (mMover->GetStandingHeight() - mFloorHeight) / ModelEyeHeight);
	}
	PreloadAnimations();
	mStridePhase = mCrouchAmount = mBodyYaw = 0.0f;
	mCurrentAnimationKey = mIdleAnimationKey;
	if (mRenderer)
	{
		mRenderer->SetAnimation(mIdleAnimationKey);
		mRenderer->SetAnimationPhase(0.0f);
		mRenderer->Play();
	}
	// Edit中はUpdateRuntimeが呼ばれないため、ここで一度配置しておかないと体が足元の原点に表示される。
	ApplyBodyPlacement();
}

void PlayerAnimator::StartEditor()
{
	InitBody();
}

void PlayerAnimator::StartRuntime()
{
	InitBody();
}

void PlayerAnimator::UpdateRuntime(float deltaTime)
{
	if (!mMover || !mRenderer || !mTransform) return;

	mCrouchAmount = mMover->GetCrouchAmount();
	// ワールド移動をプレイヤーのローカル空間へ戻し、旋回中も前進・後退と歩幅を判定できるようにする。
	// PlayerMoverが無効な間は移動量が更新されず前回の値が残るため、静止として扱う。
	Vector3 localMove = mMover->IsEnabled()
		? Vector3::TransformNormal(mMover->GetResolvedMove(), mTransform->GetWorldMatrix().Invert())
		: Vector3::Zero;
	localMove.y = 0.0f;
	const bool moving = UpdateMotion(localMove, deltaTime);

	// 横移動では腰を進行側へ向け、後退時は向きを反転させず足運びを逆再生する。
	// 後退中は横成分の符号を反転させ、後ろ向きに斜め移動しても腰が進行側と逆へねじれないようにする。
	const float direction = localMove.z < 0.0f ? -1.0f : 1.0f;
	const float desiredYaw = moving ? std::atan2(localMove.x * direction, std::abs(localMove.z)) : 0.0f;
	// フレームレートによらず同じ時間で目標へ近づくよう、経過時間から補間係数を求める。
	mBodyYaw = std::lerp(mBodyYaw, std::clamp(desiredYaw, -MaxBodyYaw, MaxBodyYaw), MathUtility::CalculateFollowRate(BodyTurnSpeed, deltaTime));

	ApplyBodyPlacement();
}

bool PlayerAnimator::UpdateMotion(const Vector3& localMove, float deltaTime)
{
	// 歩幅はモデル単位で測っているため、ワールドの移動距離を体の縮尺で割ってモデル単位にそろえる。
	const float distance = localMove.Length() / mBodyScale;
	const bool moving = deltaTime > 0.0f && distance > MinWalkingSpeed * deltaTime;
	const bool crouched = mCrouchAmount >= 1.0f;
	const bool changingHeight = mCrouchAmount > 0.0f && !crouched;
	const bool running = mMover->IsDashing() && !crouched;
	const std::string* motion = crouched ? &mCrouchIdleAnimationKey : &mIdleAnimationKey;
	if (changingHeight) motion = &mCrouchTransitionAnimationKey;
	else if (moving) motion = crouched ? &mCrouchWalkAnimationKey : (running ? &mRunAnimationKey : &mWalkAnimationKey);

	if (mCurrentAnimationKey != *motion)
	{
		mCurrentAnimationKey = *motion;
		mRenderer->BlendToAnimation(*motion, mCrossFadeSeconds);
	}

	if (changingHeight)
	{
		// 同じ片道クリップを逆向きにも読めるので、天井で立ち上がりを中断しても姿勢が飛ばない。
		mRenderer->Pause();
		mRenderer->SetAnimationPhase(mCrouchAmount);
	}
	else if (moving)
	{
		// 時間ではなく実際の移動距離で足運びを進め、足が床の上を滑って見えないようにする。
		mRenderer->Pause();
		// クランプで壁に沿った実移動が短くなれば、歩みも同じ割合で短くなる。
		const float cycleDistance = crouched ? CrouchStepLength / CrouchStanceRatio
			: (running ? RunStepLength / RunStanceRatio : WalkStepLength / WalkStanceRatio);
		// 後退中は同じクリップを逆向きに進める。
		const float sign = localMove.z < 0.0f ? -1.0f : 1.0f;
		mStridePhase += sign * distance / cycleDistance;
		// ループするクリップなので0～1へ折り返す。逆向きに進めて負になった場合も正しく折り返せるようfloorを使う。
		mStridePhase -= std::floor(mStridePhase);
		mRenderer->SetAnimationPhase(mStridePhase);
	}
	else
	{
		// 待機中は移動量に同期する必要がないため、通常どおり時間で再生する。
		mRenderer->Play();
	}
	return moving;
}

void PlayerAnimator::ApplyBodyPlacement()
{
	if (!mRenderer) return;

	// モデルの書き出し向き（FBXは-Zが正面）はSkeletalMeshRendererのModelRotationOffsetが先に補正するため、
	// ここでは+Zを正面として足元を軸に腰のひねりだけを加える。骨の上下動はカメラに返さない。
	const Matrix facing = Matrix::CreateRotationY(mBodyYaw);
	const float eyeForward = std::lerp(StandingEyeForward, CrouchEyeForward, mCrouchAmount);
	// 腰をひねった分も目線の水平位置を差し引き、振り向いたときに肩が視点を横切るのを防ぐ。
	const Vector3 eye = Vector3::TransformNormal(Vector3(0.0f, 0.0f, eyeForward * mBodyScale), facing);
	// プレイヤー原点の真上にある視点のわずかに後ろへ目が来るよう体全体を水平にずらし、高さは足元を床にそろえる。
	const Vector3 offset = Vector3(0.0f, mFloorHeight, -EyeBehindCamera * mBodyScale) - eye;
	mRenderer->SetLocalRenderMatrix(Matrix::CreateScale(mBodyScale) * facing * Matrix::CreateTranslation(offset));
}
