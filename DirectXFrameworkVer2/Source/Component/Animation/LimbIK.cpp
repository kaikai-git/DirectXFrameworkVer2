#include "LimbIK.h"
#include "Animator.h"
#include "GameObject.h"
#include "SkeletalMesh.h"
#include "System/Animation/HumanoidRig.h"
#include "System/Animation/LimbIKSolver.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

using namespace DirectX::SimpleMath;

namespace
{
	/** @brief 腕の関節とねじれ骨に対応する役割 */
	struct ArmRoles
	{
		HumanBone upper;	///< 上腕の役割
		HumanBone lower;	///< 前腕の役割
		HumanBone hand;	///< 手の役割
		HumanBone twist;	///< 前腕のねじれ骨の役割
	};

	/**
	 * @brief IK の計算と Inspector の表示で使う骨を、指定された腕から選ぶ
	 * @param role 左腕または右腕
	 * @return 左右の指定に応じた上腕・前腕・手・前腕のねじれ骨の役割
	 */
	ArmRoles GetArmRoles(LimbRole role)
	{
		if (role == LimbRole::RightArm)
			return {HumanBone::RightUpperArm, HumanBone::RightLowerArm, HumanBone::RightHand, HumanBone::RightLowerArmTwist};
		return {HumanBone::LeftUpperArm, HumanBone::LeftLowerArm, HumanBone::LeftHand, HumanBone::LeftLowerArmTwist};
	}
}

LimbIK::LimbIK(GameObject* owner) : Component(owner, 0)
{
	RegisterEnumProperty("LimbRole", "腕", mRole);
	RegisterFloatProperty("MaxReachRatio", "腕を伸ばせる割合", mMaxReachRatio, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("SwitchBlendTime", "切り替え時間（秒）", mSwitchBlendTime, 0.01f, 0.0f, 2.0f);
}

/**
 * @details
 * - 同じフレームに別のコンポーネントが同じ優先度で目標を指定した場合は、その組について警告する。
 * - 目標を指定したコンポーネントの名前と識別値を控え、最後に指定された目標を姿勢の補正に使えるよう保存する。
 */
void LimbIK::Request(const LimbIKRequest& request)
{
	const auto priority = static_cast<std::size_t>(request.priority);
	if (!IsEnabled() || priority >= mPendingRequests.size() || !std::isfinite(request.weight)) return;

	const auto frame = Time::GetFrameNumber();
	const auto requesterID = reinterpret_cast<std::uintptr_t>(request.requester);
	auto& slot = mPendingRequests[priority];
	if (slot && slot->frame == frame && slot->requesterID != requesterID)
	{
		const auto [first, second] = std::minmax(slot->requesterID, requesterID);
		auto& conflict = mConflicts[priority];
		// 同じ組が連続して競合している間は、別の優先度の警告や繰り返しのログで埋めない。
		if (!conflict || conflict->first != first || conflict->second != second || frame - conflict->frame > 1)
		{
			std::cerr << "LimbIK: " << mOwner->GetName() << " の " << EnumUtility::GetName(mRole)
				<< " に同じ優先度 " << EnumUtility::GetName(request.priority) << " の頼みが重なりました。\n";
		}
		conflict = Conflict{first, second, frame};
	}

	// 姿勢を補正する前に指定元のコンポーネントが外されても、識別値と名前は使えるようにする。
	slot.emplace(Submission{request, frame, requesterID, {}});
	if (request.requester) slot->requesterName = request.requester->GetTypeName();
	slot->request.requester = nullptr;
	slot->request.weight = std::clamp(request.weight, 0.0f, 1.0f);
}

/** @details
 * - 所有者のコンポーネントを並び順に調べ、指定の腕に一致した最初の部品を返す。
 */
LimbIK* LimbIK::Find(const GameObject& owner, LimbRole role)
{
	for (auto* component : owner.SnapshotComponents())
	{
		auto* limb = dynamic_cast<LimbIK*>(component);
		if (limb && limb->mRole == role) return limb;
	}
	return nullptr;
}

const char* LimbIK::GetInspectorTitle() const
{
	if (mRole == LimbRole::RightArm) return "LimbIK（右腕）";
	return "LimbIK（左腕）";
}

std::optional<LimbIKPriority> LimbIK::GetActivePriority() const
{
	if (!mActiveRequest) return std::nullopt;
	return mActiveRequest->request.priority;
}

/** @details
 * - ワールド空間の変換から、手首の位置と拡大率を除いた回転を取り出す。
 */
LimbIK::HandPose LimbIK::ReadHandPose(Matrix handToWorld)
{
	HandPose pose{handToWorld.Translation(), std::nullopt};
	Vector3 scale;
	Vector3 position;
	Quaternion rotation;
	if (handToWorld.Decompose(scale, rotation, position)) pose.rotation = rotation;
	return pose;
}

/**
 * @details
 * - クリップからのずれなら、元の手首にずれの割合を足して返す。
 * - GameObject を基準に指定した目標なら、UUID で基準を探す。基準が見つからないか有効でなければ終了する。
 * - 基準の現在の位置と回転を使い、クリップから目標への補間を行う。
 */
std::optional<LimbIK::HandPose> LimbIK::ResolveTarget(const LimbIKRequest& request, const HandPose& clipHand)
{
	if (request.space == LimbIKTargetSpace::ClipHandOffset)
	{
		// 覗き込みなどで手首の動きを補正の強さで調整できるよう、クリップでの手首の位置からのずれにだけ割合を掛ける。
		return HandPose{clipHand.position + request.wristOffset * request.weight, std::nullopt};
	}

	auto* anchor = request.anchor.Get();
	if (!anchor || anchor->IsDestroyed() || !anchor->IsActive()) return std::nullopt;
	auto* transform = anchor->GetTransform();
	if (!transform) return std::nullopt;

	// カメラや物の通常更新が終わった後の配置で解くため、位置と回転をここでワールドへ移す。
	const Vector3 worldPosition = Vector3::Transform(request.localPosition, transform->GetWorldMatrix());
	HandPose goal{Vector3::Lerp(clipHand.position, worldPosition, request.weight), std::nullopt};
	if (request.handRotation == LimbIKHandRotation::MatchTarget && clipHand.rotation)
	{
		// 基準から見た回転を先に適用し、その後で基準のワールド回転を掛ける。
		const Quaternion target = Quaternion::Concatenate(request.localRotation, transform->GetWorldRotation());
		goal.rotation = Quaternion::Slerp(*clipHand.rotation, target, request.weight);
	}
	return goal;
}

/**
 * @details
 * - この腕の最初の部品か確認し、モデルの役割から腕の骨を取得する。必要な骨が無ければ終了する。
 * - 今フレームに指定された目標を優先度順に調べ、Pause 中は前回採用した目標も現在の配置から計算し直す。
 * - 目標を指定したコンポーネントが替わった場合は、前回補正した手首の姿勢から新しい目標へ補間する。
 * - 手首の位置と向きを計算して姿勢に反映し、次回の切り替えに備えて結果を控える。
 */
void LimbIK::ModifyPose(PoseModifierContext& context)
{
	// 目標は受け付けたフレームだけで使うため、骨の割り当てを確認する前に受け付け一覧を空にする。
	const auto pending = std::exchange(mPendingRequests, {});
	if (Find(*mOwner, mRole) != this || !context.rig) return;

	const ArmRoles roles = GetArmRoles(mRole);
	const auto getIndex = [&context](HumanBone role)
	{
		if (const auto* name = context.rig->FindNodeName(role)) return context.mesh.FindNodeIndex(*name);
		return -1;
	};
	const LimbIKSolver::ArmNodes arm{getIndex(roles.upper), getIndex(roles.lower), getIndex(roles.hand), getIndex(roles.twist)};
	if (arm.upper < 0 || arm.lower < 0 || arm.hand < 0) return;
	// ねじれ骨を使うモデルで割り当て先が見つからないと、前腕だけ動いて皮が裂ける。
	const auto asset = context.mesh.GetHumanoidRigAsset();
	if (arm.twist < 0 && (context.rig->FindNodeName(roles.twist) ||
		(asset && asset->unresolvedNodes.contains(roles.twist)))) return;

	// 描画と同じ変換でクリップの手首をワールド空間へ移し、ずれの原点にする。
	const Matrix rootToWorld = context.mesh.GetGlobalInverse() * context.modelToWorld;
	const HandPose clipHand = ReadHandPose(context.nodePose[arm.hand] * rootToWorld);
	const bool advancesRuntime = context.isRuntime && context.deltaTime > 0.0f;
	const auto frame = Time::GetFrameNumber();
	const Submission* selected = nullptr;
	std::optional<HandPose> goal;
	if (advancesRuntime || !context.isRuntime)
	{
		for (auto it = pending.rbegin(); it != pending.rend(); ++it)
		{
			// 今フレームの目標だけを調べ、無効な基準などで目標を求められなければ、次に優先度が高い目標を試す。
			if (!*it || (*it)->frame != frame) continue;
			goal = ResolveTarget((*it)->request, clipHand);
			if (goal)
			{
				selected = &**it;
				break;
			}
		}
	}
	if (!selected && !advancesRuntime && mActiveRequest)
	{
		goal = ResolveTarget(mActiveRequest->request, clipHand);
		if (goal) selected = &*mActiveRequest;
	}

	const bool changedRequester = mActiveRequest && selected && mActiveRequest->requesterID != selected->requesterID;
	const bool stopped = mActiveRequest && !selected;
	if (changedRequester || stopped)
	{
		mBlendFrom.reset();
		mBlendElapsed = 0.0f;
		// クリップからのずれを指定する場合は、指定元が補正の強さで手首を元の位置に戻すため、終了時の補間を省く。
		if (changedRequester || mActiveRequest->request.space != LimbIKTargetSpace::ClipHandOffset)
		{
			mBlendFrom = mLastHandPose;
		}
	}
	if (!selected) mActiveRequest.reset();
	else if (!mActiveRequest || selected != &*mActiveRequest) mActiveRequest = *selected;

	if (mBlendFrom)
	{
		if (advancesRuntime) mBlendElapsed += context.deltaTime;
		if (mSwitchBlendTime <= 0.0f || mBlendElapsed >= mSwitchBlendTime)
		{
			mBlendFrom.reset();
		}
		else
		{
			// 前回の目標ではなく、届く範囲に収めた最後の手首からつなぐ。
			const float progress = mBlendElapsed / mSwitchBlendTime;
			HandPose destination = goal.value_or(clipHand);
			if (!destination.rotation) destination.rotation = clipHand.rotation;
			destination.position = Vector3::Lerp(mBlendFrom->position, destination.position, progress);
			if (mBlendFrom->rotation && destination.rotation)
				destination.rotation = Quaternion::Slerp(*mBlendFrom->rotation, *destination.rotation, progress);
			goal = destination;
		}
	}

	// プレビューはゲーム側の目標や補間に使う最後の手首の姿勢を保ったまま、今回表示する姿勢だけを補正する。
	if (mIsPreviewEnabled)
	{
		if (mPreviewWeight > 0.0f)
		{
			LimbIKSolver::Apply(context.mesh, rootToWorld, context.nodePose, arm,
				clipHand.position + mPreviewWristOffset * mPreviewWeight, nullptr, mMaxReachRatio);
		}
		return;
	}

	const bool hasCorrection = mBlendFrom || (mActiveRequest && mActiveRequest->request.weight > 0.0f);
	if (goal && hasCorrection)
	{
		const Quaternion* rotation = nullptr;
		if (goal->rotation) rotation = &*goal->rotation;
		LimbIKSolver::Apply(context.mesh, rootToWorld, context.nodePose, arm, goal->position, rotation, mMaxReachRatio);
	}
	mLastHandPose = ReadHandPose(context.nodePose[arm.hand] * rootToWorld);
}

/**
 * @details
 * - 腕の保存設定を表示し、同じ腕の部品が重複している場合は警告する。
 * - 採用した手首の目標の情報、手首の位置補正のプレビュー、モデルの骨の割り当てを表示する。
 */
void LimbIK::DebugComponent()
{
	Component::DebugComponent();
	if (Find(*mOwner, mRole) != this)
	{
		ImGui::TextWrapped("同じ腕に LimbIK が複数あります。最初の LimbIK が使われます。");
		return;
	}
	if (mActiveRequest)
	{
		const auto& request = mActiveRequest->request;
		ImGui::Text("今の頼み: %s / %s / %s / %.2f", EnumUtility::GetName(request.priority),
			mActiveRequest->requesterName.c_str(), EnumUtility::GetName(request.space), request.weight);
	}
	if (!ImGui::CollapsingHeader("腕のIKの確認")) return;
	ImGui::Checkbox("腕のIKをプレビュー", &mIsPreviewEnabled);
	ImGui::DragFloat3("手首のずれ（ワールド座標）", &mPreviewWristOffset.x, 0.01f, -20.0f, 20.0f, "%.2f");
	ImGui::SliderFloat("腕のIKの割合", &mPreviewWeight, 0.0f, 1.0f, "%.2f");
	const auto* animator = mOwner->GetComponent<Animator>();
	const auto rig = animator ? animator->GetHumanoidRig() : nullptr;
	if (!rig)
	{
		ImGui::TextDisabled("モデルに保存済みの骨対応表がありません。");
		return;
	}
	const ArmRoles roles = GetArmRoles(mRole);
	for (HumanBone role : {roles.upper, roles.lower, roles.hand, roles.twist})
	{
		const auto* name = rig->FindNodeName(role);
		ImGui::TextDisabled("%s: %s", EnumUtility::GetName(role), name ? name->c_str() : "未割り当て");
	}
}
