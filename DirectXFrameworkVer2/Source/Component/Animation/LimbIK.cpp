#include "LimbIK.h"
#include "Animator.h"
#include "GameObject.h"
#include "SkeletalMesh.h"
#include "Physics/MathUtility.h"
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
	/** @brief 腕の関節とツイストボーンに対応する役割 */
	struct ArmRoles
	{
		HumanBone upper;	///< 上腕の役割
		HumanBone lower;	///< 前腕の役割
		HumanBone hand;	///< 手の役割
		HumanBone twist;	///< 前腕のツイストボーンの役割
	};

	/**
	 * @brief IK の計算と Inspector の表示で使うボーンを、指定された腕から選ぶ
	 * @param role 左腕または右腕
	 * @return 左右の指定に応じた上腕・前腕・手・前腕のツイストボーンの役割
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
	RegisterVector3Property("EffectorPosition", "手のボーンから見た手先の位置", mEffectorPosition, 0.001f);
	RegisterVector3Property("EffectorRotation", "手のボーンから見た手先の回転（度）", mEffectorRotation, 1.0f);
	RegisterFloatProperty("MaxReachRatio", "腕を伸ばせる割合", mMaxReachRatio, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("SwitchBlendTime", "切り替え時間（秒）", mSwitchBlendTime, 0.01f, 0.0f, 2.0f);
}

/**
 * @details
 * - 同じフレームに別のコンポーネントが同じ優先度で目標を指定した場合は、その組について警告する。
 * - リクエスト元コンポーネントの名前とIDを記録し、最後に指定された目標をポーズの補正に使えるよう保存する。
 */
void LimbIK::Request(const LimbIKRequest& request)
{
	const size_t priority = static_cast<std::size_t>(request.priority);
	if (!IsEnabled() || priority >= mPendingRequests.size() || !std::isfinite(request.weight)) return;

	const uint64_t frame = Time::GetFrameNumber();
	const std::uintptr_t requesterID = reinterpret_cast<std::uintptr_t>(request.requester);
	std::optional<LimbIK::Submission>& slot = mPendingRequests[priority];
	if (slot && slot->frame == frame && slot->requesterID != requesterID)
	{
		const auto [first, second] = std::minmax(slot->requesterID, requesterID);
		std::optional<LimbIK::Conflict>& conflict = mConflicts[priority];
		// 同じ組が連続して競合している間は、別の優先度の警告や繰り返しのログで埋めない。
		if (!conflict || conflict->first != first || conflict->second != second || frame - conflict->frame > 1)
		{
			std::cerr << "LimbIK: " << mOwner->GetName() << " の " << EnumUtility::GetName(mRole)
				<< " に同じ優先度 " << EnumUtility::GetName(request.priority) << " のIKリクエストが重複しています。\n";
		}
		conflict = Conflict{first, second, frame};
	}

	// ポーズを補正する前に指定元のコンポーネントが外されても、IDと名前は使えるようにする。
	slot.emplace(Submission{request, frame, requesterID, {}});
	if (request.requester) slot->requesterName = request.requester->GetTypeName();
	slot->request.requester = nullptr;
	slot->request.weight = std::clamp(request.weight, 0.0f, 1.0f);
}

/** @details
 * - 所有者のコンポーネントを並び順に調べ、指定の腕に一致した最初のコンポーネントを返す。
 */
LimbIK* LimbIK::Find(const GameObject& owner, LimbRole role)
{
	for (Component* component : owner.SnapshotComponents())
	{
		LimbIK* limb = dynamic_cast<LimbIK*>(component);
		if (limb && limb->mRole == role) return limb;
	}
	return nullptr;
}

/**
 * @details
 * - 所有者の Animator とボーンマッピングから、担当する腕の手のボーンを特定する。
 * - 最終ポーズと同時に確定した配置でボーンのワールド行列を取得し、手のボーン基準の手先の位置と向きを合成する。
 */
bool LimbIK::TryGetEffectorWorldMatrix(Matrix& effectorWorld) const
{
	if (!IsEnabled()) return false;
	const Animator* animator = mOwner->GetComponent<Animator>();
	if (!animator || !animator->IsEnabled()) return false;
	const std::shared_ptr<const HumanoidRig> rig = animator->GetHumanoidRig();
	if (!rig) return false;
	const std::string* handName = rig->FindNodeName(GetArmRoles(mRole).hand);
	if (!handName) return false;

	Matrix handToWorld;
	if (!animator->TryGetNodeWorldMatrix(*handName, handToWorld, true)) return false;

	// 手先を手のボーンのローカル空間へ移してから、ボーンのワールド行列で最終ポーズの配置へ移す。
	const Matrix effectorToHand = Matrix::CreateFromQuaternion(GetEffectorLocalRotation())
		* Matrix::CreateTranslation(mEffectorPosition);
	effectorWorld = effectorToHand * handToWorld;
	return true;
}

Quaternion LimbIK::GetEffectorLocalRotation() const
{
	return MathUtility::CreateRotationFromDegrees(mEffectorRotation);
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
 * - ボーンのワールド行列から手首の位置を取得し、手先の距離を換算するためのスケールと回転を分解する。
 */
LimbIK::HandPose LimbIK::ReadHandPose(Matrix handToWorld)
{
	HandPose pose{handToWorld.Translation(), std::nullopt};
	Vector3 scale;
	Vector3 position;
	Quaternion rotation;
	if (handToWorld.Decompose(scale, rotation, position))
	{
		pose.rotation = rotation;
		pose.scale = scale;
	}
	return pose;
}

/**
 * @details
 * - クリップからのずれなら、元の手首にずれの割合を足して返す。
 * - GameObject を基準に指定した目標なら、UUID で基準を探す。基準が見つからないか有効でなければ終了する。
 * - 基準の現在の配置から手先の目標をワールド空間へ移し、指定があれば手首の回転をクリップから補間する。
 * - 手先にオフセットがある場合は、目標と手の回転から手首の目標位置を求める。回転を取得できなければ終了する。
 */
std::optional<LimbIK::HandPose> LimbIK::ResolveTarget(const LimbIKRequest& request, const HandPose& clipHand) const
{
	if (request.space == LimbIKTargetSpace::ClipHandOffset)
	{
		// 覗き込みなどで手首の動きを補正の強さで調整できるよう、クリップでの手首の位置からのずれにだけ割合を掛ける。
		return HandPose{clipHand.position + request.wristOffset * request.weight, std::nullopt};
	}

	GameObject* anchor = request.anchor.Get();
	if (!anchor || anchor->IsDestroyed() || !anchor->IsActive()) return std::nullopt;
	Transform* transform = anchor->GetTransform();
	if (!transform) return std::nullopt;

	// カメラや物の通常更新が終わった後の配置で解くため、位置と回転をここでワールドへ移す。
	const Vector3 worldPosition = Vector3::Transform(request.localPosition, transform->GetWorldMatrix());
	HandPose goal{Vector3::Lerp(clipHand.position, worldPosition, request.weight), std::nullopt};
	if (request.handRotation == LimbIKHandRotation::MatchTarget && clipHand.rotation)
	{
		// SimpleMath のクォータニオンの * は行列と同じ順に作用するので、手先のローカル回転に基準のワールド回転を右から掛ける。
		const Quaternion target = request.localRotation * transform->GetWorldRotation();
		Quaternion targetHandRotation = target;
		if (mEffectorRotation != Vector3::Zero)
		{
			// 指定の向きを手先に合わせるため、手先のローカル回転を逆に掛けて手のボーンの向きへ変換する。
			Quaternion effectorToHandInverse;
			GetEffectorLocalRotation().Conjugate(effectorToHandInverse);
			targetHandRotation = effectorToHandInverse * target;
		}
		goal.rotation = Quaternion::Slerp(*clipHand.rotation, targetHandRotation, request.weight);
	}

	if (mEffectorPosition != Vector3::Zero)
	{
		if (!clipHand.rotation) return std::nullopt;

		// 手のボーン基準のオフセットを、体の描画スケールを反映した距離へ換算する。
		const Vector3 scaledOffset = mEffectorPosition * clipHand.scale;
		const Vector3 clipEffector = clipHand.position + Vector3::Transform(scaledOffset, *clipHand.rotation);
		const Vector3 targetEffector = Vector3::Lerp(clipEffector, worldPosition, request.weight);

		// 手先を目標へ置くため、補間後の手の向きで回したオフセットを引き、IK が解く手首の位置へ戻す。
		goal.position = targetEffector - Vector3::Transform(scaledOffset, goal.rotation.value_or(*clipHand.rotation));
	}
	return goal;
}

/**
 * @details
 * - この腕の最初のコンポーネントか確認し、モデルの役割から腕のボーンを取得する。必要なボーンが無ければ終了する。
 * - 今フレームに指定された目標を優先度順に調べ、Pause 中は前回採用した目標も現在の配置から計算し直す。
 * - 目標を指定したコンポーネントが替わった場合は、前回補正した手首の位置と向きから新しい目標へ補間する。
 * - 手首の位置と向きを計算してポーズに反映し、次回のリクエスト切り替えに備えて結果を記録しておく。
 */
void LimbIK::ModifyPose(PoseModifierContext& context)
{
	// 目標は受け付けたフレームだけで使うため、ボーンの割り当てを確認する前に受け付け一覧を空にする。
	const std::array<std::optional<LimbIK::Submission>, 3> pending = std::exchange(mPendingRequests, {});
	if (Find(*mOwner, mRole) != this || !context.rig) return;

	const ArmRoles roles = GetArmRoles(mRole);
	const LimbIKSolver::ArmNodes arm{
		context.rig->FindNodeIndex(context.mesh, roles.upper),
		context.rig->FindNodeIndex(context.mesh, roles.lower),
		context.rig->FindNodeIndex(context.mesh, roles.hand),
		context.rig->FindNodeIndex(context.mesh, roles.twist)
	};
	if (arm.upper < 0 || arm.lower < 0 || arm.hand < 0) return;
	// ツイストボーンを持つモデルで対応するボーンが見つからないと、前腕だけが回転してスキンが破綻する。
	const std::shared_ptr<const HumanoidRigAsset> asset = context.mesh.GetHumanoidRigAsset();
	if (arm.twist < 0 && (context.rig->FindNodeName(roles.twist) ||
		(asset && asset->unresolvedNodes.contains(roles.twist)))) return;

	// 描画と同じ変換でクリップの手首をワールド空間へ移し、ずれの原点にする。
	const Matrix rootToWorld = context.mesh.GetGlobalInverse() * context.modelToWorld;
	const HandPose clipHand = ReadHandPose(context.nodePose[arm.hand] * rootToWorld);
	const bool advancesRuntime = context.isRuntime && context.deltaTime > 0.0f;
	const uint64_t frame = Time::GetFrameNumber();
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

	// プレビューはゲーム側の目標や補間に使う最後の手首の位置と向きを保ったまま、今回表示するポーズだけを補正する。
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
 * - 腕の保存設定を表示し、同じ腕のコンポーネントが重複している場合は警告する。
 * - 採用した IK リクエスト、手首の位置補正のプレビュー、モデルのボーンの割り当てを表示する。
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
		const LimbIKRequest& request = mActiveRequest->request;
		ImGui::Text("現在のIKリクエスト: %s / %s / %s / %.2f", EnumUtility::GetName(request.priority),
			mActiveRequest->requesterName.c_str(), EnumUtility::GetName(request.space), request.weight);
	}
	if (!ImGui::CollapsingHeader("腕のIKの確認")) return;
	ImGui::Checkbox("腕のIKをプレビュー", &mIsPreviewEnabled);
	ImGui::DragFloat3("手首のずれ（ワールド座標）", &mPreviewWristOffset.x, 0.01f, -20.0f, 20.0f, "%.2f");
	ImGui::SliderFloat("腕のIKの割合", &mPreviewWeight, 0.0f, 1.0f, "%.2f");
	const Animator* animator = mOwner->GetComponent<Animator>();
	const std::shared_ptr<const HumanoidRig> rig = animator ? animator->GetHumanoidRig() : nullptr;
	if (!rig)
	{
		ImGui::TextDisabled("モデルに保存済みのボーンマッピングがありません。");
		return;
	}
	const ArmRoles roles = GetArmRoles(mRole);
	for (HumanBone role : {roles.upper, roles.lower, roles.hand, roles.twist})
	{
		const std::string* name = rig->FindNodeName(role);
		ImGui::TextDisabled("%s: %s", EnumUtility::GetName(role), name ? name->c_str() : "未割り当て");
	}
}
