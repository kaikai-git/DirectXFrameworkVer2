#include "FingerCurl.h"
#include "GameObject.h"
#include "LimbIKTypes.h"
#include "Physics/MathUtility.h"
#include "SkeletalMesh.h"
#include "System/Animation/HumanoidRig.h"
#include "System/GameLoop/GameTime.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <utility>

using namespace DirectX::SimpleMath;

/** @brief 指の各節を補正するための設定と、対象ボーンの取得処理 */
namespace
{
	/** @brief 指の設定に使う表示名と、左右で設定するボーンの役割を対応づける */
	struct FingerDefinition
	{
		const char* key;				///< Inspector と保存用の設定を登録するときのキーの先頭
		const char* label;				///< Inspector に表示する指の名前
		std::array<HumanBone, 3> left;	///< 左手の付け根・中間・先端の役割
		std::array<HumanBone, 3> right;	///< 右手の付け根・中間・先端の役割
	};

	constexpr std::array FingerDefinitions{
		FingerDefinition{"Thumb", "親指",
			{HumanBone::LeftThumbProximal, HumanBone::LeftThumbIntermediate, HumanBone::LeftThumbDistal},
			{HumanBone::RightThumbProximal, HumanBone::RightThumbIntermediate, HumanBone::RightThumbDistal}},
		FingerDefinition{"Index", "人差し指",
			{HumanBone::LeftIndexProximal, HumanBone::LeftIndexIntermediate, HumanBone::LeftIndexDistal},
			{HumanBone::RightIndexProximal, HumanBone::RightIndexIntermediate, HumanBone::RightIndexDistal}},
		FingerDefinition{"Middle", "中指",
			{HumanBone::LeftMiddleProximal, HumanBone::LeftMiddleIntermediate, HumanBone::LeftMiddleDistal},
			{HumanBone::RightMiddleProximal, HumanBone::RightMiddleIntermediate, HumanBone::RightMiddleDistal}},
		FingerDefinition{"Ring", "薬指",
			{HumanBone::LeftRingProximal, HumanBone::LeftRingIntermediate, HumanBone::LeftRingDistal},
			{HumanBone::RightRingProximal, HumanBone::RightRingIntermediate, HumanBone::RightRingDistal}},
		FingerDefinition{"Little", "小指",
			{HumanBone::LeftLittleProximal, HumanBone::LeftLittleIntermediate, HumanBone::LeftLittleDistal},
			{HumanBone::RightLittleProximal, HumanBone::RightLittleIntermediate, HumanBone::RightLittleDistal}}
	};

	/**
	 * @brief 現在のモデルで指定の役割に対応するボーンを取得する
	 * @param context モデルとボーンの割り当て
	 * @param role 探すボーンの役割
	 * @return 対応するノード番号。見つからなければ -1
	 */
	int FindRoleNode(const PoseModifierContext& context, HumanBone role)
	{
		if (!context.rig) return -1;
		const std::string* name = context.rig->FindNodeName(role);
		if (!name) return -1;
		return context.mesh.FindNodeIndex(*name);
	}

	/**
	 * @brief 指として指定されたボーンを曲げても手首や別の部位を動かさないことを確かめる
	 * @param mesh ノードの階層を持つモデル
	 * @param node 指の役割に割り当てたボーン
	 * @param hand 補正する側の手のボーン
	 * @return 指として指定されたボーンが手の子孫にあれば true
	 */
	bool IsBelowHand(const SkeletalMesh& mesh, int node, int hand)
	{
		for (int parent = mesh.GetParentNodeIndex(node); parent >= 0; parent = mesh.GetParentNodeIndex(parent))
		{
			if (parent == hand) return true;
		}
		return false;
	}
}

/** @details
 * - 補正する手と、強さを切り替える時間を登録する。
 * - 5本の指について、ボーンのローカル回転軸と各節の最大角度を登録する。
 */
FingerCurl::FingerCurl(GameObject* owner)
	: Component(owner, 0), mRole(LimbRole::LeftArm),
	mFingers{{
		{Vector3::UnitX, {24.0f, 38.0f, 32.0f}},
		{Vector3::UnitX, {55.0f, 75.0f, 38.0f}},
		{Vector3::UnitX, {60.0f, 84.0f, 45.0f}},
		{Vector3::UnitX, {63.0f, 87.0f, 48.0f}},
		{Vector3::UnitX, {66.0f, 90.0f, 50.0f}}
	}}
{
	RegisterEnumProperty("LimbRole", "手", mRole);
	RegisterFloatProperty("SwitchBlendTime", "切り替え時間（秒）", mSwitchBlendTime, 0.01f, 0.0f, 2.0f);
	for (std::size_t index = 0; index < FingerDefinitions.size(); ++index)
	{
		const FingerDefinition& definition = FingerDefinitions[index];
		FingerCurl::FingerSettings& settings = mFingers[index];
		const std::string key(definition.key);
		const std::string label(definition.label);
		RegisterVector3Property(key + "Axis", label + "の回転軸（ボーンのローカル座標）", settings.localAxis, 0.01f, -1.0f, 1.0f);
		RegisterVector3Property(key + "MaxAngles", label + "の最大角度（付け根・中間・先端）", settings.maxAngles, 1.0f, -180.0f, 180.0f);
	}
}

void FingerCurl::SubmitGripCurl(float strength)
{
	if (!IsEnabled() || !std::isfinite(strength)) return;
	mPending = Submission{Time::GetFrameNumber(), std::clamp(strength, 0.0f, 1.0f)};
}

FingerCurl* FingerCurl::Find(const GameObject& owner, LimbRole role)
{
	for (Component* component : owner.SnapshotComponents())
	{
		FingerCurl* fingers = dynamic_cast<FingerCurl*>(component);
		if (fingers && fingers->mRole == role) return fingers;
	}
	return nullptr;
}

/**
 * @details
 * - 指定された強さを今回のポーズ計算で消費する。ゲーム内の時間が止まっている間は現在の強さを保つ。
 * - このフレームの指定が無ければ、次の指定に備えて補間を初期化し、クリップの指に戻す。
 * - ゲームの時間が進む場合は、最後に表示した強さから新しい強さまで補間する。
 */
void FingerCurl::UpdateStrength(const PoseModifierContext& context)
{
	// エディターの Pause 中はフレーム番号が進まないため、受け取った値もポーズ計算ごとに消費する。
	const std::optional<FingerCurl::Submission> pending = std::exchange(mPending, std::nullopt);
	const uint64_t frame = Time::GetFrameNumber();
	if (context.isRuntime)
	{
		// ゲームの時間が止まっているときと同じフレームで姿勢を作り直すときは、指の補間を進めない。
		if (context.deltaTime <= 0.0f || mEvaluatedRuntimeFrame == frame) return;
		mEvaluatedRuntimeFrame = frame;
	}
	if (!pending || pending->frame != frame)
	{
		mStrength = mBlendFrom = mTargetStrength = mBlendElapsed = 0.0f;
		return;
	}
	if (!context.isRuntime) return;

	if (pending->strength != mTargetStrength)
	{
		// 切り替えの途中でも、直前に表示した指の曲がり方から続ける。
		mBlendFrom = mStrength;
		mTargetStrength = pending->strength;
		mBlendElapsed = 0.0f;
	}
	if (mSwitchBlendTime <= 0.0f)
	{
		mStrength = mTargetStrength;
		return;
	}
	mBlendElapsed = (std::min)(mBlendElapsed + context.deltaTime, mSwitchBlendTime);
	mStrength = std::lerp(mBlendFrom, mTargetStrength, mBlendElapsed / mSwitchBlendTime);
}

/**
 * @details
 * - ゲーム用の強さを更新し、エディターで試している場合は表示にだけ試しの強さを使う。
 * - 指のボーンを探し、手の子孫として解決できない役割は除く。
 * - 指の付け根から順にローカルの回転を作り、そのボーンから先へ反映する。
 */
void FingerCurl::ModifyPose(PoseModifierContext& context)
{
	UpdateStrength(context);
	float strength = mStrength;
	if (!context.isRuntime && mIsPreviewEnabled) strength = mPreviewStrength;
	if (context.isRuntime && strength <= 0.0f) return;

	const bool isRight = mRole == LimbRole::RightArm;
	const HumanBone handRole = isRight ? HumanBone::RightHand : HumanBone::LeftHand;
	const int hand = FindRoleNode(context, handRole);
	for (std::size_t index = 0; index < FingerDefinitions.size(); ++index)
	{
		const FingerDefinition& definition = FingerDefinitions[index];
		const std::array<HumanBone, 3>& roles = isRight ? definition.right : definition.left;
		const FingerCurl::FingerSettings& settings = mFingers[index];
		const float axisLengthSquared = settings.localAxis.LengthSquared();
		const bool canRotate = strength > 0.0f && std::isfinite(axisLengthSquared) && axisLengthSquared > MathUtility::ZeroEpsilon;
		Vector3 axis = settings.localAxis;
		// 最大角度と強さから求めた角度をそのまま使えるよう、指の回転軸を単位ベクトルにする。
		if (canRotate) axis /= std::sqrt(axisLengthSquared);
		const std::array angles{settings.maxAngles.x, settings.maxAngles.y, settings.maxAngles.z};

		for (std::size_t section = 0; section < roles.size(); ++section)
		{
			const int node = FindRoleNode(context, roles[section]);
			const bool isMissing = !IsBelowHand(context.mesh, node, hand);
			mMissingRoles.set(index * roles.size() + section, isMissing);
			if (isMissing || !canRotate || angles[section] == 0.0f) continue;

			const Matrix& jointToRoot = context.nodePose[node];
			const float determinant = jointToRoot.Determinant();
			// ゼロスケールのボーンはローカル空間へ変換できないため、その節の回転を省く。
			if (determinant == 0.0f || !std::isfinite(determinant)) continue;
			const Matrix localRotation = Matrix::CreateFromAxisAngle(axis, DirectX::XMConvertToRadians(angles[section] * strength));
			// ルート空間から節のローカル空間へ戻して回し、子孫にも同じ変換を伝える。
			const Matrix rotationInRoot = jointToRoot.Invert() * localRotation * jointToRoot;
			context.mesh.TransformNodeSubtree(node, rotationInRoot, context.nodePose);
		}
	}
	if (strength > 0.0f && mMissingRoles.any() && !mWarnedMissingRoles)
	{
		std::cerr << "FingerCurl: " << mOwner->GetName() << " の " << EnumUtility::GetName(mRole)
			<< " で手の下に見つからない指のボーンを省きました。\n";
		mWarnedMissingRoles = true;
	}
}

/**
 * @details
 * - 保存設定と、ポーズ表示だけに使う握る強さのスライダーを出す。
 * - 手の下に対応するボーンを特定できなかった役割を表示する。
 */
void FingerCurl::DebugComponent()
{
	Component::DebugComponent();
	ImGui::Checkbox("握る強さをプレビュー", &mIsPreviewEnabled);
	ImGui::SliderFloat("プレビューの強さ", &mPreviewStrength, 0.0f, 1.0f, "%.2f");
	for (std::size_t index = 0; index < FingerDefinitions.size(); ++index)
	{
		const FingerDefinition& definition = FingerDefinitions[index];
		const std::array<HumanBone, 3>& roles = mRole == LimbRole::RightArm ? definition.right : definition.left;
		for (std::size_t section = 0; section < roles.size(); ++section)
		{
			if (mMissingRoles.test(index * roles.size() + section))
			{
				ImGui::TextDisabled("%s: 手の下にボーンを特定できません", EnumUtility::GetName(roles[section]));
			}
		}
	}
}
