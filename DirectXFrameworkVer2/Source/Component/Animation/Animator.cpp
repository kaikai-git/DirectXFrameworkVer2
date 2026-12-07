#include "Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "IAnimationEventReceiver.h"
#include "Physics/MathUtility.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include "TwoBoneIK.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief 単位ベクトルの水平面からの高さ角を求める
	 * @param direction 単位ベクトル
	 * @return 上向きを正とする角度（ラジアン）
	 */
	float CalculateElevationAngle(const Vector3& direction)
	{
		// 誤差で1をわずかに超えるとasinが不正値を返すため、定義域へ収める。
		return std::asin(std::clamp(direction.y, -1.0f, 1.0f));
	}

	/**
	 * @brief 目標方向を、体の正面を基準とした左右・上下の可動範囲内へ収める
	 * @details
	 * - 真上・真下が目標なら、左右の基準に体の正面を使う
	 * - 左右と上下の角度を制限し、制限後の角度から向きを組み立てる
	 * @param direction 目標方向の単位ベクトル
	 * @param bodyForward 体の正面の水平な単位ベクトル
	 * @param maxYaw 左右の最大角度（ラジアン）
	 * @param maxPitch 上下の最大角度（ラジアン）
	 * @return 可動範囲内へ収めた単位ベクトル
	 */
	Vector3 ClampLookDirection(const Vector3& direction, const Vector3& bodyForward, float maxYaw, float maxPitch)
	{
		Vector3 horizontal;
		// 真上・真下の目標は左右の向きが定まらないため、体の正面方向で上下だけを向く。
		if (!MathUtility::TryGetHorizontalDirection(direction, horizontal))
		{
			horizontal = bodyForward;
		}

		// 首が真後ろまで回ると不自然なため、体の正面からの角度を制限してから方向を組み立て直す。
		const float yaw = std::clamp(MathUtility::CalculateYawAngle(bodyForward, horizontal), -maxYaw, maxYaw);
		const float pitch = std::clamp(CalculateElevationAngle(direction), -maxPitch, maxPitch);
		const Vector3 clampedHorizontal = Vector3::TransformNormal(bodyForward, Matrix::CreateRotationY(yaw));
		return clampedHorizontal * std::cos(pitch) + Vector3::Up * std::sin(pitch);
	}

	/**
	 * @brief fromをtoへ近づける回転を、左右（ヨー）と上下（ピッチ）の回転だけで求める
	 * @details
	 * - どちらかの方向が真上・真下で、左右が定まらなければ単位行列を返す
	 * - 左右を合わせた後の視線から上下の回転軸を求め、左右から上下の順に回転を合成する
	 *
	 * 2方向間の最短回転をそのまま使うと、斜め上の目標などで頭が横に傾く（ロールが生じる）。
	 * 首の動きとして自然になるよう、上方向まわりで左右を合わせてから、視線の左右軸まわりで上下を合わせる。
	 * @param from 現在の向きの単位ベクトル
	 * @param to 目標の向きの単位ベクトル
	 * @param fraction 目標までの角度のうち回す割合（0～1）
	 * @return fromへ掛けるとtoへ近づくワールド空間の回転行列
	 */
	Matrix CalculateYawPitchRotation(const Vector3& from, const Vector3& to, float fraction)
	{
		Vector3 fromHorizontal;
		Vector3 toHorizontal;
		// 真上・真下を向いていると左右の向きが定まらず、回転が暴れるため回さない。
		if (!MathUtility::TryGetHorizontalDirection(from, fromHorizontal) || !MathUtility::TryGetHorizontalDirection(to, toHorizontal))
		{
			return Matrix::Identity;
		}

		const Matrix yawRotation =
			Matrix::CreateRotationY(MathUtility::CalculateYawAngle(fromHorizontal, toHorizontal) * fraction);

		// 上方向まわりの回転は高さ角を変えないため、ヨー回転後の視線の高さ角はfromのまま。
		// 水平な視線と上方向の外積は視線の左右軸になり、その軸まわりに回すと高さ角だけが変わる。
		const Vector3 yawedHorizontal = Vector3::TransformNormal(fromHorizontal, yawRotation);
		const Vector3 pitchAxis = yawedHorizontal.Cross(Vector3::Up);
		const float pitchAngle = (CalculateElevationAngle(to) - CalculateElevationAngle(from)) * fraction;
		const Matrix pitchRotation = Matrix::CreateFromAxisAngle(pitchAxis, pitchAngle);

		// 行ベクトルへ右から掛けるため、ヨーを先に、ピッチを後に適用する順で合成する。
		return yawRotation * pitchRotation;
	}

	/**
	 * @brief nodeがancestor自身か、その子孫かを親をたどって調べる
	 * @param mesh 階層を持つモデル
	 * @param ancestor 祖先の候補
	 * @param node 調べるノード
	 * @return ancestorの部分木に含まれる場合はtrue
	 */
	bool IsInSubtree(const SkeletalMesh& mesh, int ancestor, int node)
	{
		for (int current = node; current >= 0; current = mesh.GetParentNodeIndex(current))
		{
			if (current == ancestor)
			{
				return true;
			}
		}
		return false;
	}
}

/** @details
 * - 同じ GameObject で後から更新される部品がそのフレームの再生状態を参照できるよう、更新順を 0 にする
 */
Animator::Animator(GameObject* owner) : Component(owner, 0)
{
	RegisterBoolProperty("Playing", "再生中", mPlaying);
	RegisterBoolProperty("Loop", "ループ再生", mLoop);
	RegisterFloatProperty("PlaybackSpeed", "再生速度", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);
}

/**
 * @details
 * - 再生中のクリップを混ぜ、親から順に掛け合わせてモデルのルート空間の姿勢を求める
 * - 腕の IK と顔向けを順に適用し、次回の評価に同じ指定を持ち越さないよう重みを戻す
 */
void Animator::EvaluatePose(const SkeletalMesh& mesh, const Matrix& modelToWorld, std::vector<Matrix>& nodePose)
{
	mBlender.EvaluateLocalPose(mesh, mLocalPose);
	mesh.BuildModelPose(mLocalPose, nodePose);
	// 混ぜ終えた姿勢で腕を補正し、体の補正が終わってから最終的な頭の位置を使って視線を求める。
	ApplyLimbIK(mesh, modelToWorld, nodePose);
	ApplyLookAt(mesh, modelToWorld, nodePose);
	mLimbIKWeight = 0.0f;
	mLookAtWeight = 0.0f;
}

/**
 * @details
 * - 目標と骨の設定を更新し、新しい指定で前回の指定を置き換える
 * - 補間率を範囲内に収め、次の姿勢の評価まで保存する
 */
void Animator::SetLookAt(const Vector3& targetPosition, float weight, const LookAtSettings& settings)
{
	mLookAtTarget = targetPosition;
	mLookAtWeight = std::clamp(weight, 0.0f, 1.0f);
	mLookAtSettings = settings;
}

/**
 * @details
 * - 手首のずれと重みを次の姿勢の評価に渡す
 * - ずれを適用する骨と、腕を伸ばしてよい割合を更新する
 */
void Animator::SetLimbIK(const Vector3& wristOffset, float weight, const LimbIKSettings& settings)
{
	SetLimbIKOffset(wristOffset, weight);
	mLimbIKSettings = settings;
}

void Animator::SetLimbIKOffset(const Vector3& wristOffset, float weight)
{
	mLimbIKWristOffset = wristOffset;
	mLimbIKWeight = std::clamp(weight, 0.0f, 1.0f);
}

/**
 * @details
 * - 腕の指定と必要な骨がそろっていなければ終了し、前腕の子孫への二重回転を除く
 * - 現在の関節位置をワールド空間へ移し、手首の目標を決めて上腕と前腕の回転を解く
 * - 肩から順に回して手首を目標へ近づけ、最後に手を元の向きへ戻す
 */
void Animator::ApplyLimbIK(const SkeletalMesh& mesh, const Matrix& modelToWorld, std::vector<Matrix>& nodePose)
{
	if (!mTransform || mLimbIKWeight <= 0.0f)
	{
		return;
	}

	const int upperIndex = mesh.FindNodeIndex(mLimbIKSettings.upperNodeName);
	const int lowerIndex = mesh.FindNodeIndex(mLimbIKSettings.lowerNodeName);
	const int endIndex = mesh.FindNodeIndex(mLimbIKSettings.endNodeName);
	if (upperIndex < 0 || lowerIndex < 0 || endIndex < 0)
	{
		return;
	}

	int followerIndex = -1;
	if (!mLimbIKSettings.elbowFollowerNodeName.empty())
	{
		followerIndex = mesh.FindNodeIndex(mLimbIKSettings.elbowFollowerNodeName);
		// 前腕に付いた皮の一部がこの骨で動くため、見つからないまま前腕だけを回すと肘のあたりが裂ける。
		// 裂けた腕を見せるより、アニメーションのままにする。
		if (followerIndex < 0)
		{
			return;
		}
		// 前腕の子孫を指定すると、前腕の回転が親から伝わった上にもう一度掛かり、2倍回ってしまう。
		if (IsInSubtree(mesh, lowerIndex, followerIndex))
		{
			followerIndex = -1;
		}
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 手首をずらす量はワールド空間で与えられるため、IKもワールド空間で解く。
	const Matrix rootToWorld = mesh.GetGlobalInverse() * modelToWorld;
	const Matrix worldToRoot = rootToWorld.Invert();

	// 各ノードの姿勢行列の平行移動成分は、そのノードの付け根の位置になる。
	const Vector3 shoulder = (nodePose[upperIndex] * rootToWorld).Translation();
	const Vector3 elbow = (nodePose[lowerIndex] * rootToWorld).Translation();
	const Vector3 wrist = (nodePose[endIndex] * rootToWorld).Translation();

	// ずらす量に重みを掛けた点を目標にする。0ではアニメーションの手首、1ではずらし切った位置になり、
	// 呼び出し側は重みを滑らかに変えるだけで、手を合わせ始める・離すときの動きを作れる。
	const Vector3 target = wrist + mLimbIKWristOffset * mLimbIKWeight;

	TwoBoneIKResult solved;
	if (!SolveTwoBoneIK(shoulder, elbow, wrist, target, mLimbIKSettings.maxReachRatio, solved))
	{
		return;
	}

	// IKの回転はワールド空間で求めてあるため、関節の位置を中心に回すワールドの変換を作り、
	// ApplyLookAtと同じく「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直して、姿勢行列へ後から掛ける
	const auto rotateSubtree = [&](int nodeIndex, const Vector3& pivot, const Matrix& rotation)
		{
			// 関節を中心に回すため、関節を原点へ移してから回転し、元の位置へ戻す。
			const Matrix worldTransform = Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);
			mesh.TransformNodeSubtree(nodeIndex, rootToWorld * worldTransform * worldToRoot, nodePose);
		};

	// 肩を中心に上腕から先を回し、肘を新しい位置へ動かす。前腕・手・前腕と一緒に動く骨も子孫として一緒に回る。
	rotateSubtree(upperIndex, shoulder, solved.upperRotation);

	// 新しい肘を中心に前腕から先を回し、手首を目標へ合わせる。
	rotateSubtree(lowerIndex, solved.elbowPosition, solved.lowerRotation);
	// forearm_twist.Lのような骨は上腕の子で前腕の子ではないため、前腕の回転が伝わらない。
	// 前腕と同じ回転を掛けないと、その骨に付いた前腕の皮がアニメーションの位置に残り、肘のあたりが裂ける。
	if (followerIndex >= 0)
	{
		rotateSubtree(followerIndex, solved.elbowPosition, solved.lowerRotation);
	}

	// 手から先にも上腕と前腕の回転がそのまま伝わり、upperRotation * lowerRotation だけ傾いている。
	// 掌を家具の面に平らに付けたままにするため、手首を中心に逆の回転を掛け、アニメーションでのワールドの向きへ戻す。
	// 回転行列の逆行列は転置行列と等しいため、Invertより誤差の少ない転置を使う。
	const Matrix armRotation = solved.upperRotation * solved.lowerRotation;
	rotateSubtree(endIndex, solved.wristPosition, armRotation.Transpose());
}

/**
 * @details
 * - 視線の指定と頭の骨を確認し、体の水平方向が定まらなければ終了する
 * - 頭の現在の向きから、可動範囲と補間率を反映した目標の向きを求める
 * - 首を回した後の視線を取り直し、残りの角度を頭で合わせる
 */
void Animator::ApplyLookAt(const SkeletalMesh& mesh, const Matrix& modelToWorld, std::vector<Matrix>& nodePose)
{
	if (!mTransform || mLookAtWeight <= 0.0f)
	{
		return;
	}

	const int headIndex = mesh.FindNodeIndex(mLookAtSettings.headNodeName);
	if (headIndex < 0)
	{
		return;
	}
	int neckIndex = -1;
	if (!mLookAtSettings.neckNodeName.empty())
	{
		neckIndex = mesh.FindNodeIndex(mLookAtSettings.neckNodeName);
	}

	Vector3 bodyForward;
	if (!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), bodyForward))
	{
		return;
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 目標位置や体の正面はワールド空間で与えられるため、回転の計算はワールド空間で行う。
	const Matrix rootToWorld = mesh.GetGlobalInverse() * modelToWorld;
	const Matrix worldToRoot = rootToWorld.Invert();

	const Vector3 headLocalForward = CalculateNodeLocalForward(mesh, headIndex, bodyForward, worldToRoot);

	// 首を回すと頭の位置と向きも変わるため、各ボーンを回すたびに最新の姿勢から頭の視線を取り直す。
	const auto getHeadLook = [&](Vector3& position, Vector3& direction)
		{
			const Matrix headToWorld = nodePose[headIndex] * rootToWorld;
			position = headToWorld.Translation();
			// モデルの拡大率が掛かっていても向きだけを比べられるよう、単位ベクトルにそろえる。
			direction = Vector3::TransformNormal(headLocalForward, headToWorld);
			direction.Normalize();
		};

	Vector3 headPosition;
	Vector3 animatedLook;
	getHeadLook(headPosition, animatedLook);

	Vector3 toTarget = mLookAtTarget - headPosition;
	// 目標が頭とほぼ同じ位置では、向くべき方向が定まらない。
	if (toTarget.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return;
	}
	toTarget.Normalize();

	const Vector3 clampedTarget = ClampLookDirection(
		toTarget,
		bodyForward,
		DirectX::XMConvertToRadians(mLookAtSettings.maxYawDegrees),
		DirectX::XMConvertToRadians(mLookAtSettings.maxPitchDegrees));

	// 補間率を角度に掛け、0ではアニメーション本来の視線、1では目標を正確に向く視線を最終的な向きとする。
	// 向きの切り替えを呼び出し側が補間率で滑らかにできるよう、目標方向そのものではなくこの中間の向きを使う。
	const Vector3 desiredLook = Vector3::TransformNormal(
		animatedLook,
		CalculateYawPitchRotation(animatedLook, clampedTarget, mLookAtWeight));

	// 首だけ・頭だけで向くと関節が折れたように見えるため、首→頭の順に角度を分担させる。
	// 各ボーンは残りの角度のうち自分の割合だけを回し、頭が残りをすべて受け持つことで最後に視線がdesiredLookと一致する。
	struct ChainBone
	{
		int nodeIndex;	///< 回転する骨の番号。負の値は骨がないことを表す
		float share;	///< 残りの角度のうち、この骨が回る割合
	};
	const ChainBone chain[] =
	{
		{ neckIndex, std::clamp(mLookAtSettings.neckShare, 0.0f, 1.0f) },
		{ headIndex, 1.0f },
	};
	for (const ChainBone& bone : chain)
	{
		if (bone.nodeIndex < 0 || bone.share <= 0.0f)
		{
			continue;
		}

		Vector3 currentPosition;
		Vector3 currentLook;
		getHeadLook(currentPosition, currentLook);
		const Matrix rotation = CalculateYawPitchRotation(currentLook, desiredLook, bone.share);

		// ボーンの付け根を中心に回すため、付け根を原点へ移してから回転し、元の位置へ戻す。
		const Vector3 pivot = (nodePose[bone.nodeIndex] * rootToWorld).Translation();
		const Matrix worldRotation =
			Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);

		// 姿勢行列へ後から掛けられるよう、ワールド空間の回転を「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直す。
		mesh.TransformNodeSubtree(bone.nodeIndex, rootToWorld * worldRotation * worldToRoot, nodePose);
	}
}

/**
 * @details
 * - 体の正面をモデルのルート空間へ戻す
 * - バインド時のノードの逆行列を掛け、骨の軸がモデルごとに異なっても正面を求められるようにする
 */
Vector3 Animator::CalculateNodeLocalForward(const SkeletalMesh& mesh, int nodeIndex, const Vector3& bodyForward, const Matrix& worldToRoot)
{
	const Vector3 bodyForwardInRoot = Vector3::TransformNormal(bodyForward, worldToRoot);
	return Vector3::TransformNormal(bodyForwardInRoot, mesh.GetBindNodeMatrix(nodeIndex).Invert());
}

void Animator::InvalidatePose(bool updateSkin)
{
	if (auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>()) skin->InvalidateAnimationPose(updateSkin);
}

/** @details
 * - 登録名を保存し、クリップの先頭を指定の倍率で再生するよう設定する
 * - 切り替え前後の姿勢を区別し、次の描画で新しい姿勢を計算するようにする
 */
void Animator::SetAnimation(const std::string& key, float speed)
{
	mAnimationKey = key;
	mBlender.Play(LoadAnimationClip(key), speed);
	InvalidatePose(true);
}

/** @details
 * - 切り替え先の登録名を保存し、指定した秒数でクリップ間の補間を始める
 * - 切り替え前後の姿勢を区別し、次の描画で補間結果を反映する
 */
void Animator::BlendToAnimation(const std::string& key, float duration, float speed)
{
	mAnimationKey = key;
	mBlender.CrossFade(LoadAnimationClip(key), duration, speed);
	InvalidatePose(true);
}

/** @details
 * - 指定された進行率に再生位置を合わせる
 * - シーク前後の姿勢を区別し、次の描画で指定位置の姿勢を反映する
 */
void Animator::SetAnimationPhase(float phase)
{
	mBlender.SetNormalizedTime(phase);
	InvalidatePose(true);
}

/** @details
 * - 再生状態が同じなら、そのまま終了する
 * - 再生状態を切り替え、最後に描画した姿勢を保ったまま、切り替え前後を区別する
 */
void Animator::SetPlaying(bool playing)
{
	if (mPlaying == playing) return;
	mPlaying = playing;
	InvalidatePose(false);
}

/** @details
 * - 登録名が空ならクリップ未選択として nullptr を返す
 * - 登録名からファイルのパスを求めて共有クリップを取得し、読み込みに失敗した場合は登録名を出力する
 */
std::shared_ptr<const AnimationClip> Animator::LoadAnimationClip(const std::string& animationKey)
{
	// 空の登録名はクリップ未選択の初期姿勢を表す。
	if (animationKey.empty()) return nullptr;
	const std::string animationPath =
		AssetRegistry::GetInstance().GetModelPath(animationKey);
	// キーデータは共有し、切替時の同期インポートと全キーのコピーを避ける。
	std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(animationPath);
	if (!clip)
	{
		std::cerr << "Animation not found: " << animationKey << std::endl;
	}
	return clip;
}

/** @details
 * - 同じ GameObject の Renderer が有効でモデルがある場合だけ、ゲームの経過時間と再生倍率でクリップを進める
 * - 次の描画で姿勢を更新するよう依頼し、通過したイベントを通知する
 */
void Animator::UpdateRuntime()
{
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh()) return;
	mBlender.Update(Time::GetDeltaTime(), mPlaybackSpeed, mPlaying, mLoop);
	skin->RequestSkinUpdate();
	DispatchAnimationEvents();
}

/** @details
 * - 通過したイベントがなければ、受け取り側を探さずに終了する
 * - 所有者からコンポーネントの更新順に受け取り側を集め、イベントごとにその順で通知する
 */
void Animator::DispatchAnimationEvents()
{
	const auto& firedEvents = mBlender.GetFiredEvents();
	if (firedEvents.empty()) return;

	// 受け取り側のポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。
	std::vector<IAnimationEventReceiver*> receivers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (auto* receiver = dynamic_cast<IAnimationEventReceiver*>(component))
		{
			receivers.push_back(receiver);
		}
	}

	for (const AnimationEventInfo& info : firedEvents)
	{
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}

/** @details
 * - 有効なモデルでInspectorのプレビューが再生中かを確認する
 * - 編集用の時間で進め、通過した音を試聴する
 */
void Animator::UpdateEditor(float deltaTime)
{
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh() || !skin->IsPreviewPlaying()) return;
	mBlender.Update(deltaTime, mPlaybackSpeed, true, mLoop);
	skin->PreviewPlaybackEvents(mBlender.GetFiredEvents());
}

/** @details
 * - 再生設定を編集し、再生と停止が切り替わった場合は描画側に知らせる
 * - 選んだクリップへ Play 中は補間して切り替え、Edit・Pause 中はすぐに切り替える
 * - 各トラックのクリップ名・時刻・重み・速度を表示する
 */
void Animator::DebugComponent()
{
	const bool wasPlaying = mPlaying;
	Component::DebugComponent();
	if (wasPlaying != mPlaying) InvalidatePose(false);
	ImGui::DragFloat("プレビューのクロスフェード時間 (秒)", &mDebugCrossFadeSeconds, 0.01f, 0.0f, 2.0f, "%.2f 秒");
	std::string selectedAnimationKey = mAnimationKey;
	if (AssetSelectorGUI::Draw(
		"アニメーション",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		// Play中は補間の速さや見た目をその場で確かめられるよう、Inspectorからの切り替えにもクロスフェードを使う。
		// Edit・Pause中はUpdateRuntimeが呼ばれず補間が進まないため、即座に切り替えて選んだモーションを表示する。
		if (SceneManager::GetInstance().IsSimulationRunning())
		{
			BlendToAnimation(selectedAnimationKey, mDebugCrossFadeSeconds);
		}
		else
		{
			SetAnimation(selectedAnimationKey);
		}
	}

	// どのクリップがどの重みで混ざっているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。
	for (int trackIndex = 0; trackIndex < mBlender.GetTrackCount(); ++trackIndex)
	{
		const AnimationClip* clip = mBlender.GetTrackClip(trackIndex);
		ImGui::Text("%s  重み %.2f  時刻 %.2f  速度 x%.2f",
			clip ? clip->name.c_str() : "(初期姿勢)",
			mBlender.GetTrackWeight(trackIndex),
			mBlender.GetTrackTime(trackIndex),
			mBlender.GetTrackSpeed(trackIndex));
	}
}

/** @details
 * - 再生設定を登録プロパティから保存する
 * - シーンで選択したクリップの登録名を保存する
 */
nlohmann::json Animator::SaveComponent()
{
	auto data = Component::SaveComponent();
	data["AnimationPass"] = mAnimationKey;
	return data;
}

/** @details
 * - 登録プロパティから再生中・ループ・共通の速度を復元する
 * - 登録名があればそのクリップに切り替え、登録名がない場合も次の描画で姿勢を更新する
 */
void Animator::LoadComponent(const nlohmann::json& data)
{
	Component::LoadComponent(data);
	if (data.contains("AnimationPass")) SetAnimation(data.at("AnimationPass").get<std::string>());
	else InvalidatePose(true);
}
