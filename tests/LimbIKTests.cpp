#include "Asset/AssetRegistry.h"
#include "CameraComponent.h"
#include "MeshRenderer.h"
#include "Physics/MathUtility.h"
#include "StaticMesh.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Item/LighterItem.h"
#include "LightComponent.h"
#include "Component/Player/PlayerAnimator.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Item/BottleItem.h"
#include "Component/Player/PlayerMover.h"
#include "ComponentFactory.h"
#include "InputAction.h"
#include "GameObject.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "WeaponHitboxFixture.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "SceneManager.h"
#include "SkeletalMesh.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Animation/FingerCurl.h"
#include "Animation/LimbIK.h"
#include "Animation/LookAtIK.h"
#include "System/Animation/HumanoidRig.h"
#include "Prefab/PrefabUtility.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include "RenderTestSupport.h"
#include "DebugDraw.h"
#include "DebugDrawSettings.h"
#include <ScreenGrab.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

/** @brief 手持ちアイテムのテストで、キーボードやゲームパッドの操作を再現する値をまとめる */
namespace
{
	bool aimItemPressed = false; ///< 構えボタンを押している間だけ true
	bool useItemTriggered = false; ///< 右手のアイテムを使う入力が発生したフレームか
	bool toggleLighterTriggered = false; ///< ライターを点火・消火する入力が発生したフレームか
	int useItemReads = 0; ///< 右手用アクションの問い合わせ回数
	int toggleLighterReads = 0; ///< 左手用アクションの問い合わせ回数
}

// テスト中のGameViewへ実際のキー入力を送らず、Play側の押下イベントだけをPlayerInventoryに渡す。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Pressed(Action action)
{
	return sIsEnabled && sCurrentActionMap == ActionMap::Player && action == Action::AimItem && aimItemPressed;
}
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return {0.0f, 0.0f}; }

/**
 * @details
 * - Playの入力が有効な場合だけ、左右それぞれのアクションを問い合わせた回数を数える。
 * - 同じフレームで再度読み出したときも同じ値を返し、呼び出し側が押下イベントを一度だけ処理するか確認できるようにする。
 */
bool InputAction::Triggered(Action action)
{
	if (!sIsEnabled || sCurrentActionMap != ActionMap::Player) return false;
	switch (action)
	{
		case Action::UseItem:
			++useItemReads;
			return useItemTriggered;
		case Action::ToggleLighter:
			++toggleLighterReads;
			return toggleLighterTriggered;
		default:
			return false;
	}
}

/** @brief クリップ、最終ポーズ、手持ちアイテムの回帰テストをまとめる */
namespace
{
	// ゲーム内の長さは、Blenderで測ったメートルの16.94倍（Wardenの縮尺0.1694 × モデルの単位cm）。
	constexpr float UnitsPerMeter = 16.94f;

	// 位置の許容誤差（ゲーム内の単位）。設計書の完了条件（目標から0.3以内）よりずっと小さくし、
	// 回転の中心や掛ける順番を間違えたときのずれを見逃さないようにする。実測の誤差は0.0002ほどなので、floatの誤差では超えない。
	constexpr float PositionTolerance = 0.01f;

	// 手の向きの許容誤差（度）。手の向きを戻し忘れると、手首を10 cm下げただけで約18°傾くため、それとはっきり見分けられる大きさにする。
	constexpr float HandAngleToleranceDegrees = 0.5f;

	// 前腕から見たforearm_twist.Lの行列の要素の許容誤差。実測の差は0.00001ほど。
	constexpr float RelativeMatrixTolerance = 1.0e-3f;

	// 覗き込みで左手を壁についている時間（1.35～3.93秒）の中ほど。
	constexpr float ContactTimeSeconds = 2.5f;
	// 覗き込みクリップの長さ。再生位置は進行率で指定するため、秒数をこの長さで割って渡す。
	constexpr float PeekClipSeconds = 4.8f;

	/** @brief 腕のIKの結果を確かめるために読み取る、描画後のボーンのトランスフォーム */
	struct ArmPose
	{
		Vector3 shoulder;
		Vector3 elbow;
		Vector3 wrist;
		Vector3 head;
		Matrix forearm;
		Matrix forearmTwist;
		Matrix hand;
	};

	/**
	 * @brief 最後に計算したポーズから、ノードのワールド行列を読み取る
	 * @param animator ポーズを取得する Animator
	 * @param nodeName ノード名
	 * @return ノード空間からワールド空間への変換行列
	 */
	Matrix GetNodeMatrix(const Animator& animator, const char* nodeName)
	{
		Matrix nodeToWorld;
		Require(animator.TryGetNodeWorldMatrix(nodeName, nodeToWorld), std::string("The model must have the node ") + nodeName);
		return nodeToWorld;
	}

	/**
	 * @brief 最終ポーズからボーンの親に対するローカル行列を読み取る
	 * @param animator ポーズを取得する Animator
	 * @param node 対象のボーン名
	 * @param parent 親のボーン名
	 * @return 親のボーン空間を基準にしたトランスフォーム
	 */
	Matrix GetLocalBoneMatrix(const Animator& animator, const char* node, const char* parent)
	{
		// 親のワールド行列の逆を掛け、腕や体の補正から切り離してボーン自身のトランスフォームを取得する。
		return GetNodeMatrix(animator, node) * GetNodeMatrix(animator, parent).Invert();
	}

	/**
	 * @brief 最後に計算した左腕と頭のポーズを読み取る
	 * @param animator Wardenのポーズを計算する Animator
	 * @return 読み取ったポーズ。位置は各ボーンの付け根（行列の平行移動の成分）
	 */
	ArmPose CaptureArmPose(const Animator& animator)
	{
		ArmPose pose;
		pose.shoulder = GetNodeMatrix(animator, "upper_arm.L").Translation();
		pose.forearm = GetNodeMatrix(animator, "forearm.L");
		pose.elbow = pose.forearm.Translation();
		pose.forearmTwist = GetNodeMatrix(animator, "forearm_twist.L");
		pose.hand = GetNodeMatrix(animator, "hand.L");
		pose.wrist = pose.hand.Translation();
		pose.head = GetNodeMatrix(animator, "head").Translation();
		return pose;
	}

	/**
	 * @brief このフレームで左手首をクリップでの位置からずらす量を LimbIK に渡す
	 * @param actor 腕の補正を受ける GameObject
	 * @param offset 手首をずらす量（ワールド空間）
	 * @param weight ずらす割合
	 */
	void RequestWristOffset(GameObject& actor, const Vector3& offset, float weight)
	{
		LimbIK* limb = LimbIK::Find(actor, LimbRole::LeftArm);
		Require(limb != nullptr, "Left-arm LimbIK");
		LimbIKRequest request;
		request.space = LimbIKTargetSpace::ClipHandOffset;
		request.wristOffset = offset;
		request.weight = weight;
		request.requester = actor.GetComponent<Animator>();
		limb->Request(request);
	}

	/**
	 * @brief 腕のIKを指定して1回描画し、そのポーズを読み取る
	 *
	 * 腕の指定はLateUpdateで使われるため、時刻の更新とポーズの計算の間に渡す。
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param wristOffset 手首をずらす量（ワールド空間）
	 * @param weight ずらす量に掛ける割合
	 * @return IKを掛けた後のポーズ
	 */
	ArmPose DrawWithLimbIK(
		SkeletalMeshRenderer& meshRenderer,
		Renderer& renderer,
		const Vector3& wristOffset,
		float weight)
	{
		Animator* animator = meshRenderer.GetOwner()->GetComponent<Animator>();
		StepRuntime(animator, 0.0f);
		RequestWristOffset(*meshRenderer.GetOwner(), wristOffset, weight);
		animator->LateUpdateRuntime(1.0f / 60.0f);
		meshRenderer.Draw(&renderer);
		return CaptureArmPose(*animator);
	}

	/**
	 * @brief 腕のIKを指定せずに1回描画し、そのポーズを読み取る
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @return アニメーションのままのポーズ
	 */
	ArmPose DrawWithoutLimbIK(SkeletalMeshRenderer& meshRenderer, Renderer& renderer)
	{
		Animator* animator = meshRenderer.GetOwner()->GetComponent<Animator>();
		StepRuntime(animator, 0.0f);
		animator->LateUpdateRuntime(1.0f / 60.0f);
		meshRenderer.Draw(&renderer);
		return CaptureArmPose(*animator);
	}

	/**
	 * @brief 一時的なボーンマッピングを渡し、配布モデルの保存済みボーンマッピングを変更せずにポーズを計算する
	 * @details
	 * - クリップのポーズをコピーし、指定されたボーンマッピングで左腕の補正を掛ける。
	 * - 補正結果を描画と同じワールド空間へ移して返す。
	 * @param meshRenderer モデルを描画するコンポーネント
	 * @param renderer 描画先
	 * @param rig 今回の計算だけに使うボーンマッピング
	 * @param offset クリップからずらす量
	 * @return ノード番号を添字とするワールド行列
	 */
	std::vector<Matrix> EvaluateWithRig(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const HumanoidRig& rig,
		const Vector3& offset)
	{
		DrawWithoutLimbIK(meshRenderer, renderer);
		GameObject& owner = *meshRenderer.GetOwner();
		Animator* animator = owner.GetComponent<Animator>();
		std::vector<Matrix> nodePose = *animator->GetFinalPose();
		const SkeletalMesh& mesh = *meshRenderer.GetMesh();
		RequestWristOffset(owner, offset, 1.0f);
		PoseModifierContext context{nodePose, mesh, &rig, animator->GetPoseRenderWorldMatrix(), 1.0f / 60.0f, true};
		LimbIK::Find(owner, LimbRole::LeftArm)->ModifyPose(context);
		// 描画と同じ配置で比較するため、モデルのルート空間からワールド空間へそろえる。
		const Matrix rootToWorld = mesh.GetGlobalInverse() * context.modelToWorld;
		for (Matrix& node : nodePose) node *= rootToWorld;
		return nodePose;
	}

	/**
	 * @brief 2つの行列の要素の差の最大値を求める
	 * @param a 比べる行列
	 * @param b 比べる行列
	 * @return 16要素の差の絶対値のうち最大のもの
	 */
	float CalculateMaxElementDifference(const Matrix& a, const Matrix& b)
	{
		float maxDifference = 0.0f;
		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				maxDifference = (std::max)(maxDifference, std::fabs(a.m[row][column] - b.m[row][column]));
			}
		}
		return maxDifference;
	}

	/**
	 * @brief 2つのワールド行列で、ボーンの向きがどれだけ違うかを度で求める
	 *
	 * 行列の1～3行目はボーンのローカルのX・Y・Z軸がワールドでどちらを向くかを表す。
	 * 3本の軸それぞれの向きの違いを比べ、いちばん大きい角度を返す。
	 * @param before 比べる前の行列
	 * @param after 比べた後の行列
	 * @return 3本の軸の角度の差のうち最大のもの（度）
	 */
	float CalculateAxisAngleDegrees(const Matrix& before, const Matrix& after)
	{
		const Vector3 beforeAxes[] = { before.Right(), before.Up(), before.Backward() };
		const Vector3 afterAxes[] = { after.Right(), after.Up(), after.Backward() };
		float maxAngle = 0.0f;
		for (int axis = 0; axis < 3; ++axis)
		{
			// モデルの縮尺で軸の長さが1ではないため、向きだけを比べられるよう単位ベクトルにそろえる。
			Vector3 beforeAxis = beforeAxes[axis];
			Vector3 afterAxis = afterAxes[axis];
			beforeAxis.Normalize();
			afterAxis.Normalize();
			// 誤差で1をわずかに超えるとacosが不正値を返すため、定義域へ収める。
			const float cosine = std::clamp(beforeAxis.Dot(afterAxis), -1.0f, 1.0f);
			maxAngle = (std::max)(maxAngle, DirectX::XMConvertToDegrees(std::acos(cosine)));
		}
		return maxAngle;
	}

	/**
	 * @brief ツイストボーンと前腕がバインドポーズからどれだけ異なる回転をしたか求める
	 * @param twistInForearm ツイストボーンを前腕の座標系で表した現在の行列
	 * @param inverseTwistBind ツイストボーンのバインド行列の逆行列
	 * @param forearmBind 前腕のバインド行列
	 * @return スキニングに効く2本の変形の差（度）
	 */
	float CalculateDeformationAngleDegrees(const Matrix& twistInForearm, const Matrix& inverseTwistBind, const Matrix& forearmBind)
	{
		// バインド時の相対ポーズを打ち消して、頂点の変形に効く回転の差だけを残す。
		const Matrix difference = inverseTwistBind * twistInForearm * forearmBind;
		Vector3 xAxis = difference.Right();
		Vector3 yAxis = difference.Up();
		Vector3 zAxis = difference.Backward();
		// 回転のトレースを使うため、縮尺を除いて各軸を単位長にする。
		xAxis.Normalize();
		yAxis.Normalize();
		zAxis.Normalize();
		// 回転のトレースは 1 + 2cos(角度)。丸め誤差でacosの定義域から外れないようにする。
		const float cosine = std::clamp((xAxis.x + yAxis.y + zAxis.z - 1.0f) * 0.5f, -1.0f, 1.0f);
		return DirectX::XMConvertToDegrees(std::acos(cosine));
	}

	/**
	 * @brief 左右のツイストボーンがクリップ自体の回転で前腕に追従することを確かめる
	 * @param meshRenderer 覗き込みクリップを設定したWardenの描画コンポーネント
	 * @param renderer ポーズを確定するための描画に使うRenderer
	 * @param mesh バインドポーズを読み取るWardenのモデル
	 */
	void TestAnimatedForearmTwist(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const SkeletalMesh& mesh)
	{
		Animator* playback = meshRenderer.GetOwner()->GetComponent<Animator>();
		constexpr float SampleTimes[] = { 0.3f, 0.8f, 1.35f, 2.0f, 2.5f, 3.2f, 3.93f, 4.4f };
		// 手首側を自然にひねる既存クリップの差はおよそ10～14°。回転キーの欠落による大きなずれを区別する。
		constexpr float DeformationToleranceDegrees = 15.0f;
		bool allSamplesPassed = true;
		for (const char* side : { ".L", ".R" })
		{
			const std::string forearmName = std::string("forearm") + side;
			const std::string twistName = std::string("forearm_twist") + side;
			const int forearmIndex = mesh.FindNodeIndex(forearmName);
			const int twistIndex = mesh.FindNodeIndex(twistName);
			Require(forearmIndex >= 0 && twistIndex >= 0, "Warden must have both forearm bind matrices");
			const Matrix inverseTwistBind = mesh.GetBindNodeMatrix(twistIndex).Invert();
			const Matrix forearmBind = mesh.GetBindNodeMatrix(forearmIndex);

			float maxAngle = 0.0f;
			float maxAngleTime = SampleTimes[0];
			// 手を伸ばす・支える・離す場面を通して、IKを指定しなくても追従するか調べる。
			for (const float sampleTime : SampleTimes)
			{
				playback->SetAnimationPhase(sampleTime / PeekClipSeconds);
				StepRuntime(playback, 0.0f);
				meshRenderer.GetOwner()->LateUpdateEditor(0.0f);
				meshRenderer.Draw(&renderer);
				const Matrix twistInForearm = GetNodeMatrix(*playback, twistName.c_str())
					* GetNodeMatrix(*playback, forearmName.c_str()).Invert();
				const float angle = CalculateDeformationAngleDegrees(twistInForearm, inverseTwistBind, forearmBind);
				if (angle > maxAngle)
				{
					maxAngle = angle;
					maxAngleTime = sampleTime;
				}
				allSamplesPassed &= angle <= DeformationToleranceDegrees;
			}
			std::cout << twistName << " maximum animated deformation difference: " << maxAngle
				<< " degrees at " << maxAngleTime << " seconds\n";
		}
		Require(allSamplesPassed, "Animated forearm twist must stay within 15 degrees of the forearm on both arms");
	}

	/**
	 * @brief 上腕と前腕の長さが、アニメーションのポーズと同じかを確かめる
	 * @param animated アニメーションのままのポーズ
	 * @param solved IKを掛けた後のポーズ
	 * @param label 失敗時のメッセージに付ける場面の名前
	 */
	void RequireSameBoneLengths(const ArmPose& animated, const ArmPose& solved, const std::string& label)
	{
		// IKはボーンを回すだけなので、関節どうしの距離は変わらない。変わっていれば回転の中心を間違えている。
		Require(std::fabs((solved.elbow - solved.shoulder).Length() - (animated.elbow - animated.shoulder).Length()) <= PositionTolerance,
			label + ": the upper arm must keep its length");
		Require(std::fabs((solved.wrist - solved.elbow).Length() - (animated.wrist - animated.elbow).Length()) <= PositionTolerance,
			label + ": the forearm must keep its length");
	}

	/**
	 * @brief 手首をずらすと、ボーンの長さと肩・頭の位置を保ったまま、手首がずらした分だけ動くことを確かめる
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestWristFollowsOffset(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		// 天板の高さが2（約12 cm）違う家具に合わせる場面。
		const Vector3 offset(0.0f, -2.0f, 0.0f);
		const ArmPose solved = DrawWithLimbIK(meshRenderer, renderer, offset, 1.0f);
		const float wristError = (solved.wrist - (animated.wrist + offset)).Length();
		std::cout << "Wrist error after moving down 2: " << wristError << '\n';
		Require(wristError <= PositionTolerance, "The wrist must move by the offset");
		RequireSameBoneLengths(animated, solved, "Offset down");

		// 腕のIKは肩より先だけを回すため、肩と頭は動かない。動いていれば回すボーンの範囲を間違えている。
		Require((solved.shoulder - animated.shoulder).Length() <= PositionTolerance, "The shoulder must stay");
		Require((solved.head - animated.head).Length() <= PositionTolerance, "The head must stay");
	}

	/**
	 * @brief ウェイトに比例して手首が動くことを確かめる
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestWeightScalesOffset(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		const Vector3 offset(0.0f, -2.0f, 0.0f);
		const ArmPose zeroWeight = DrawWithLimbIK(meshRenderer, renderer, offset, 0.0f);
		Require((zeroWeight.wrist - animated.wrist).Length() <= PositionTolerance, "Weight 0 must keep the animated wrist");

		// 呼ぶ側はウェイトを0から1へ滑らかに変えて手を伸ばすため、途中のウェイトでは目標も途中の位置になる必要がある。
		const ArmPose halfWeight = DrawWithLimbIK(meshRenderer, renderer, offset, 0.5f);
		Require((halfWeight.wrist - (animated.wrist + offset * 0.5f)).Length() <= PositionTolerance, "Weight 0.5 must move the wrist halfway");
		RequireSameBoneLengths(animated, halfWeight, "Half weight");
	}

	/**
	 * @brief forearm_twist.Lが前腕と一緒に回り、前腕のスキンが裂けないことを確かめる
	 *
	 * forearm_twist.Lは上腕の子なので、前腕の回転は個別に掛けないと伝わらない。
	 * 付け根が肘にあると、掛け忘れても付け根の位置は変わらないため、位置ではなく前腕から見た行列で比べる。
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestForearmTwistFollowsForearm(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		const ArmPose solved = DrawWithLimbIK(
			meshRenderer, renderer, Vector3(0.0f, -0.10f * UnitsPerMeter, 0.0f), 1.0f);

		// 「ツイストボーンのワールド行列 × 前腕のワールド行列の逆」は、ツイストボーンを前腕の空間で表した行列になる。
		// 前腕と一緒に回っていれば、この行列はIKの前後で変わらない。
		const Matrix animatedTwistInForearm = animated.forearmTwist * animated.forearm.Invert();
		const Matrix solvedTwistInForearm = solved.forearmTwist * solved.forearm.Invert();
		const float difference = CalculateMaxElementDifference(animatedTwistInForearm, solvedTwistInForearm);
		std::cout << "forearm_twist.L root distance from the elbow: " << (animated.forearmTwist.Translation() - animated.elbow).Length()
			<< ", difference in the forearm space: " << difference << '\n';
		Require(difference <= RelativeMatrixTolerance, "forearm_twist.L must rotate together with the forearm");

		// この比べ方で掛け忘れを本当に見つけられることを確かめるため、ツイストボーンを使わない設定では行列が変わることも確かめる。
		// 許容誤差の10倍を目安にし、誤差ではなく回し忘れによる差だと言える大きさであることを求める。
		const Animator* animator = meshRenderer.GetOwner()->GetComponent<Animator>();
		HumanoidRig withoutFollower = *animator->GetHumanoidRig();
		withoutFollower.ClearNodeName(HumanBone::LeftLowerArmTwist);
		const std::vector<Matrix> unfollowed = EvaluateWithRig(meshRenderer, renderer, withoutFollower, Vector3(0.0f, -0.10f * UnitsPerMeter, 0.0f));
		const SkeletalMesh& mesh = *meshRenderer.GetMesh();
		const Matrix& twist = unfollowed.at(mesh.FindNodeIndex("forearm_twist.L"));
		const Matrix& forearm = unfollowed.at(mesh.FindNodeIndex("forearm.L"));
		const float unfollowedDifference =
			CalculateMaxElementDifference(animatedTwistInForearm, twist * forearm.Invert());
		std::cout << "Difference when forearm_twist.L is not rotated: " << unfollowedDifference << '\n';
		Require(unfollowedDifference > RelativeMatrixTolerance * 10.0f, "Skipping forearm_twist.L must be detectable in the forearm space");
	}

	/**
	 * @brief 手首を動かしても、手の向きはアニメーションでのワールドの向きのままになることを確かめる
	 *
	 * 掌を家具の天板に平らにつけたままにするため、IKは最後に手から先の向きを戻している。
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestHandKeepsAnimatedOrientation(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		const ArmPose solved = DrawWithLimbIK(
			meshRenderer, renderer, Vector3(0.0f, -0.10f * UnitsPerMeter, 0.0f), 1.0f);
		const float handAngle = CalculateAxisAngleDegrees(animated.hand, solved.hand);
		std::cout << "Hand angle after moving down 10 cm: " << handAngle << " degrees\n";
		Require(handAngle <= HandAngleToleranceDegrees, "The hand must keep its animated world orientation");
	}

	/**
	 * @brief 届かない目標では、腕を伸ばしてよい長さで止まり、目標の方向へは伸ばすことを確かめる
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestUnreachableTargetStopsAtReachLimit(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		// 高さ0.70 mの机のように、覗き込みクリップの手の位置から60 cm下は腕だけでは届かない。
		const Vector3 offset(0.0f, -0.60f * UnitsPerMeter, 0.0f);
		const ArmPose solved = DrawWithLimbIK(meshRenderer, renderer, offset, 1.0f);
		RequireSameBoneLengths(animated, solved, "Unreachable target");

		const float armLength = (animated.elbow - animated.shoulder).Length() + (animated.wrist - animated.elbow).Length();
		const float reach = (solved.wrist - solved.shoulder).Length();
		Require(std::fabs(reach - armLength * 0.97f) <= PositionTolerance, "An unreachable target must stop at maxReachRatio");

		// 届かなくても目標の方向へは伸ばすため、肩から見た手首の向きは目標の向きと一致する。
		// 距離の違いを除いて向きだけを比べるよう、どちらも単位ベクトルにそろえる。
		Vector3 targetDirection = animated.wrist + offset - animated.shoulder;
		targetDirection.Normalize();
		Vector3 wristDirection = solved.wrist - solved.shoulder;
		wristDirection.Normalize();
		// 単位ベクトルどうしのDot積は、なす角の余弦になる。0.9999は約0.8°に当たり、floatの誤差よりは大きく、
		// 目標と違う方向へ伸ばした場合（数度以上ずれる）よりは十分小さい。
		constexpr float MinDirectionCosine = 0.9999f;
		Require(targetDirection.Dot(wristDirection) >= MinDirectionCosine, "A clamped wrist must stay in the direction of the target");
	}

	/**
	 * @brief 手首をずらす指定が一度のポーズ計算にだけ適用され、次の計算で指定しなければアニメーションのポーズに戻ることを確かめる
	 *
	 * 覗き込みが割り込みで止まったときに、手が家具へ伸びたまま残らないための仕様。
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestRequestLastsOneSkinning(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		DrawWithLimbIK(meshRenderer, renderer, Vector3(0.0f, -2.0f, 0.0f), 1.0f);
		const ArmPose next = DrawWithoutLimbIK(meshRenderer, renderer);
		Require((next.wrist - animated.wrist).Length() <= PositionTolerance, "The arm must return to the animation when no clip-hand request is submitted");
	}

	/**
	 * @brief ボーンが見つからない設定では、腕をアニメーションのままにすることを確かめる
	 *
	 * 特にforearm_twist.Lが見つからないまま前腕だけを回すと肘のあたりが裂けるため、そのときも腕を動かさない。
	 * @param meshRenderer Wardenの描画コンポーネント
	 * @param renderer 描画に使うRenderer
	 * @param animated アニメーションのままのポーズ
	 */
	void TestMissingBoneKeepsAnimation(SkeletalMeshRenderer& meshRenderer, Renderer& renderer, const ArmPose& animated)
	{
		const Animator* animator = meshRenderer.GetOwner()->GetComponent<Animator>();
		const std::shared_ptr<const HumanoidRig> rig = animator->GetHumanoidRig();
		const int handIndex = meshRenderer.GetMesh()->FindNodeIndex("hand.L");
		const Vector3 offset(0.0f, -2.0f, 0.0f);
		HumanoidRig missingHand = *rig;
		missingHand.SetNodeName(HumanBone::LeftHand, "missing_hand");
		const std::vector<Matrix> withoutHand = EvaluateWithRig(meshRenderer, renderer, missingHand, offset);
		Require((withoutHand.at(handIndex).Translation() - animated.wrist).Length() <= PositionTolerance,
			"A missing hand bone must keep the animated arm");

		HumanoidRig missingFollower = *rig;
		missingFollower.SetNodeName(HumanBone::LeftLowerArmTwist, "missing_twist");
		const std::vector<Matrix> withoutFollower = EvaluateWithRig(meshRenderer, renderer, missingFollower, offset);
		Require((withoutFollower.at(handIndex).Translation() - animated.wrist).Length() <= PositionTolerance,
			"A missing follower bone must keep the animated arm");
	}

	/**
	 * @brief ゲームと同じ縮尺で鉈とデバッグ図形を重ね、振りの途中の照合用画像を残す
	 * @details
	 * - 刃の位置にカメラを合わせて、Wardenのモデルを描く
	 * - AIのデバッグ描画を重ね、同じ描画先を画像に保存する
	 * @param renderer 描画先
	 * @param actor 描画するWarden
	 * @param weapon 表示する鉈の判定
	 * @param blade このポーズでの刃元と刃先
	 * @param filename テストの出力先に保存する画像名
	 */
	void CaptureWeaponPose(Renderer& renderer, GameObject& actor, WeaponHitbox& weapon,
		const DirectX::BoundingOrientedBox& blade, const wchar_t* filename)
	{
		// 刃の向きが違うポーズでも全体が見えるよう、同じ方向から刃の長さを基準に撮る。
		const Vector3 center = Vector3(blade.Center);
		const Vector3 eye = center + Vector3(0.7f, 0.18f, -0.8f) * (Vector3(blade.Extents).Length() * 5.0f);
		Matrix view = DirectX::XMMatrixLookAtLH(eye, center, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV4, 16.0f / 9.0f, 0.1f, 1000.0f);
		renderer.BeginScenePass();
		renderer.SetViewMatrix(&view);
		renderer.SetProjectionMatrix(&projection);
		LightConstantBuffer lights{};
		lights.cameraPosition = eye;
		lights.ambientColor = Vector3(0.8f, 0.8f, 0.8f);
		renderer.SetLightData(lights);
		actor.Draw(&renderer);
		renderer.ApplyPostProcess(false);

		const bool enabled = DebugDrawSettings::IsEnabled();
		DebugDrawSettings::SetEnabled(true);
		// 初期設定ではグリッドのノード以外のカテゴリが非表示なので、刃の判定が属するカテゴリを撮影の間だけ表示する。
		const DebugDrawCategory weaponCategory = weapon.GetDebugDrawCategory();
		const bool weaponCategoryEnabled = DebugDrawSettings::IsCategoryEnabled(DebugView::Scene, weaponCategory);
		DebugDrawSettings::SetCategoryEnabled(DebugView::Scene, weaponCategory, true);
		DebugDrawSettings::BeginView(DebugView::Scene);
		DebugDraw::BeginViewPass();
		renderer.BeginDrawDebugPass();
		{
			DebugDraw::ScopedCategory category(weapon.GetDebugDrawCategory());
			weapon.DrawDebug(&renderer);
		}
		DebugDraw::DrawDebugPrimitive(&renderer);
		DebugDraw::EndViewPass();
		DebugDrawSettings::EndView();
		DebugDrawSettings::SetCategoryEnabled(DebugView::Scene, weaponCategory, weaponCategoryEnabled);
		DebugDrawSettings::SetEnabled(enabled);
		const std::filesystem::path path = std::filesystem::current_path().parent_path() / "x64" / "LimbIKTests" / filename;
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), GetBoundTarget().Get(),
			GUID_ContainerFormatPng, path.c_str())), "Save Warden and its inactive hitbox");
	}

	/**
	 * @brief 配布する振り下ろし区間を再保存し、実際の鉈の表示が開始と終了で切り替わることを確かめる
	 * @details
	 * - 元のイベント表を本番の保存処理に通し、読み戻した秒・長さと各キーの値を比較する
	 * - 選定したtickの直前・区間内・終了で描画し、表示とクリップ秒が一致することを確かめる
	 * @param renderer 描画先
	 * @param actor Wardenのモデルを持つ所有者
	 * @param animator 実クリップをシークする Animator
	 * @param weapon 刃の表示を確認する判定コンポーネント
	 * @param clip 配布データから復元した攻撃クリップ
	 */
	void TestWardenAttackRange(Renderer& renderer, GameObject& actor, Animator& animator,
		WeaponHitbox& weapon, const AnimationClip& clip)
	{
		const std::optional<AnimationTimeRange>& range = clip.events->GetHitboxRange();
		Require(range.has_value(), "Shipped downswing interval");
		const int startTick = AnimationEventEditor::SecondsToTick(range->start, clip);
		const int endTick = AnimationEventEditor::SecondsToTick(range->end, clip);
		const int middleTick = (startTick + endTick) / 2;
		// 配布カーブを通した再生時刻で、赤い箱がモーションの区間と一緒に進むことを確かめる。
		const float duration = static_cast<float>(clip.GetDurationSeconds());
		const std::optional<TimeCurve>& curve = clip.events->GetTimeCurve();
		Require(curve.has_value(), "Warden uses the attack time curve");
		animator.SetAnimationPhase(0.0f);
		int activeFrames = 0;
		for (int frame = 1; frame <= static_cast<int>(std::ceil(duration * 60.0f)); ++frame)
		{
			StepRuntime(actor, 1.0f / 60.0f);
			actor.LateUpdateRuntime();
			actor.Draw(&renderer);
			const PosedClipTime& pose = animator.GetPoseRecord().currentClipTime.value();
			const float seconds = curve->Evaluate(pose.playbackTime / duration) * duration;
			DirectX::BoundingOrientedBox blade;
			bool active = false;
			Require(weapon.TryGetDisplayBox(blade, active) && active == (seconds >= range->start && seconds < range->end),
				"Debug box follows the drawn, curved clip time");
			if (active) ++activeFrames;
		}
		const float windowStart = curve->InverseEvaluate(range->start / duration) * duration;
		const float windowEnd = curve->InverseEvaluate(range->end / duration) * duration;
		Require(std::abs(activeFrames - (windowEnd - windowStart) * 60.0f) <= 1.0f, "Real hit window matches configured curve");
		std::cout << "Warden hit window: " << windowStart << " to " << windowEnd << " s, " << activeFrames << " frames at 60 Hz\n";
		const std::filesystem::path copy = std::filesystem::path("../x64/LimbIKTests/overhead-roundtrip.events.json");
		std::filesystem::copy_file(clip.events->GetFilePath(), copy, std::filesystem::copy_options::overwrite_existing);
		const nlohmann::json original = nlohmann::json::parse(std::ifstream(copy));
		AnimationEventTable roundTrip(copy.generic_string(), static_cast<float>(clip.GetDurationSeconds()));
		Require(roundTrip.Load() && roundTrip.Save() && roundTrip.Load() &&
			nlohmann::json::parse(std::ifstream(copy)).at("Events") == original.at("Events") &&
			roundTrip.GetTimeCurve() && roundTrip.GetTimeCurve()->GetKeys().size() == curve->GetKeys().size() &&
			roundTrip.GetHitboxRange() && roundTrip.GetHitboxRange()->start == range->start &&
			roundTrip.GetHitboxRange()->end == range->end, "Read-save-read of the shipped attack interval");
		for (size_t i = 0; i < curve->GetKeys().size(); ++i)
		{
			const TimeCurveKey& restored = roundTrip.GetTimeCurve()->GetKeys()[i];
			const TimeCurveKey& originalKey = curve->GetKeys()[i];
			Require(restored.playbackProgress == originalKey.playbackProgress && restored.clipProgress == originalKey.clipProgress,
				"Read-save-read of curve keys");
		}
		for (int tick : {startTick - 1, startTick, middleTick, endTick - 1, endTick})
		{
			const float seconds = AnimationEventEditor::TickToSeconds(tick, clip);
			animator.SetAnimationPhase(seconds / static_cast<float>(clip.GetDurationSeconds()));
			actor.LateUpdateEditor(0.0f);
			actor.Draw(&renderer);
			DirectX::BoundingOrientedBox blade;
			bool active = false;
			Require(weapon.TryGetDisplayBox(blade, active) && active == (startTick <= tick && tick < endTick),
				"Only the half-open downswing must be active at tick " + std::to_string(tick));
			if (tick == middleTick) CaptureWeaponPose(renderer, actor, weapon, blade, L"warden-swing-active.png");
		}
	}

	/**
	 * @brief 表示だけの鉈と、最初のポーズ・連続したポーズで行う相手別の判定を実モデルで確かめる
	 * @details
	 * - 区間なしで描画・シークし、無効区間の表示でも刃がボーンについて動くことを確かめる
	 * - テスト用の区間を作り、振りに入る前のポーズ、同じ番号では接触を返さず、シーク後は現在位置だけを調べる
	 * - 判定の前にデバッグ描画を繰り返しても、箱・カプセルの接触を取得できることを確かめる
	 * @param renderer 描画先
	 * @param actorScale ゲーム内のWardenの縮尺
	 */
	void TestWeaponHitbox(Renderer& renderer, const Vector3& actorScale)
	{
		constexpr const char* Attack = "Warden_Player_Overhead_v26";
		GameObject actor;
		Animator* playback = actor.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		playback->SetAnimation(Attack);
		actor.GetTransform()->SetLocalScale(actorScale);
		GameObject bladeChild;
		WeaponHitbox* weapon = AttachTestBlade(actor, bladeChild);
		Vector3 contactPosition;
		playback->SetLoop(false);
		const std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetAnimationPath(Attack));
		const std::vector<AnimationEvent> events = clip->events->GetEvents();
		// 区間を持たない既存クリップの表示も引き続き通し、最後に配布データを戻して確かめる。
		clip->events->GetEvents().clear();
		clip->events->MarkDirty();
		DirectX::BoundingOrientedBox blade;
		bool active = true;
		Require(!weapon->TryGetDisplayBox(blade, active), "An undrawn model has no blade");
		playback->SetAnimationPhase(0.1f);
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
		Require(weapon->TryGetDisplayBox(blade, active) && !active, "Without an interval the displayed blade is inactive");
		CaptureWeaponPose(renderer, actor, *weapon, blade, L"warden-early.png");
		// 表示のシークでは警告せず、区間なしで実際の攻撃を試したときだけ一振りで一度知らせる。
		std::ostringstream warnings;
		std::streambuf* previousLog = std::cerr.rdbuf(warnings.rdbuf());
		const bool firstContacts = weapon->TryGetContact(nullptr, contactPosition);
		const Vector3 previousCenter(blade.Center);
		playback->SetAnimationPhase(0.35f);
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
		const bool secondContacts = weapon->TryGetContact(nullptr, contactPosition);
		std::cerr.rdbuf(previousLog);
		const std::string warning = "WeaponHitbox: no usable Hitbox interval for this swing\n";
		Require(!firstContacts && !secondContacts && warnings.str() == warning, "Missing interval warns only once per swing");
		Require(weapon->TryGetDisplayBox(blade, active) && !active && Vector3(blade.Center) != previousCenter, "Seeking moves the inactive blade");
		CaptureWeaponPose(renderer, actor, *weapon, blade, L"warden-raised.png");
		// Inspectorの編集が、ボーンを停止したままでもポーズと当たり判定へ反映される。
		const float halfWidth = blade.Extents.x;
		BoxCollider* box = bladeChild.GetComponent<BoxCollider>();
		Require(!box->IsEnabled(), "Attack geometry is excluded from normal physics queries");
		const Vector3 size = box->GetSize();
		box->SetSize(size.x * 2, size.y, size.z);
		Require(weapon->TryGetDisplayBox(blade, active) && std::abs(blade.Extents.x - halfWidth * 2) < 0.001f,
			"Editing the BoxCollider changes the posed attack box");
		box->SetSize(size.x, size.y, size.z);
		const Vector3 beforeMove(blade.Center);
		Transform* offset = bladeChild.GetTransform();
		const Vector3 local = offset->GetLocalPosition();
		offset->SetLocalPosition(local + Vector3::UnitX);
		Require(weapon->TryGetDisplayBox(blade, active) && Vector3(blade.Center) != beforeMove, "Editable bone offset");
		offset->SetLocalPosition(local);

		AnimationEvent range;
		range.name = HitboxEventName;
		range.time = 0.0f;
		range.duration = static_cast<float>(clip->GetDurationSeconds());
		clip->events->GetEvents() = {range};
		clip->events->MarkDirty();
		GameObject furniture, player;
		furniture.AddComponent<BoxCollider>()->SetSize(2000, 2000, 2000);
		CapsuleCollider* capsule = player.AddComponent<CapsuleCollider>();
		capsule->SetRadius(1000.0f);
		capsule->SetHeight(2000.0f);
		weapon->ResetSwing();
		Require(!weapon->TryGetContact(&furniture, contactPosition), "The pose visible at state entry belongs to the previous swing");
		StepRuntime(actor, 0.01f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		weapon->DrawDebug(&renderer);
		weapon->DrawDebug(&renderer);
		Require(weapon->TryGetDisplayBox(blade, active) && active, "Active blade must be visible before the sweep");
		Require(weapon->TryGetContact(&furniture, contactPosition), "First in-range pose must sample the box once");
		Require(!weapon->TryGetContact(&furniture, contactPosition), "The same pose must not hit again");
		skin->SetEnabled(false);
		StepRuntime(actor, 0.02f);
		actor.LateUpdateRuntime();
		Require(weapon->TryGetContact(&player, contactPosition), "The blade must test the player capsule with rendering disabled");
		skin->SetEnabled(true);
		playback->SetAnimationPhase(0.5f);
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
		Require(weapon->TryGetContact(&player, contactPosition), "A seek tests only the current in-range pose");
		weapon->ResetSwing();
		Require(!weapon->TryGetContact(&player, contactPosition), "Swing exit must discard the checked pose");
		clip->events->GetEvents() = events;
		clip->events->MarkDirty();
		TestWardenAttackRange(renderer, actor, *playback, *weapon, *clip);
	}

	/**
	 * @brief 複数の更新・影・ビューを挟んでも、ポーズを計算した時刻とボーンの配置が対で残ることを確かめる
	 * @details
	 * - 影、本体、二つ目のビューで同じ通し番号とボーンを使い、体を動かした後も古い描画位置を保つ
	 * - フェード中は切り替え先を記録し、自然終了とシーク、再生の停止と再開を区別する
	 * - 非表示中とモデル差し替え直後の記録を確認し、描画を再開しても番号が巻き戻らないことを調べる
	 * @param renderer テスト用の描画先
	 */
	void TestPoseRecord(Renderer& renderer)
	{
		constexpr const char* Attack = "Warden_Player_Overhead_v26";
		GameObject actor;
		Animator* playback = actor.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		playback->SetAnimation(Attack);
		playback->SetLoop(false);
		const std::shared_ptr<const AnimationClip> attackClip = ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetAnimationPath(Attack));
		const std::vector<AnimationEvent> originalEvents = attackClip->events->GetEvents();
		AnimationEvent range;
		range.name = HitboxEventName;
		range.time = 0.125f;
		range.duration = 0.25f;
		attackClip->events->GetEvents() = {range};
		attackClip->events->MarkDirty();
		Require(playback->GetPoseRecord().serial == 0, "No pose before the first draw");
		StepRuntime(actor, 0.25f);
		Require(playback->GetPoseRecord().serial == 0, "Ordinary updates must not publish a pose");
		actor.LateUpdateRuntime();
		ShadowRenderer shadow;
		const PoseRecord first = playback->GetPoseRecord();
		Require(first.serial == 1 && first.currentClipTime.has_value(), "LateUpdate must evaluate before the first shadow");
		actor.DrawShadow(shadow);
		const PosedClipTime& track = *first.currentClipTime;
		Require(track.clipKey == Attack && !track.isLooping &&
			track.clipTime == playback->GetAnimationTime() && track.weight == 1.0f, "Drawn clip key, phase and weight");
		attackClip->events->GetEvents() = originalEvents;
		attackClip->events->MarkDirty();
		const std::optional<AnimationTimeRange>& recordedRange = playback->GetPoseRecord().currentClipTime.value().hitboxRange;
		Require(recordedRange && recordedRange->start == 0.125f && recordedRange->end == 0.375f,
			"Changing the event table must not change the drawn interval");
		actor.Draw(&renderer);
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().serial == first.serial, "Views must reuse the shadow pose");
		Matrix drawn, sampled;
		Require(playback->TryGetNodeWorldMatrix("prop_cleaver", drawn), "Drawn cleaver");
		actor.GetTransform()->SetWorldPosition(Vector3(12.0f, 0.0f, 0.0f));
		Require(playback->TryGetNodeWorldMatrix("prop_cleaver", sampled, true) && sampled == drawn,
			"Recorded bone must keep the drawn placement");
		Require(playback->TryGetNodeWorldMatrix("prop_cleaver", sampled) && sampled != drawn,
			"General bone queries must follow the current placement");

		StepRuntime(actor, 0.1f);
		StepRuntime(actor, 0.1f);
		Require(playback->GetPoseRecord().currentClipTime.value().clipTime == track.clipTime, "Updates must not replace a published pose");
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().serial == first.serial + 1, "Multiple updates require one skinning");
		playback->SetAnimationPhase(1.0f);
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().continuityId != first.continuityId && !playback->GetPoseRecord().currentClipTime.value().hasReachedEnd,
			"Seeking to the end must break continuity without natural completion");
		playback->SetAnimation(Attack);
		StepRuntime(actor, track.clipDuration + 0.1f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().currentClipTime.value().hasReachedEnd, "Natural playback must record the end");
		const uint64_t beforePause = playback->GetPoseRecord().continuityId;
		playback->Pause();
		playback->Play();
		StepRuntime(actor, 0.1f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().continuityId != beforePause, "Restart must break continuity");
		playback->SetLoop(true);
		playback->BlendToAnimation("Warden_DragWalk_v30", 1.0f);
		StepRuntime(actor, 0.25f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		const std::optional<PosedClipTime>& current = playback->GetPoseRecord().currentClipTime;
		Require(current && current->clipKey == "Warden_DragWalk_v30" && current->isLooping &&
			current->weight > 0.0f && current->weight < 1.0f && current->clipTime == playback->GetAnimationTime(),
			"Record the destination clip and its time during a cross-fade");

		const PoseRecord last = playback->GetPoseRecord();
		skin->SetEnabled(false);
		StepRuntime(actor, 0.15f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		const PoseRecord hidden = playback->GetPoseRecord();
		Require(hidden.serial == last.serial + 1 && hidden.currentClipTime->clipTime > last.currentClipTime->clipTime,
			"Disabled renderer must leave playback and pose evaluation running");
		skin->SetEnabled(true);
		skin->SetModel("Warden_Mesh");
		Require(playback->GetPoseRecord().serial == 0 && !playback->GetPoseRecord().currentClipTime &&
			!playback->TryGetNodeWorldMatrix("prop_cleaver", sampled, true), "Model replacement invalidates the old pose");
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
		Require(playback->GetPoseRecord().serial == hidden.serial + 1 && playback->GetPoseRecord().continuityId != hidden.continuityId,
			"New model must keep serial monotonic and change continuity");
		const float stoppedTime = playback->GetAnimationTime();
		playback->SetEnabled(false);
		StepRuntime(actor, 0.1f);
		actor.LateUpdateRuntime();
		actor.Draw(&renderer);
		Require(playback->GetAnimationTime() == stoppedTime, "Disabled Animator holds its pose");
		playback->SetEnabled(true);
		skin->SetEnabled(false);
		StepRuntime(actor, 0.1f);
		Require(playback->GetAnimationTime() > stoppedTime, "Disabled renderer must not stop playback");
		skin->SetEnabled(true);
		skin->SetModel("");
		const float beforeMissingModel = playback->GetAnimationTime();
		StepRuntime(actor, 0.1f);
		actor.LateUpdateRuntime();
		Require(playback->GetAnimationTime() > beforeMissingModel && playback->GetPoseRecord().serial == 0,
			"Missing model must allow playback without publishing a pose");
		skin->SetModel("Warden_Mesh");
		actor.LateUpdateEditor(0.0f);
		actor.Draw(&renderer);
	}

	/**
	 * @brief 腕の補正を描画したあとで Animator を外すと、モデルが初期ポーズに戻ることを確かめる
	 * @details
	 * - Animator が付く前のモデルを描画し、ピクセルを記録する
	 * - Animator を付けて腕の補正を描画し、画像が変わることを確かめる
	 * - Animator を外し、最初に描画した初期ポーズに戻ることをピクセルで比較する
	 * @param renderer テスト用の描画先
	 */
	void TestBindPoseWithoutAnimator(Renderer& renderer)
	{
		GameObject actor;
		actor.GetTransform()->SetLocalScale(Vector3(0.17f));
		SkeletalMeshRenderer* skin = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		actor.LateUpdateEditor(0.0f);
		Matrix view = DirectX::XMMatrixLookAtLH(Vector3(70.0f, 16.0f, 40.0f), Vector3(0.0f, 16.0f, 0.0f), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixOrthographicLH(60.0f, 40.0f, 1.0f, 200.0f);
		LightConstantBuffer light{};
		light.ambientColor = Vector3::One;
		const auto capturePixels = [&]()
		{
			renderer.BeginScenePass();
			renderer.SetViewMatrix(&view);
			renderer.SetProjectionMatrix(&projection);
			renderer.SetLightData(light);
			skin->Draw(&renderer);

			const Microsoft::WRL::ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			D3D11_TEXTURE2D_DESC desc{};
			target->GetDesc(&desc);
			Require(desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM, "Expected an RGBA8 scene texture");
			std::vector<std::uint8_t> pixels;
			ForEachReadbackRow(target.Get(), [&](UINT, const std::uint8_t* row)
				{
					pixels.insert(pixels.end(), row, row + desc.Width * 4);
				});
			return pixels;
		};
		const std::vector<uint8_t> bind = capturePixels();

		Animator* animator = actor.AddComponent<Animator>();
		actor.AddComponent<LimbIK>();
		StepRuntime(actor, 1.0f / 60.0f);
		RequestWristOffset(actor, Vector3::UnitY * 3.0f, 1.0f);
		actor.LateUpdateRuntime();
		Require(!animator->GetPoseRecord().currentClipTime && capturePixels() != bind,
			"Animator must apply IK even without a selected clip");

		Require(actor.RemoveComponent(animator), "Remove Animator from a model with IK but no clip");
		Require(capturePixels() == bind, "Removing Animator must restore the rendered bind pose without a clip");
	}

	/**
	 * @brief 腕の指定をLateUpdateで一度消費し、Pause では最後に使った指定を再計算することを確かめる
	 * @details
	 * - 同じフレームの最後の指定が手首に反映されることを確認する
	 * - Pause のLateUpdateで時刻と補正を保持し、編集で変えた配置だけを反映する
	 * - Animator の無効中に計算できなかった指定を、次のフレームで使わないことを確認する
	 * - 別のモデルが追加されても最初のモデルのポーズを使い、最初の Renderer を外すと次のモデルへ接続する
	 */
	void TestLateUpdateLimbRequests()
	{
		GameObject actor;
		Animator* animator = actor.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		actor.AddComponent<LimbIK>();
		constexpr float FrameTime = 1.0f / 60.0f;
		StepRuntime(actor, FrameTime);
		actor.LateUpdateRuntime();
		const Vector3 bindWrist = GetNodeMatrix(*animator, "hand.L").Translation();

		StepRuntime(actor, FrameTime);
		RequestWristOffset(actor, Vector3::UnitZ * 2.0f, 1.0f);
		RequestWristOffset(actor, Vector3::UnitY * 2.0f, 1.0f);
		actor.LateUpdateRuntime();
		const Vector3 appliedWrist = GetNodeMatrix(*animator, "hand.L").Translation();
		Require((appliedWrist - bindWrist).Length() > 0.05f, "The frame's limb request must affect the evaluated wrist");
		StepRuntime(actor, FrameTime);
		RequestWristOffset(actor, Vector3::UnitY * 2.0f, 1.0f);
		actor.LateUpdateRuntime();
		Require(GetNodeMatrix(*animator, "hand.L").Translation() == appliedWrist, "The last request in the frame wins");

		// ギズモが体を動かしても描画中は同じポーズと配置を使い、次の編集用LateUpdateで反映する。
		const float timeBeforePause = animator->GetAnimationTime();
		const Matrix worldBeforePause = animator->GetPoseRenderWorldMatrix();
		const Vector3 shift(3.0f, 0.0f, 2.0f);
		actor.GetTransform()->SetWorldPosition(shift);
		Require(animator->GetPoseRenderWorldMatrix() == worldBeforePause, "The draw passes keep the pre-edit placement");
		actor.LateUpdateEditor(0.0f);
		Require(animator->GetAnimationTime() == timeBeforePause &&
			(GetNodeMatrix(*animator, "hand.L").Translation() - (appliedWrist + shift)).Length() < PositionTolerance,
			"Pause keeps the previous wrist correction and applies the new placement");

		StepRuntime(actor, FrameTime);
		RequestWristOffset(actor, Vector3::UnitY * 2.0f, 1.0f);
		animator->SetEnabled(false);
		actor.LateUpdateRuntime();
		animator->SetEnabled(true);
		StepRuntime(actor, FrameTime);
		actor.LateUpdateRuntime();
		Require((GetNodeMatrix(*animator, "hand.L").Translation() - (bindWrist + shift)).Length() < PositionTolerance,
			"An IK request skipped while disabled must expire before the next frame");

		SkeletalMeshRenderer* second = actor.AddComponent<SkeletalMeshRenderer>(0, "Captive_Mesh");
		StepRuntime(actor, FrameTime);
		actor.LateUpdateRuntime();
		Require(animator->GetPoseRecord().serial != 0 && skin->IsPoseSourceOf(*animator) && !second->IsPoseSourceOf(*animator),
			"A second renderer must not use pose data for a different model");
		Require(actor.RemoveComponent(skin), "Remove the renderer that owns the animation input");
		StepRuntime(actor, FrameTime);
		actor.LateUpdateRuntime();
		Require(animator->GetPoseRecord().serial != 0 && second->IsPoseSourceOf(*animator), "The remaining renderer can supply a model after the first is removed");
	}

	/**
	 * @brief 通常更新が無い状態でモデルを差し替え、次の描画で停止中のクリップのポーズが反映されることを確かめる
	 * @details
	 * - 同じクリップを途中で止め、差し替え先のモデルで期待する鉈のポーズを描画する
	 * - 別モデルの描画で更新の印を消費してから、モデルだけを差し替える
	 * - Edit・Pause用の更新を通して描画し、鉈が同じ再生位置のポーズにあることを確認する
	 * @param renderer 描画先
	 */
	void TestModelReplacement(Renderer& renderer)
	{
		GameObject reference;
		GameObject edited;
		constexpr const char* Clip = "Warden_Player_Overhead_v26";
		Animator* expectedPlayback = reference.AddComponent<Animator>();
		SkeletalMeshRenderer* expected = reference.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		Animator* actualPlayback = edited.AddComponent<Animator>();
		SkeletalMeshRenderer* actual = edited.AddComponent<SkeletalMeshRenderer>(0, "Captive_Mesh");
		for (Animator* playback : {expectedPlayback, actualPlayback})
		{
			playback->SetAnimation(Clip);
			playback->SetAnimationPhase(0.4f);
			playback->Pause();
			playback->GetOwner()->LateUpdateEditor(0.0f);
			playback->GetOwner()->Draw(&renderer);
		}
		Matrix expectedBlade;
		Require(expectedPlayback->TryGetNodeWorldMatrix("prop_cleaver", expectedBlade), "Reference cleaver pose");
		const SkeletalMesh* mesh = expected->GetMesh();
		// 配置は単位行列。バインドポーズのままでも通る時刻を選んでいないことを同じ座標系で確認する。
		const Matrix bind = mesh->GetBindNodeMatrix(mesh->FindNodeIndex("prop_cleaver")) * mesh->GetGlobalInverse();
		Require(expectedBlade != bind, "Cleaver must be animated at the sample time");

		actual->SetModel("Warden_Mesh");
		edited.UpdateEditor(1.0f / 60.0f);
		edited.LateUpdateEditor(0.0f);
		actual->Draw(&renderer);
		Matrix actualBlade;
		Require(actualPlayback->TryGetNodeWorldMatrix("prop_cleaver", actualBlade), "SetModel must evaluate the new model on its first draw");
		Require(actualBlade == expectedBlade, "SetModel must draw the paused animation at its current time");
	}

	/**
	 * @brief 左右の手首がそれぞれの目標に追従し、優先度に応じて目標を切り替えることを確かめる
	 * @details
	 * - 左右の目標を作り、カメラなどの基準をLateUpdateの位置と向きで解決する。
	 * - 優先度が替わると、最後の手首から補間して新しい位置と向きへ合わせる。
	 * - 優先度の高い目標の基準が破棄予定になったら、次に優先度の高い目標を使う。目標が無い場合は、手首をクリップでの位置に戻す。
	 * - 別々のコンポーネントが同じ優先度で目標を指定した場合だけ、その組に対して警告を一度出す。
	 * @param scene 基準の GameObject を UUID で引くシーン
	 */
	void TestLimbIKPriorities(Scene& scene)
	{
		GameObject actor;
		actor.GetTransform()->SetLocalScale(Vector3(0.17f));
		Animator* animator = actor.AddComponent<Animator>();
		SkeletalMeshRenderer* renderer = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		LimbIK* left = dynamic_cast<LimbIK*>(ComponentFactory::CreateComponent("LimbIK", &actor));
		LimbIK* right = actor.AddComponent<LimbIK>();
		right->LoadComponent({{"LimbRole", 1}});
		LimbIK* duplicate = actor.AddComponent<LimbIK>();
		Require(left && LimbIK::Find(actor, LimbRole::LeftArm) == left &&
			LimbIK::Find(actor, LimbRole::RightArm) == right, "Find first LimbIK for each role");

		constexpr float FrameTime = 1.0f / 60.0f;
		StepRuntime(actor, FrameTime);
		actor.LateUpdateRuntime();
		const Matrix bindLeft = GetNodeMatrix(*animator, "hand.L");
		const Vector3 bindRight = GetNodeMatrix(*animator, "hand.R").Translation();
		GameObject* anchor = GameObject::Instantiate("E2ArmAnchor");
		GameObject* stageAnchor = GameObject::Instantiate("E2StageAnchor");
		scene.StartRuntime();

		LimbIKRequest hold;
		hold.requester = animator;
		hold.anchor.Set(anchor);
		LimbIKRequest stage = hold;
		stage.requester = renderer;
		stage.priority = LimbIKPriority::Staging;
		stage.anchor.Set(stageAnchor);
		stage.handRotation = LimbIKHandRotation::MatchTarget;
		LimbIKRequest rightOffset;
		rightOffset.space = LimbIKTargetSpace::ClipHandOffset;
		// 手首を肘へ寄せ、腕の伸び切ったバインドポーズでも両方の目標が届く範囲に入るようにする。
		const Vector3 rightElbow = GetNodeMatrix(*animator, "forearm.R").Translation();
		rightOffset.wristOffset = (rightElbow - bindRight) * 0.25f;
		rightOffset.requester = animator;

		// 手首の目標を指定した後に基準を動かし、ポーズの計算に基準の移動後の位置が使われることを確認する。
		const Vector3 leftElbow = GetNodeMatrix(*animator, "forearm.L").Translation();
		const Vector3 holdPosition = Vector3::Lerp(bindLeft.Translation(), leftElbow, 0.25f);
		const Vector3 stagePosition = holdPosition + Vector3::UnitZ;
		StepRuntime(actor, FrameTime);
		left->Request(hold);
		right->Request(rightOffset);
		duplicate->Request(rightOffset);
		anchor->GetTransform()->SetWorldPosition(holdPosition);
		stageAnchor->GetTransform()->SetWorldPosition(stagePosition);
		stageAnchor->GetTransform()->SetWorldRotation(0.0f, 0.8f, 0.0f);
		actor.LateUpdateRuntime();
		const Vector3 held = GetNodeMatrix(*animator, "hand.L").Translation();
		std::cout << "Limb request errors: left " << (held - holdPosition).Length()
			<< ", right displacement " << (GetNodeMatrix(*animator, "hand.R").Translation() - bindRight).Length() << '\n';
		Require((held - holdPosition).Length() < PositionTolerance &&
			(GetNodeMatrix(*animator, "hand.R").Translation() - bindRight).Length() > 0.1f &&
			!duplicate->GetActivePriority(), "Both arms follow their own targets and the second left arm is ignored");

		StepRuntime(actor, FrameTime);
		left->Request(stage);
		left->Request(hold);
		actor.LateUpdateRuntime();
		const Vector3 moving = GetNodeMatrix(*animator, "hand.L").Translation();
		Require(left->GetActivePriority() == LimbIKPriority::Staging &&
			(moving - stagePosition).Length() > 0.2f && (moving - stagePosition).Length() < (held - stagePosition).Length(),
			"The higher priority wins and starts from the last solved wrist");
		for (int frame = 0; frame < 12; ++frame)
		{
			StepRuntime(actor, FrameTime);
			left->Request(stage);
			left->Request(hold);
			actor.LateUpdateRuntime();
		}
		const Matrix staged = GetNodeMatrix(*animator, "hand.L");
		const Matrix targetRotation = Matrix::CreateFromQuaternion(stageAnchor->GetTransform()->GetWorldRotation());
		Require((staged.Translation() - stagePosition).Length() < PositionTolerance &&
			CalculateAxisAngleDegrees(staged, targetRotation) <= HandAngleToleranceDegrees,
			"A settled MatchTarget request must follow the anchor position and rotation");

		StepRuntime(actor, FrameTime);
		left->Request(stage);
		left->Request(hold);
		stageAnchor->Destroy();
		actor.LateUpdateRuntime();
		Require(left->GetActivePriority() == LimbIKPriority::Hold, "A destroyed anchor must release priority in the same evaluation");

		for (int frame = 0; frame < 12; ++frame)
		{
			StepRuntime(actor, FrameTime);
			actor.LateUpdateRuntime();
		}
		Require(!left->GetActivePriority() &&
			(GetNodeMatrix(*animator, "hand.L").Translation() - bindLeft.Translation()).Length() < PositionTolerance,
			"A missing request must return the arm to its clip");

		LimbIKRequest competing = hold;
		competing.requester = renderer;
		std::ostringstream warning;
		std::streambuf* previousOutput = std::cerr.rdbuf(warning.rdbuf());
		for (int frame = 0; frame < 2; ++frame)
		{
			StepRuntime(actor, FrameTime);
			left->Request(hold);
			left->Request(hold);
			left->Request(competing);
			actor.LateUpdateRuntime();
		}
		std::cerr.rdbuf(previousOutput);
		const std::string messages = warning.str();
		const std::size_t found = messages.find("LimbIK:");
		Require(found != std::string::npos && messages.find("LimbIK:", found + 1) == std::string::npos,
			"Repeated submissions for the same requester must stay quiet and one competing pair warns once");
		anchor->Destroy();
	}

	/**
	 * @brief Captive の指の補正が腕と顔の IK から独立してブレンドされ、リクエストの終了時にクリップへ戻ることを確かめる。
	 * @details
	 * - 左右の FingerCurl を登録して、軸、最大角度、ブレンド時間の保存と再読み込みを確かめる。
	 * - クリップの再生位置を固定し、腕と顔の IK を適用したポーズを比較の基準にする。
	 * - 左右に異なるウェイトを指定し、指の各節のローカル回転、持ち替え時のブレンド、リクエストの有効期間を調べる。
	 */
	void TestFingerCurlOnCaptive()
	{
		GameObject actor;
		actor.GetTransform()->SetLocalScale(Vector3(0.17f));
		Animator* animator = actor.AddComponent<Animator>();
		actor.AddComponent<SkeletalMeshRenderer>(0, "Captive_Mesh");
		actor.AddComponent<LimbIK>();
		LookAtIK* lookAt = actor.AddComponent<LookAtIK>();
		FingerCurl* left = dynamic_cast<FingerCurl*>(ComponentFactory::CreateComponent("FingerCurl", &actor));
		FingerCurl* right = actor.AddComponent<FingerCurl>();
		Require(left && right, "FingerCurl must be registered");

		constexpr float HalfBlendTime = 0.075f;
		const nlohmann::json settings{
			{"LimbRole", 0},
			{"SwitchBlendTime", HalfBlendTime * 2.0f},
			{"IndexAxis", {{"x", 0.0f}, {"y", 0.0f}, {"z", 1.0f}}},
			{"IndexMaxAngles", {{"x", 60.0f}, {"y", 45.0f}, {"z", 30.0f}}},
		};
		left->LoadComponent(settings);
		nlohmann::json saved = left->SaveComponent();
		for (auto it = settings.begin(); it != settings.end(); ++it)
		{
			Require(saved.at(it.key()) == it.value(), "FingerCurl must save " + it.key());
		}
		saved["LimbRole"] = 1;
		right->LoadComponent(saved);
		Require(right->SaveComponent() == saved && FingerCurl::Find(actor, LimbRole::LeftArm) == left &&
			FingerCurl::Find(actor, LimbRole::RightArm) == right, "FingerCurl must restore each hand from JSON");

		animator->SetAnimation("Captive_Idle_v01");
		Require(animator->GetBlender().GetClip() != nullptr, "Captive idle clip must load");
		animator->SetAnimationPhase(0.35f);
		animator->Pause();

		// クリップの進行を止め、左右の指に別々のウェイトを渡した結果だけを比べる。
		const auto evaluate = [&](std::optional<float> leftWeight, std::optional<float> rightWeight)
		{
			StepRuntime(actor, HalfBlendTime);
			RequestWristOffset(actor, Vector3(0.0f, 0.25f, -0.3f), 0.75f);
			lookAt->SetTarget(Vector3(40.0f, 20.0f, 80.0f), 1.0f);
			if (leftWeight) left->SubmitGripCurl(*leftWeight);
			if (rightWeight) right->SubmitGripCurl(*rightWeight);
			actor.LateUpdateRuntime();
		};

		StepRuntime(actor, HalfBlendTime);
		actor.LateUpdateRuntime();
		const Matrix clipHand = GetNodeMatrix(*animator, "Hand.L");
		const Matrix clipHead = GetNodeMatrix(*animator, "Head");
		evaluate(std::nullopt, std::nullopt);
		const Matrix leftHand = GetNodeMatrix(*animator, "Hand.L");
		const Matrix leftForearm = GetNodeMatrix(*animator, "Forearm.L");
		const Matrix rightHand = GetNodeMatrix(*animator, "Hand.R");
		const Matrix head = GetNodeMatrix(*animator, "Head");
		Require(CalculateMaxElementDifference(clipHand, leftHand) > RelativeMatrixTolerance &&
			CalculateMaxElementDifference(clipHead, head) > RelativeMatrixTolerance,
			"FingerCurl isolation must compare active arm and head IK");
		const Matrix leftIndex = GetLocalBoneMatrix(*animator, "Index.L", "Hand.L");
		const Matrix rightIndex = GetLocalBoneMatrix(*animator, "Index.R", "Hand.R");
		const Matrix rightIndexMiddle = GetLocalBoneMatrix(*animator, "Index2.R", "Index.R");
		const Matrix rightIndexTip = GetLocalBoneMatrix(*animator, "Index3.R", "Index2.R");
		const Matrix leftIndexTip = GetNodeMatrix(*animator, "Index3.L");
		const float leftIndexSpan = (leftIndexTip.Translation() - GetNodeMatrix(*animator, "Index.L").Translation()).Length();

		evaluate(0.5f, 1.0f);
		Require(std::fabs(CalculateAxisAngleDegrees(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) - 30.0f) < 0.3f &&
			std::fabs(CalculateAxisAngleDegrees(leftIndex, GetLocalBoneMatrix(*animator, "Index.L", "Hand.L")) - 15.0f) < 0.3f,
			"Each hand must blend halfway toward its own grip weight in half the switch time");
		left->SubmitGripCurl(0.5f);
		right->SubmitGripCurl(1.0f);
		actor.LateUpdateRuntime();
		Require(std::fabs(CalculateAxisAngleDegrees(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) - 30.0f) < 0.3f,
			"Re-evaluating a curl request in the same frame must not advance the blend twice");
		evaluate(0.5f, 1.0f);
		const float indexRootAngle = CalculateAxisAngleDegrees(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R"));
		const float indexMiddleAngle = CalculateAxisAngleDegrees(rightIndexMiddle, GetLocalBoneMatrix(*animator, "Index2.R", "Index.R"));
		const float indexTipAngle = CalculateAxisAngleDegrees(rightIndexTip, GetLocalBoneMatrix(*animator, "Index3.R", "Index2.R"));
		const float indexTipMovement = (GetNodeMatrix(*animator, "Index3.L").Translation() - leftIndexTip.Translation()).Length();
		// 腕の許容誤差より小さい指でも子孫の移動を検出できるよう、クリップでの指の長さを基準にする。
		constexpr float MinimumTipMovementRatio = 0.1f;
		Require(std::fabs(indexRootAngle - 60.0f) < 0.3f && std::fabs(indexMiddleAngle - 45.0f) < 0.3f &&
			std::fabs(indexTipAngle - 30.0f) < 0.3f && indexTipMovement > leftIndexSpan * MinimumTipMovementRatio,
			"Curl must rotate all three segments locally and move the finger descendants");
		Require(CalculateMaxElementDifference(leftHand, GetNodeMatrix(*animator, "Hand.L")) <= RelativeMatrixTolerance &&
			CalculateMaxElementDifference(rightHand, GetNodeMatrix(*animator, "Hand.R")) <= RelativeMatrixTolerance &&
			CalculateMaxElementDifference(leftForearm, GetNodeMatrix(*animator, "Forearm.L")) <= RelativeMatrixTolerance &&
			CalculateMaxElementDifference(head, GetNodeMatrix(*animator, "Head")) <= RelativeMatrixTolerance,
			"FingerCurl must preserve the arm and face IK results");

		Time::SetGamePaused(true);
		StepRuntime(actor, HalfBlendTime);
		actor.LateUpdateRuntime();
		Time::SetGamePaused(false);
		Require(std::fabs(CalculateAxisAngleDegrees(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) - 60.0f) < 0.3f,
			"Pausing game time must preserve the active curl without a new request");
		evaluate(0.5f, 0.0f);
		Require(std::fabs(CalculateAxisAngleDegrees(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) - 30.0f) < 0.3f,
			"Switching to an item with zero grip weight must blend from the previous weight");
		evaluate(std::nullopt, std::nullopt);
		Require(CalculateMaxElementDifference(leftIndex, GetLocalBoneMatrix(*animator, "Index.L", "Hand.L")) <= RelativeMatrixTolerance &&
			CalculateMaxElementDifference(rightIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) <= RelativeMatrixTolerance,
			"Hands without a current grip request must use the clip's fingers");
	}

	/**
	 * @brief Grip を持たない時計の分針を手に持っている間、左右の LimbIK に IK リクエストが出されないことを確認する
	 * @param scene 分針と持ち主を生成し、Play を開始するシーン
	 * @details
	 * - 配布する Prefab から分針を生成し、持ち主の PlayerInventory に選択済みのスロットと HoldAnchor を読み込ませて Play を開始する。
	 * - 分針が手に持たれていて、Grip の子もグリップポイントの行列も無いことを確認する。
	 * - テスト側から IK リクエストを出し、左右の LimbIK がリクエストを採用できる状態であることを確認する。
	 * - 通常の更新だけを回し、左右とも IK リクエストを採用していないことを確認する。
	 */
	void TestHeldMinuteHandDoesNotRequestLimbIK(Scene& scene)
	{
		GameObject* minuteHand = PrefabUtility::InstantiatePrefab("ClockMinuteHand");
		Require(minuteHand != nullptr, "Clock minute hand prefab must instantiate");
		ItemComponent* item = minuteHand->GetComponent<ItemComponent>();
		Require(item != nullptr, "The minute hand must have an item component");

		GameObject* actor = GameObject::Instantiate("MinuteHandHolder");
		GameObject* camera = GameObject::Instantiate("MinuteHandHoldAnchor");
		camera->AddComponent<CameraComponent>();
		camera->GetTransform()->SetParent(actor->GetTransform(), false);
		actor->GetTransform()->SetLocalScale(Vector3(0.17f));
		actor->AddComponent<Animator>();
		actor->AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		LimbIK* left = actor->AddComponent<LimbIK>();
		LimbIK* right = actor->AddComponent<LimbIK>();
		right->LoadComponent({{"LimbRole", 1}});
		PlayerInventory* inventory = actor->AddComponent<PlayerInventory>();
		// TryAddItem を通すと取得時の効果音まで鳴らすため、保存データから選択済みの状態を読み込んで手に持たせる。
		inventory->LoadComponent({
			{"HoldAnchorUUID", camera->GetUUID()},
			{"Slots", nlohmann::json::array({minuteHand->GetUUID()})},
		});
		scene.StartRuntime();
		Require(inventory->GetSelectedItem() == item && item->IsHeld(), "The minute hand must be held");
		const std::vector<GameObject*> children = minuteHand->GetChildren();
		Matrix gripToItem;
		Require(std::none_of(children.begin(), children.end(), [](const GameObject* child)
			{ return child->GetName() == "Grip"; }) && !item->TryGetGripToItemMatrix(gripToItem),
			"The held minute hand must have no Grip");

		constexpr float FrameTime = 1.0f / 60.0f;
		// モデルやボーンが解決できずに LimbIK が何も採用しない状態だと、後の「リクエストが無い」確認が常に通ってしまう。
		// そのため先にテスト側からリクエストを出し、左右とも採用できることを確かめておく。
		StepRuntime(actor, FrameTime);
		LimbIKRequest control;
		control.space = LimbIKTargetSpace::ClipHandOffset;
		left->Request(control);
		right->Request(control);
		actor->LateUpdateRuntime();
		Require(left->GetActivePriority() && right->GetActivePriority(),
			"Both arms must be able to evaluate an IK request");

		StepRuntime(actor, FrameTime);
		actor->LateUpdateRuntime();
		Require(item->IsHeld() && !left->GetActivePriority() && !right->GetActivePriority(),
			"Holding the minute hand must not submit a limb IK request");
		actor->Destroy();
	}

	/**
	 * @brief ライターの取得、保存、所持解除を、右手のスロットと独立した状態として検証する
	 * @param scene テスト用の持ち主と持ち物を生成するシーン
	 * @details
	 * - 右手の唯一のスロットを埋め、ライターを1個まで左手に取得できることを確認する。
	 * - 保存したJSONから左右の所持状態を復元し、UUIDと選択中のアイテムを確認する。
	 * - 左手のライターを無効化または破棄し、UUIDが消え、別のライターを取得できることを確認する。
	 */
	void TestLighterInventoryRules(Scene& scene)
	{
		GameObject* actor = GameObject::Instantiate("LighterInventoryHolder");
		GameObject* camera = GameObject::Instantiate("LighterInventoryCamera");
		camera->AddComponent<CameraComponent>();
		camera->GetTransform()->SetParent(actor->GetTransform(), false);
		PlayerInventory* inventory = actor->AddComponent<PlayerInventory>();
		inventory->LoadComponent({{"Capacity", 1}, {"HoldAnchorUUID", camera->GetUUID()}});

		ItemComponent* tool = GameObject::Instantiate("LighterInventoryRightHandItem")->AddComponent<ItemComponent>();
		LighterItem* first = GameObject::Instantiate("FirstInventoryLighter")->AddComponent<LighterItem>();
		LighterItem* second = GameObject::Instantiate("SecondInventoryLighter")->AddComponent<LighterItem>();
		scene.StartRuntime();

		Require(inventory->TryAddItem(tool) && inventory->IsFull(), "The right-hand slot must be full");
		Require(inventory->TryAddItem(first) && first->IsHeld() && inventory->GetSelectedItem() == tool &&
			inventory->GetItemCount() == 1, "A full inventory must still accept a lighter for the left hand");
		Require(!inventory->TryAddItem(second) && !second->IsInInventory() && second->GetOwner()->IsActive(),
			"The second lighter must stay in the world");

		const nlohmann::json saved = nlohmann::json::parse(inventory->SaveComponent().dump());
		Require(saved.at("LighterUUID") == first->GetOwner()->GetUUID() &&
			saved.at("Slots") == nlohmann::json::array({tool->GetOwner()->GetUUID()}),
			"The left-hand UUID must be saved separately from right-hand slots");
		first->SetInventoryState(false, nullptr);
		first->GetOwner()->SetActive(true);
		inventory->LoadComponent(saved);
		inventory->StartRuntime();
		Require(first->IsInInventory() && first->IsHeld() && inventory->GetSelectedItem() == tool,
			"Loading the inventory must restore the left lighter without changing the right selection");

		constexpr float FrameTime = 1.0f / 60.0f;
		first->SetEnabled(false);
		StepRuntime(actor, FrameTime);
		Require(inventory->SaveComponent().at("LighterUUID") == "" && !first->IsInInventory() &&
			!first->GetOwner()->IsActive() && !first->GetOwner()->GetTransform()->GetParent(),
			"Disabling a lighter must clear its inventory state and detach it from the camera");
		first->SetEnabled(true);
		first->GetOwner()->SetActive(true);
		Require(inventory->TryAddItem(first), "A reactivated lighter must be eligible for pickup again");
		first->SetEnabled(false);
		StepRuntime(actor, FrameTime);
		Require(inventory->TryAddItem(second) && second->IsHeld(),
			"The left hand must accept another lighter after the first is disabled");
		second->GetOwner()->Destroy();
		StepRuntime(actor, FrameTime);
		Require(inventory->SaveComponent().at("LighterUUID") == "" && inventory->GetSelectedItem() == tool,
			"Destroying the left lighter must clear its UUID without changing the right selection");
		first->GetOwner()->Destroy();
		actor->Destroy();
	}

	/**
	 * @brief グリップポイントと手先のワールド位置・向きの一致を検証する
	 * @param grip アイテム直下の Grip の Transform
	 * @param effectorWorld 手先のワールド行列
	 * @param state 失敗時に表示する検証場面
	 */
	void RequireGripAlignment(Transform& grip, const Matrix& effectorWorld, const std::string& state)
	{
		const Matrix& gripWorld = grip.GetWorldMatrix();
		Require((gripWorld.Translation() - effectorWorld.Translation()).Length() < PositionTolerance &&
			CalculateAxisAngleDegrees(gripWorld, effectorWorld) <= HandAngleToleranceDegrees,
			state + ": Grip must match the effector position and rotation");
	}

	/**
	 * @brief 持ち物の実際の頂点から、配置後の大きさ・画面内の位置・向きを確認する
	 * @param item 描画する持ち物の GameObject
	 * @param camera 手に持つ基準のカメラの Transform
	 * @param placedWorld 設置時の持ち物のワールド行列
	 * @param arm 持ち物を持つ腕。左手と右手で画面内の配置を検査する
	 * @param minTopRatio 画面上辺からメッシュ上端までに確保する高さの割合
	 * @param minHeight 画面高に対する見かけの高さの下限
	 * @param maxHeight 画面高に対する見かけの高さの上限
	 * @details
	 * - 描画用メッシュと持ち物の配置から、設置時の大きさとカメラから見た上向きを検査する。
	 * - 描画と同じ画角に頂点を投影して画面内に収まることを確かめ、左右端への寄り方、上辺の余白、画面高に対するメッシュの高さを検査する。
	 */
	void RequireHeldItemFraming(GameObject& item, Transform& camera, const Matrix& placedWorld,
		LimbRole arm, float minTopRatio, float minHeight, float maxHeight)
	{
		MeshRenderer* meshRenderer = item.GetComponent<MeshRenderer>();
		Transform* transform = item.GetTransform();
		Require(meshRenderer && transform, item.GetName() + ": held item must have a renderer and transform");
		const std::shared_ptr<StaticMesh> mesh = meshRenderer->GetStaticMesh();
		Require(mesh && !mesh->GetVertices().empty(), item.GetName() + ": held item must have drawable vertices");

		const Matrix itemWorld = transform->GetWorldMatrix();
		// モデル単位が異なる瓶でも、設置時のスケールとの差を検出できる許容誤差を使う。
		constexpr float ScaleTolerance = 0.00001f;
		Require((MathUtility::GetAxisScales(itemWorld) - MathUtility::GetAxisScales(placedWorld)).Length() < ScaleTolerance,
			item.GetName() + ": holding must retain the placed world scale");

		const Matrix itemToView = itemWorld * camera.GetWorldMatrix().Invert();
		// 配布する3モデルはローカルの +Y が上。長さをそろえて、カメラの真上との角度だけを検査する。
		Vector3 up = itemToView.Up();
		up.Normalize();
		constexpr float UprightToleranceDegrees = 10.0f;
		Require(up.Dot(Vector3::UnitY) >= std::cos(DirectX::XMConvertToRadians(UprightToleranceDegrees)),
			item.GetName() + ": held item must stay nearly upright");

		constexpr float NearPlane = CameraComponent::NearPlane;
		constexpr float AspectRatio = 16.0f / 9.0f;
		const float verticalFov = DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees);
		const Matrix projection(DirectX::XMMatrixPerspectiveFovLH(verticalFov, AspectRatio, NearPlane, 1000.0f));
		const float infinity = std::numeric_limits<float>::infinity();
		Vector2 frameMin(infinity, infinity);
		Vector2 frameMax(-infinity, -infinity);
		for (const Vertex3D& vertex : mesh->GetVertices())
		{
			// MeshRenderer が実際に描く頂点を投影し、BoxCollider の余白で見かけの大きさが変わらないようにする。
			const Vector3 point = Vector3::Transform(vertex.position, itemToView);
			if (!MathUtility::IsFinite(point) || point.z <= NearPlane)
			{
				Require(false, item.GetName() + ": held mesh must clear the near plane");
			}
			const Vector3 projected = Vector3::Transform(point, projection);
			frameMin.x = (std::min)(frameMin.x, projected.x);
			frameMin.y = (std::min)(frameMin.y, projected.y);
			frameMax.x = (std::max)(frameMax.x, projected.x);
			frameMax.y = (std::max)(frameMax.y, projected.y);
		}

		Require(frameMin.x >= -1.0f && frameMax.x <= 1.0f && frameMin.y >= -1.0f && frameMax.y <= 1.0f,
			item.GetName() + ": held mesh must stay in the frame");
		// 画面中央の視界を空けるため、持ち物のメッシュ全体を左右いずれかの外側4分の1に収める。
		constexpr float OuterQuarterBoundary = 0.5f;
		if (arm == LimbRole::LeftArm)
		{
			Require(frameMax.x <= -OuterQuarterBoundary, item.GetName() + ": held mesh must stay in the outer left quarter");
		}
		else
		{
			Require(frameMin.x >= OuterQuarterBoundary, item.GetName() + ": held mesh must stay in the outer right quarter");
		}

		// 投影後のY座標は画面上辺が1、下辺が-1。上辺の余白とメッシュの高さを画面全体に対する割合へ直す。
		const float topRatio = (1.0f - frameMax.y) * 0.5f;
		Require(topRatio >= minTopRatio,
			item.GetName() + ": held mesh must leave more space above it: " + std::to_string(topRatio));
		const float heightRatio = (frameMax.y - frameMin.y) * 0.5f;
		Require(heightRatio >= minHeight && heightRatio <= maxHeight,
			item.GetName() + ": held mesh height is outside its expected range: " + std::to_string(heightRatio));
	}

	/**
	 * @brief 配布シーンの持ち物で、最終ポーズに合わせた手持ち配置と画面内の見え方を確認する
	 * @param scene プレイヤーと持ち物を含む Play 中の AlphaScene
	 * @details
	 * - 保存データから左手のライターと右手のスロットを復元し、左右の持ち物がそれぞれの手先に合うことを確かめる。
	 * - 右手をバールから瓶に持ち替え、ライターを持ったまま画面内で左右の持ち物が重ならないことを確認する。
	 * - カメラが動いたフレームと左手が到達限界で止まったフレームで、ライターが最終ポーズに追従することを確認する。
	 * - エディターの Pause 中に Grip を調整し、入力とクリップの時間を止めたまま配置を更新できることを確認する。
	 * - モデルを外したときは、カメラから見た目標へライターを配置することを確認する。
	 * - 両手の使用入力を同時に渡し、各アクションを一度だけ処理して瓶の投擲時にワールドスケールを保つことを確認する。
	 */
	void TestPlayerHeldItemFollowsFinalPose(Scene& scene)
	{
		GameObject* actor = scene.FindGameObject("Player");
		GameObject* lighter = scene.FindGameObject("Lighter");
		GameObject* crowbar = scene.FindGameObject("Crowbar");
		GameObject* bottleObject = scene.FindGameObject("Bottle_01");
		Require(actor && lighter && crowbar && bottleObject, "AlphaScene must have the player and the three held items");
		Animator* animator = actor->GetComponent<Animator>();
		PlayerAnimator* body = actor->GetComponent<PlayerAnimator>();
		PlayerMover* mover = actor->GetComponent<PlayerMover>();
		SkeletalMeshRenderer* renderer = actor->GetComponent<SkeletalMeshRenderer>();
		PlayerInventory* inventory = actor->GetComponent<PlayerInventory>();
		LimbIK* left = LimbIK::Find(*actor, LimbRole::LeftArm);
		LimbIK* right = LimbIK::Find(*actor, LimbRole::RightArm);
		LighterItem* item = lighter->GetComponent<LighterItem>();
		ItemComponent* bottle = bottleObject->GetComponent<ItemComponent>();
		Require(animator && body && mover && renderer && inventory && left && right && item && bottle,
			"The production player and items must have their holding components");
		const nlohmann::json lighterSettings = item->SaveComponent();
		MeshRenderer* lighterRenderer = lighter->GetComponent<MeshRenderer>();
		Require(lighterRenderer && lighterRenderer->SaveComponent().at("ModelPass") == lighterSettings.at("ClosedModelKey"),
			"The lighter framing fixture must use the closed model");

		nlohmann::json inventoryData = inventory->SaveComponent();
		GameObject* camera = scene.FindGameObjectByUUID(inventoryData.at("HoldAnchorUUID").get<std::string>());
		GameObject* lighterGrip = scene.FindGameObjectByUUID(lighterSettings.at("GripPointUUID").get<std::string>());
		ItemComponent* crowbarItem = crowbar->GetComponent<ItemComponent>();
		Require(crowbarItem != nullptr, "The crowbar must have an item component");
		GameObject* crowbarGrip = scene.FindGameObjectByUUID(crowbarItem->SaveComponent().at("GripPointUUID").get<std::string>());
		Require(camera && lighterGrip && crowbarGrip, "The holding camera and both Grip objects must be available");
		Transform& cameraTransform = *camera->GetTransform();
		Transform& grip = *lighterGrip->GetTransform();
		Transform& lighterTransform = *lighter->GetTransform();
		Transform& bottleTransform = *bottleObject->GetTransform();
		const Matrix lighterPlacedWorld = lighterTransform.GetWorldMatrix();
		const Matrix crowbarPlacedWorld = crowbar->GetTransform()->GetWorldMatrix();
		const Matrix bottlePlacedWorld = bottleTransform.GetWorldMatrix();

		// 起床演出や移動の入力に左右されないよう、配布シーンの立位の体の配置と待機クリップを使う。
		body->SetEnabled(false);
		mover->SetEnabled(false);
		animator->SetAnimation("Captive_Idle_v01");
		animator->SetAnimationPhase(0.0f);
		animator->Pause();
		cameraTransform.SetLocalPosition(0.0f, mover->GetStandingHeight(), 0.0f);
		cameraTransform.SetLocalRotation(Vector3::Zero);
		StepRuntime(animator, 0.0f);
		actor->LateUpdateRuntime();
		const Matrix leftClipIndex = GetLocalBoneMatrix(*animator, "Index.L", "Hand.L");
		const Matrix rightClipIndex = GetLocalBoneMatrix(*animator, "Index.R", "Hand.R");

		// 所持状態の復元で、左手はライター、右手はバールを持ち、瓶は次のスロットに置く。
		inventoryData["LighterUUID"] = lighter->GetUUID();
		inventoryData["Slots"] = nlohmann::json::array({crowbar->GetUUID(), bottleObject->GetUUID()});
		inventoryData["SelectedSlot"] = 0;
		inventory->LoadComponent(inventoryData);
		inventory->SetEnabled(true);
		inventory->StartRuntime();

		constexpr float FrameTime = 1.0f / 60.0f;
		StepRuntime(actor, FrameTime);
		actor->LateUpdateRuntime();
		Matrix effectorWorld;
		Require(item->IsHeld() && lighterTransform.GetParent() == &cameraTransform && crowbarItem->IsHeld() &&
			inventory->GetSelectedItem() == crowbarItem && left->GetActivePriority() == LimbIKPriority::Hold &&
			right->GetActivePriority() == LimbIKPriority::Hold && left->TryGetEffectorWorldMatrix(effectorWorld),
			"Loading the lighter and crowbar must pose both hands");
		RequireGripAlignment(grip, effectorWorld, "Reachable left-hand grip");

		Matrix rightEffectorWorld;
		Require(right->TryGetEffectorWorldMatrix(rightEffectorWorld), "The right arm must provide a final effector pose");
		RequireGripAlignment(*crowbarGrip->GetTransform(), rightEffectorWorld, "Reachable right-hand grip");

		Matrix handWorld;
		Require(animator->TryGetNodeWorldMatrix("Hand.L", handWorld, true), "The Captive left hand bone must have a final pose");
		const Vector3 leftPalm(-0.017367f, 0.059986f, 0.010044f);
		Require((Vector3::Transform(leftPalm, handWorld) - effectorWorld.Translation()).Length() < PositionTolerance,
			"The left-hand effector must use the authored Captive palm offset");
		Require(animator->TryGetNodeWorldMatrix("Hand.R", handWorld, true), "The Captive right hand bone must have a final pose");
		// 手のひらのオフセットをボーン行列に掛け、手首の原点で持ち物を配置する実装を検出する。
		const Vector3 rightPalm(0.017359f, 0.059986f, 0.010036f);
		Require((Vector3::Transform(rightPalm, handWorld) - rightEffectorWorld.Translation()).Length() < PositionTolerance,
			"The hand effector must use the authored Captive palm offset");
		RequireHeldItemFraming(*lighter, cameraTransform, lighterPlacedWorld, LimbRole::LeftArm, 0.65f, 0.14f, 0.19f);
		RequireHeldItemFraming(*crowbar, cameraTransform, crowbarPlacedWorld, LimbRole::RightArm, 0.35f, 0.55f, 0.64f);

		FingerCurl* leftCurl = FingerCurl::Find(*actor, LimbRole::LeftArm);
		FingerCurl* rightCurl = FingerCurl::Find(*actor, LimbRole::RightArm);
		Require(leftCurl && rightCurl, "The production player must have both finger modifiers");
		const float leftMaxAngle = leftCurl->SaveComponent().at("IndexMaxAngles").at("x").get<float>();
		const float rightMaxAngle = rightCurl->SaveComponent().at("IndexMaxAngles").at("x").get<float>();
		const auto settleGrip = [&]()
		{
			// ブレンド時間より長く通常更新を回し、選択中のアイテムが指定するウェイトへ到達させる。
			for (int frame = 0; frame < 12; ++frame)
			{
				StepRuntime(actor, FrameTime);
				actor->LateUpdateRuntime();
			}
		};
		settleGrip();
		const float lighterAngle = CalculateAxisAngleDegrees(leftClipIndex, GetLocalBoneMatrix(*animator, "Index.L", "Hand.L"));
		const float crowbarAngle = CalculateAxisAngleDegrees(rightClipIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R"));
		Require(std::fabs(lighterAngle - leftMaxAngle * item->GetGripCurl()) < HandAngleToleranceDegrees &&
			std::fabs(crowbarAngle - rightMaxAngle * crowbarItem->GetGripCurl()) < HandAngleToleranceDegrees,
			"Inventory must send the lighter's grip to the left hand and the crowbar's grip to the right hand");

		Require(inventory->SelectSlot(1) && inventory->GetSelectedItem() == bottle, "Bottle must be selected from the inventory");
		StepRuntime(actor, FrameTime);
		actor->LateUpdateRuntime();
		Require(item->IsHeld() && left->GetActivePriority() == LimbIKPriority::Hold &&
			left->TryGetEffectorWorldMatrix(effectorWorld), "Switching right-hand items must keep holding the lighter");
		RequireGripAlignment(grip, effectorWorld, "Lighter grip after switching the right-hand item");
		RequireHeldItemFraming(*bottleObject, cameraTransform, bottlePlacedWorld, LimbRole::RightArm, 0.40f, 0.51f, 0.59f);
		const float switchingAngle = CalculateAxisAngleDegrees(rightClipIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R"));
		const float bottleAngle = rightMaxAngle * bottle->GetGripCurl();
		Require(std::fabs(switchingAngle - bottleAngle) < std::fabs(crowbarAngle - bottleAngle) &&
			std::fabs(switchingAngle - bottleAngle) > HandAngleToleranceDegrees,
			"The right fingers must blend from the crowbar to the bottle");
		settleGrip();
		Require(std::fabs(CalculateAxisAngleDegrees(rightClipIndex, GetLocalBoneMatrix(*animator, "Index.R", "Hand.R")) -
			bottleAngle) < HandAngleToleranceDegrees &&
			std::fabs(CalculateAxisAngleDegrees(leftClipIndex, GetLocalBoneMatrix(*animator, "Index.L", "Hand.L")) -
			lighterAngle) < HandAngleToleranceDegrees,
			"Switching right-hand items must preserve the left-hand grip");

		// 手先の目標を渡した後でカメラを動かし、別の GameObject の通常更新が終わった直後を再現する。
		const Vector3 previousHand = effectorWorld.Translation();
		StepRuntime(actor, FrameTime);
		cameraTransform.SetLocalRotation(8.0f, 0.0f, 0.0f);
		actor->LateUpdateRuntime();
		const Matrix targetLocal = Matrix::CreateFromQuaternion(item->GetHeldEffectorRotation()) *
			Matrix::CreateTranslation(item->GetHeldEffectorPosition());
		const Matrix targetWorld = targetLocal * cameraTransform.GetWorldMatrix();
		Require(left->TryGetEffectorWorldMatrix(effectorWorld) &&
			(effectorWorld.Translation() - previousHand).Length() > PositionTolerance &&
			(effectorWorld.Translation() - targetWorld.Translation()).Length() < PositionTolerance &&
			CalculateAxisAngleDegrees(effectorWorld, targetWorld) <= HandAngleToleranceDegrees,
			"The reachable hand target must follow the updated camera in the same frame");
		RequireGripAlignment(grip, effectorWorld, "Moved camera");

		item->LoadComponent({{"HeldPosition", {{"x", 0.0f}, {"y", 0.0f}, {"z", 100.0f}}}});
		StepRuntime(actor, FrameTime);
		actor->LateUpdateRuntime();
		const Vector3 farTarget = Vector3::Transform(item->GetHeldEffectorPosition(), cameraTransform.GetWorldMatrix());
		Require(left->TryGetEffectorWorldMatrix(effectorWorld) &&
			(effectorWorld.Translation() - farTarget).Length() > 10.0f,
			"The left hand must stop short of an unreachable target");
		RequireGripAlignment(grip, effectorWorld, "Unreachable grip");

		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsPaused() && !InputAction::IsEnabled(), "Editor Pause must disable gameplay input");
		animator->Play();
		const float timeBeforePause = animator->GetAnimationTime();
		const Vector3 itemBeforeEdit = lighterTransform.GetLocalPosition();
		grip.SetLocalPosition(grip.GetLocalPosition() + Vector3(0.01f, 0.0f, 0.0f));
		const bool wasLit = item->IsLit();
		toggleLighterTriggered = true;
		Time::BeginFrame(0.1f);
		scene.UpdateEditorPaused(0.1f);
		toggleLighterTriggered = false;
		Require(animator->GetAnimationTime() == timeBeforePause && item->IsLit() == wasLit &&
			left->GetActivePriority() == LimbIKPriority::Hold && left->TryGetEffectorWorldMatrix(effectorWorld) &&
			(lighterTransform.GetLocalPosition() - itemBeforeEdit).Length() > PositionTolerance,
			"Editing the Grip in Pause must update the item without advancing the clip or toggling the lighter");
		RequireGripAlignment(grip, effectorWorld, "Edited grip in Pause");
		manager.RequestResumePlayMode();
		manager.ApplyPendingChanges();
		Require(!manager.IsPaused(), "Simulation must resume after editing the grip");
		// このテストは Game::Update を呼ばないため、通常の再開フレームで行う入力の有効化を再現する。
		InputAction::SetEnabled(true);

		renderer->SetModel("");
		item->LoadComponent({{"HeldPosition", lighterSettings.at("HeldPosition")}});
		StepRuntime(actor, FrameTime);
		actor->LateUpdateRuntime();
		Require(!left->TryGetEffectorWorldMatrix(effectorWorld) && item->IsHeld(),
			"The held item must remain visible when the model has no final pose");
		RequireGripAlignment(grip, targetWorld, "Fallback without a final pose");

		// 投げる動きでは最終ポーズが必要なため、配置のフォールバック確認後に実モデルを戻す。
		renderer->SetModel("Captive_Mesh");
		// 既存シーンの点灯状態に依存せず、閉じたモデルから点火時の差し替えを確認する。
		LightComponent* flame = item->FindFlameLight();
		Require(flame && bottle->IsHeld(), "The lighter must have its flame light and the bottle must be held");
		flame->SetEnabled(false);
		aimItemPressed = true;
		const Matrix gripBeforeIgnition = grip.GetWorldMatrix();
		useItemTriggered = true;
		toggleLighterTriggered = true;

		InputAction::ChangeActionMap(ActionMap::UI);
		StepRuntime(actor, FrameTime);
		Require(!item->IsLit() && bottle->IsHeld(), "Using items must be disabled while the UI action map is open");
		InputAction::ChangeActionMap(ActionMap::Player);

		Time::SetGamePaused(true);
		StepRuntime(actor, FrameTime);
		Require(!item->IsLit() && bottle->IsHeld(), "Using items must be disabled during game pause");
		Time::SetGamePaused(false);

		useItemReads = 0;
		toggleLighterReads = 0;
		StepRuntime(actor, FrameTime);
		// 同じ入力が複数の通常更新から見えても、左右ともそのフレームで一度だけ読み取る。
		actor->UpdateRuntime();
		actor->LateUpdateRuntime();
		useItemTriggered = false;
		toggleLighterTriggered = false;
		Require(useItemReads == 1 && toggleLighterReads == 1,
			"Both action triggers must be read once during repeated updates in a frame");
		Require(item->IsLit() && item->IsHeld(),
			"The simultaneous press must ignite the lighter and keep holding it");
		Require(lighterRenderer->SaveComponent().at("ModelPass") == lighterSettings.at("OpenModelKey"),
			"Ignition must switch to the open model");
		RequireGripAlignment(grip, gripBeforeIgnition, "Lighter placement when the model changes");
		RequireHeldItemFraming(*lighter, cameraTransform, lighterPlacedWorld, LimbRole::LeftArm, 0.65f, 0.18f, 0.24f);
		Require(bottle->IsHeld(), "The simultaneous press must begin winding up without releasing the bottle");
		for (int frame = 0; frame < 60 && bottle->IsHeld(); ++frame)
		{
			StepRuntime(actor, FrameTime);
			actor->LateUpdateRuntime();
		}
		Require(!bottle->IsInInventory() && inventory->GetSelectedItem() == crowbarItem,
			"The simultaneous press must release the selected bottle and switch to the next right-hand slot");

		constexpr float ScaleTolerance = 0.00001f;
		Require((MathUtility::GetAxisScales(bottleTransform.GetWorldMatrix()) -
			MathUtility::GetAxisScales(bottlePlacedWorld)).Length() < ScaleTolerance,
			"Releasing the bottle must preserve its placed size");

		toggleLighterTriggered = true;
		StepRuntime(actor, FrameTime);
		toggleLighterTriggered = false;
		Require(!item->IsLit() && lighterRenderer->SaveComponent().at("ModelPass") == lighterSettings.at("ClosedModelKey"),
			"Pressing the lighter action again next frame must extinguish it");
	}

	/**
	 * @brief Prefab の生成と更新で、左右の腕をそれぞれ取得できることを確認する
	 * @details
	 * - 左右を付けた GameObject から Prefab を作り、実際の型登録で再生成する。
	 * - Prefab の更新後も、保存した番号から左右のコンポーネントを探し直せることを確かめる。
	 */

	/**
	 * @brief 実モデルと瓶の Prefab を使い、遅延投擲・取り消し・Pause と予測位置の一致を検証する
	 * @param scene 配布 Player がいる Play 中のシーン
	 * @param renderer 一人称のモーションを画像へ出力する描画先
	 * @details
	 * - 保存したモーションを復元し、重複した使用や同一フレームの更新で再生をやり直さないことを確認する。
	 * - Pause 中の姿勢を保持し、再開後に一度だけ、使用キーに合わせた瓶の位置から投げる。
	 * - 持ち替え・右腕の演出・瓶の破棄では投擲を取り消す。
	 */
	void TestBottleUseMotion(Scene& scene, Renderer& renderer)
	{
		GameObject* actor = scene.FindGameObject("Player");
		PlayerInventory* inventory = actor->GetComponent<PlayerInventory>();
		LimbIK* right = LimbIK::Find(*actor, LimbRole::RightArm);
		GameObject* crowbar = scene.FindGameObject("Crowbar");
		nlohmann::json inventoryData = inventory->SaveComponent();
		GameObject* camera = scene.FindGameObjectByUUID(inventoryData.at("HoldAnchorUUID").get<std::string>());
		// 飛行の最初のステップを遮蔽物から離れた場所で比較し、部屋の壁への接触を混ぜない。
		actor->GetTransform()->SetWorldPosition({0.0f, 1000.0f, 0.0f});
		camera->GetTransform()->SetLocalRotation(Vector3::Zero);
		const auto prepareBottle = [&]() -> BottleItem*
		{
			GameObject* object = PrefabUtility::InstantiatePrefab("BottlePrefab");
			Require(object != nullptr, "Bottle prefab must instantiate");
			scene.StartRuntime();
			BottleItem* bottle = object->GetComponent<BottleItem>();
			Require(bottle && bottle->GetUseMotion(), "The production bottle must contain its throw motion");
			const nlohmann::json saved = bottle->SaveComponent();
			bottle->LoadComponent(saved);
			Require(bottle->SaveComponent() == saved, "Bottle motion keys and time curve must round-trip");
			inventoryData["Slots"] = nlohmann::json::array({object->GetUUID(), crowbar->GetUUID()});
			inventoryData["SelectedSlot"] = 0;
			inventory->LoadComponent(inventoryData);
			inventory->StartRuntime();
			return bottle;
		};
		BottleItem* bottle = prepareBottle();
		aimItemPressed = false;
		const auto tick = [&](float deltaTime)
		{
			Time::BeginFrame(deltaTime);
			actor->UpdateRuntime();
			actor->UpdateRuntime();
			bottle->UpdateRuntime();
			actor->LateUpdateRuntime();
		};
		const auto capture = [&](const wchar_t* filename)
		{
			renderer.BeginScenePass();
			camera->GetComponent<CameraComponent>()->SetCamera(&renderer);
			LightConstantBuffer lights{};
			lights.cameraPosition = camera->GetTransform()->GetWorldPosition();
			lights.ambientColor = Vector3(0.8f);
			renderer.SetLightData(lights);
			actor->Draw(&renderer);
			bottle->GetOwner()->Draw(&renderer);
			const std::filesystem::path path = std::filesystem::current_path().parent_path() / "x64" / "AimCheck" / filename;
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), GetBoundTarget().Get(),
				GUID_ContainerFormatPng, path.c_str())), "Save first-person bottle motion");
		};
		tick(0.016f);
		capture(L"bottle-held.png");
		Require(!bottle->IsAiming() && bottle->GetTrajectoryPoints().empty() && !inventory->UseSelectedItem(),
			"A bottle must neither show a trajectory nor throw without holding aim");
		aimItemPressed = true;
		inventory->UpdateUnscaled();
		tick(0.1f);
		Require(bottle->IsAiming() && bottle->IsHeld() && !bottle->GetTrajectoryPoints().empty() && bottle->GetAimElapsed() > 0.0f,
			"Holding aim alone must raise the bottle and show its trajectory without throwing");
		capture(L"bottle-aimed.png");
		Require(inventory->UseSelectedItem() && !inventory->UseSelectedItem(), "Repeated use must not restart the wind-up");
		tick(0.1f);
		Require(bottle->IsHeld() && right->GetActivePriority() == LimbIKPriority::Use, "The right hand must wind up before release");
		Require(!bottle->GetTrajectoryPoints().empty(), "The wind-up must retain its trajectory preview");
		capture(L"bottle-wind-up.png");
		const Vector3 predictedOrigin = bottle->GetTrajectoryPoints().front();
		const Matrix beforePause = bottle->GetOwner()->GetTransform()->GetWorldMatrix();
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		actor->UpdateEditor(1.0f);
		actor->LateUpdateEditor(0.0f);
		Require(bottle->IsHeld() && !inventory->UseSelectedItem(), "Pause must not use or restart the motion");
		Require((beforePause.Translation() - bottle->GetOwner()->GetTransform()->GetWorldPosition()).Length() < 0.001f,
			"Pause must retain the wind-up pose");
		manager.RequestResumePlayMode();
		manager.ApplyPendingChanges();
		// 本番の Game::Update と同様、Play の次フレームでゲーム入力を有効に戻す。
		InputAction::SetEnabled(true);
		tick(0.2f);
		capture(L"bottle-wind-up.png");
		Require(bottle->IsHeld(), "Resuming must continue from the paused elapsed time");
		tick(0.3f);
		Require(!bottle->IsInInventory(), "A step across useTime must release the bottle");
		capture(L"bottle-release.png");
		const Vector3 releasePosition = bottle->GetOwner()->GetTransform()->GetWorldPosition();
		const float predictionError = (predictedOrigin - releasePosition).Length();
		std::cout << "G-2 release origin error: " << predictionError << '\n';
		Require(predictionError < 0.02f, "The actual release origin must match the preview at useTime");
		const nlohmann::json throwSettings = bottle->SaveComponent();
		const ProjectileMath::ProjectileData expected = ProjectileMath::AdvanceFlight({releasePosition,
			ProjectileMath::CalculateInitialVelocity(camera->GetTransform()->GetForward(),
				throwSettings.at("ThrowAngle").get<float>(), throwSettings.at("ThrowForce").get<float>())},
			throwSettings.at("Gravity").get<float>(), 0.01f);
		StepRuntime(bottle, 0.01f);
		Require((bottle->GetOwner()->GetTransform()->GetWorldPosition() - expected.position).Length() < 0.001f,
			"The bottle must start flying on the next update in the key's forward direction");

		for (const float pitch : {-20.0f, 20.0f})
		{
			bottle = prepareBottle();
			camera->GetTransform()->SetLocalRotation(pitch, 0.0f, 0.0f);
			Vector3 usePosition;
			Quaternion useRotation;
			const HandMotionDefinition& motion = *bottle->GetUseMotion();
			Require(HandMotion::TryEvaluate(motion, HandMotion::GetUseElapsed(motion), usePosition, useRotation), "Use key must evaluate");
			const Vector3 origin = (bottle->GetHeldItemToAnchorMatrix(usePosition, useRotation) *
				camera->GetTransform()->GetWorldMatrix()).Translation();
			Require(inventory->UseSelectedItem(), "Looking up or down must allow the wind-up");
			tick(0.6f);
			const float error = (bottle->GetOwner()->GetTransform()->GetWorldPosition() - origin).Length();
			std::cout << "G-2 release origin error at pitch " << pitch << ": " << error << '\n';
			Require(!bottle->IsHeld() && error < 0.02f, "Looking up or down must release from the predicted reachable key");
		}
		camera->GetTransform()->SetLocalRotation(Vector3::Zero);

		bottle = prepareBottle();
		aimItemPressed = true;
		Require(inventory->UseSelectedItem(), "Aiming must allow starting a throw");
		tick(0.02f);
		aimItemPressed = false;
		inventory->UpdateUnscaled();
		Require(!bottle->IsAiming() && bottle->GetTrajectoryPoints().empty(),
			"Releasing aim must clear the preview immediately");
		tick(0.6f);
		Require(bottle->IsHeld() && right->GetActivePriority() == LimbIKPriority::Hold &&
			bottle->GetAimElapsed() == 0.0f && !inventory->UseSelectedItem(),
			"Releasing aim before useTime must cancel the throw and lower the bottle");

		aimItemPressed = true;
		tick(0.6f);
		Require(bottle->IsHeld() && bottle->GetAimElapsed() > 0.0f, "Holding aim must settle at the ready pose");
		// 本番と同じ次の描画フレームで、構え終わったポーズを確定してから記録する。
		tick(1.0f / 60.0f);
		capture(L"bottle-aimed-ready.png");
		Require(inventory->UseSelectedItem(), "A fully aimed bottle must allow throwing");
		tick(0.2f);
		Require(!bottle->IsHeld(), "A ready bottle must throw from the raised pose without repeating the full wind-up");

		bottle = prepareBottle();
		Require(inventory->UseSelectedItem(), "The next wind-up must start");
		inventory->SelectSlot(1);
		inventory->SelectSlot(0);
		tick(0.6f);
		Require(bottle->IsHeld() && right->GetActivePriority() == LimbIKPriority::Hold,
			"Switching away and back must cancel the original throw");

		Require(inventory->UseSelectedItem(), "A fresh wind-up must start after cancellation");
		Time::BeginFrame(0.6f);
		actor->UpdateRuntime();
		LimbIKRequest staging;
		staging.priority = LimbIKPriority::Staging;
		staging.space = LimbIKTargetSpace::ClipHandOffset;
		staging.wristOffset = {0.0f, 0.1f, 0.0f};
		staging.requester = crowbar->GetComponent<ItemComponent>();
		right->Request(staging);
		actor->LateUpdateRuntime();
		Require(bottle->IsHeld() && right->GetActivePriority() == LimbIKPriority::Staging,
			"Staging at the release frame must cancel the throw and keep the bottle in hand");
		Matrix effector;
		Require(right->TryGetEffectorWorldMatrix(effector), "Staging must yield a real hand pose");
		GameObject* grip = scene.FindGameObjectByUUID(bottle->SaveComponent().at("GripPointUUID").get<std::string>());
		RequireGripAlignment(*grip->GetTransform(), effector, "Bottle during staging cancellation");
		tick(0.6f);
		Require(bottle->IsHeld(), "A cancelled throw must not resume after staging ends");

		Require(inventory->UseSelectedItem(), "A final wind-up must start");
		bottle->GetOwner()->Destroy();
		tick(0.6f);
		Require(!inventory->GetSelectedItem(), "A destroyed bottle must cancel safely without using another slot");
	}

	void TestLimbIKPrefab()
	{
		GameObject* root = GameObject::Instantiate("E2BothArms");
		root->AddComponent<LimbIK>();
		root->AddComponent<LimbIK>()->LoadComponent({{"LimbRole", 1}});
		const nlohmann::json saved = PrefabUtility::BuildPrefabJson(root);
		GameObject* instance = PrefabUtility::InstantiatePrefabJson(saved, "E2BothArms");
		Require(instance && LimbIK::Find(*instance, LimbRole::LeftArm) && LimbIK::Find(*instance, LimbRole::RightArm),
			"Prefab restores both LimbIK components");
		Scene* scene = SceneManager::GetInstance().GetCurrentScene();
		// Prefab の更新は Edit 中に行うため、元のインスタンスを編集シーンへ登録する。
		scene->StartEditor();
		GameObject* updated = PrefabUtility::UpdateInstanceFromJson(instance, saved);
		Require(updated && LimbIK::Find(*updated, LimbRole::LeftArm) && LimbIK::Find(*updated, LimbRole::RightArm),
			"Find both limbs again after a prefab update");
		updated->Destroy();
		root->Destroy();
	}

	/**
	 * @brief AlphaSceneのWardenで、覗き込みクリップと接触中の腕のIKを確かめる
	 *
	 * ゲーム側の処理でポーズが変わらないよう、シーンの更新は最初だけにして、描画コンポーネントを直接呼ぶ。
	 */
	void TestLimbIKOnWarden()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		SkeletalMeshRenderer* meshRenderer = enemy->GetComponent<SkeletalMeshRenderer>();
		Require(meshRenderer != nullptr, "Enemy must have its skeletal mesh");
		// ポーズは周りの物に左右されないが、家の中の他の処理と関わらないよう、ステージから離れた場所へ移す。
		enemy->GetTransform()->SetWorldPosition(Vector3(0.0f, -1000.0f, 0.0f));

		constexpr UINT Width = 320;
		constexpr UINT Height = 180;
		HWND window = CreateWindowExW(0, L"STATIC", L"Limb IK test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		Animator* playback = enemy->GetComponent<Animator>();
		Require(playback != nullptr, "Enemy must have an Animator");
		// 自動再生を止め、各テストが指定した時刻のポーズを読み取れるようにする。
		playback->SetAnimation("Warden_Ledge_Peek_v40");
		playback->Pause();
		// バインド行列は、描画しているモデルから取る。モデルを名前で別に読み込むと、
		// 敵のモデルが新しい版に変わったときに、描画とは違うモデルの値で比べてしまうため。
		const SkeletalMesh* mesh = meshRenderer->GetMesh();
		Require(mesh != nullptr, "Enemy must have a loaded skeletal model for the forearm bind poses");
		TestAnimatedForearmTwist(*meshRenderer, renderer, *mesh);
		playback->SetAnimation("Warden_Low_Peek_v41");
		playback->Pause();
		playback->SetAnimationPhase(ContactTimeSeconds / PeekClipSeconds);
		// 読み込みに失敗するとバインドポーズのままでもねじれ差がゼロになり得るため、再生位置も確かめる。
		Require(std::fabs(playback->GetAnimationTime() - ContactTimeSeconds) <= 0.05f, "Low peek clip must reach the contact time");
		TestAnimatedForearmTwist(*meshRenderer, renderer, *mesh);

		// この後の腕の到達距離と補正量は、高い壁に手をつくポーズを基準にしている。
		playback->SetAnimation("Warden_Ledge_Peek_v40");
		playback->Pause();

		// 腕のIKは、左手を壁についている時刻のポーズで確かめる。
		playback->SetAnimationPhase(ContactTimeSeconds / PeekClipSeconds);
		// クリップの長さが変わると別の時刻のポーズになり、手が壁から離れた場面を確かめてしまうため、実際の再生時刻を確かめる。
		Require(std::fabs(playback->GetAnimationTime() - ContactTimeSeconds) <= 0.05f, "The peek clip must be posed at the contact time");

		const ArmPose animated = DrawWithoutLimbIK(*meshRenderer, renderer);
		TestWristFollowsOffset(*meshRenderer, renderer, animated);
		TestWeightScalesOffset(*meshRenderer, renderer, animated);
		TestForearmTwistFollowsForearm(*meshRenderer, renderer, animated);
		TestHandKeepsAnimatedOrientation(*meshRenderer, renderer, animated);
		TestUnreachableTargetStopsAtReachLimit(*meshRenderer, renderer, animated);
		TestRequestLastsOneSkinning(*meshRenderer, renderer, animated);
		TestMissingBoneKeepsAnimation(*meshRenderer, renderer, animated);
		TestModelReplacement(renderer);
		TestPoseRecord(renderer);
		TestBindPoseWithoutAnimator(renderer);
		TestLateUpdateLimbRequests();
		TestLimbIKPriorities(*scene);
		TestFingerCurlOnCaptive();
		TestWeaponHitbox(renderer, enemy->GetTransform()->GetLocalScale());
		TestHeldMinuteHandDoesNotRequestLimbIK(*scene);
		TestLighterInventoryRules(*scene);
		TestPlayerHeldItemFollowsFinalPose(*scene);
		TestBottleUseMotion(*scene, renderer);

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		TestLimbIKPrefab();
	}
}

/** @brief Wardenの腕の補正とプレイヤーの手持ち配置を、実際のモデルとクリップで検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		TestLimbIKOnWarden();

		manager.Uninit();
		std::cout << "PASS: animated forearm twist, wrist offset, weight, forearm twist IK, hand orientation, reach limit, one-shot request, missing bones, both hand placement, left lighter inventory and input, finger curl blending and isolation\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
