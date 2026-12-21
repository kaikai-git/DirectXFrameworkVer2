#include "LookAtIK.h"
#include "SkeletalMesh.h"
#include "System/Animation/HumanoidRig.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include <algorithm>
#include <iostream>

using namespace DirectX::SimpleMath;

LookAtIK::LookAtIK(GameObject* owner) : Component(owner, 0)
{
	RegisterFloatProperty("NeckLookShare", "首で回す割合", mLimits.neckShare, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MaxLookYaw", "最大ヨー角", mLimits.maxYawDegrees, 1.0f, 0.0f, 180.0f);
	RegisterFloatProperty("MaxLookPitch", "最大ピッチ角", mLimits.maxPitchDegrees, 1.0f, 0.0f, 89.0f);
}

void LookAtIK::SetTarget(const Vector3& worldPosition, float weight)
{
	mPendingTarget = Target{Time::GetFrameNumber(), worldPosition, std::clamp(weight, 0.0f, 1.0f)};
}

/**
 * @details
 * - ゲームの時間が進むポーズ計算では、このフレームの目標を選ぶ。目標が無ければクリップのポーズに戻す。
 * - 頭を特定できない場合は警告して終了する。首の割り当てが無い場合は頭だけを対象にする。
 * - 対象のボーンと目標を視線の計算に渡し、計算中のポーズを更新する。
 */
void LookAtIK::ModifyPose(PoseModifierContext& context)
{
	// Pause 中も位置や向きを編集できるため、最後に選んだ目標から現在の配置で視線を計算し直す。
	if (context.isRuntime && context.deltaTime > 0.0f)
	{
		mActiveTarget.reset();
		if (mPendingTarget && mPendingTarget->frame == Time::GetFrameNumber()) mActiveTarget = mPendingTarget;
	}
	mPendingTarget.reset();
	if (!mActiveTarget || mActiveTarget->weight <= 0.0f || !mTransform) return;

	int headIndex = -1;
	int neckIndex = -1;
	if (context.rig)
	{
		if (const std::string* head = context.rig->FindNodeName(HumanBone::Head)) headIndex = context.mesh.FindNodeIndex(*head);
		if (const std::string* neck = context.rig->FindNodeName(HumanBone::Neck)) neckIndex = context.mesh.FindNodeIndex(*neck);
	}
	if (headIndex < 0)
	{
		if (!mWarnedMissingHead) std::cerr << "LookAtIK: Head のボーンを特定できません。\n";
		mWarnedMissingHead = true;
		return;
	}
	mWarnedMissingHead = false;

	LookAtSolver::Apply(context.mesh, context.modelToWorld, context.nodePose, headIndex, neckIndex,
		mTransform->GetForward(), mActiveTarget->position, mActiveTarget->weight, mLimits);
}
