#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "IAnimationEventReceiver.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Physics/MathUtility.h"
#include "Transform.h"
#include "TwoBoneIK.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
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

/**
 * @brief スケルタルメッシュ描画コンポーネントを初期化する
 * @details
 * - 影とモデルの描画設定を Inspector と保存用に登録する
 * - モデルを読み込み、初期クリップの指定があれば再生を指示する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 * @param modelKey 初期モデルのアセットキー
 * @param animationKey 初期アニメーションのアセットキー
 */
SkeletalMeshRenderer::SkeletalMeshRenderer(
	GameObject* owner,
	int updateOrder,
	const std::string& modelKey,
	const std::string& animationKey
)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("CastShadow", "影を落とす", mCastShadow);
	RegisterVector3Property("ModelRotationOffset", "モデル回転補正", mModelRotationOffset, 1.0f, -180.0f, 180.0f);
	RegisterStringProperty("ShadowOnlyMaterial", "影専用マテリアル", mShadowOnlyMaterial);

	SetModel(modelKey);
	if (!animationKey.empty()) SetAnimation(animationKey);
}

/**
 * @brief 描画対象のモデルを読み込み、GPUリソースを再構築する
 * @details
 * - 旧モデルの姿勢を破棄し、次の描画で現在の再生位置を反映するよう予約する
 * - 登録名からメッシュを読み込む。見つからない場合は描画の準備を終了する
 * - 新しいメッシュの頂点とインデックス、マテリアルとシェーダーを準備する
 * @param modelKey AssetRegistryへ登録されたモデルキー
 *
 * 初期頂点にはバインドポーズを使用し、サブセット、マテリアル、
 * テクスチャおよび既存のモデル用シェーダーを準備する。
 */
void SkeletalMeshRenderer::SetModel(const std::string& modelKey)
{
	mCurrentModelKey = modelKey;
	// 前のモデルの姿勢はノードの並びが異なるため、次のスキニングまでTryGetNodeWorldPoseが返さないよう捨てる。
	mNodePose.clear();
	mPoseRecord = {};
	++mContinuityId;
	// Edit・Pause中は通常更新がないため、差し替え後の初回描画でバインド姿勢から再生中の姿勢へ更新する。
	mIsSkinDirty = true;
	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(modelKey);
	if (modelPath.empty())
	{
		mMesh.reset();
		return;
	}

	const std::string textureDirectory =
		std::filesystem::path(modelPath).parent_path().generic_string();
	mMesh = ResourceManager::LoadSkeletalMesh(modelPath, textureDirectory);
	if (!mMesh)
	{
		std::cerr << "Skeletal model not found: " << modelKey << std::endl;
		return;
	}

	mMesh->BuildSkinnedVertices(nullptr, 0.0f, mSkinnedVertices);
	mVertexBuffer.Create(mSkinnedVertices);
	mIndexBuffer.Create(mMesh->GetIndices());
	mSubsets = mMesh->GetSubsets();
	mTextures = mMesh->GetTextures();

	mMaterials.clear();
	for (const MaterialData& source : mMesh->GetMaterials())
	{
		auto material = std::make_unique<Material>();
		material->Create(source);
		mMaterials.push_back(std::move(material));
	}

	if (FAILED(mShader.Create(
		"Shader/ModelVertexShader.hlsl",
		"Shader/ModelPixelShader.hlsl",
		InputElementType::Model
	)))
	{
		return;
	}
}

/** @brief 同じ GameObject の Animator を探し、登録名と速度を渡してクリップを先頭に戻す */
void SkeletalMeshRenderer::SetAnimation(const std::string& animationKey, float speed)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetAnimation(animationKey, speed);
}

/** @brief 同じ GameObject の Animator に、切り替え先の登録名・補間秒数・再生速度を渡す */
void SkeletalMeshRenderer::BlendToAnimation(const std::string& animationKey, float duration, float speed)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->BlendToAnimation(animationKey, duration, speed);
}

/** @brief 同じ GameObject の Animator に通常再生の停止・再開を渡す */
void SkeletalMeshRenderer::SetPlaying(bool playing)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetPlaying(playing);
}

/** @brief 同じ GameObject の Animator に現在のクリップの速度変更を渡す */
void SkeletalMeshRenderer::SetAnimationSpeed(float speed)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetAnimationSpeed(speed);
}

/** @brief 同じ GameObject の Animator にクリップの先頭からの進行率を渡す */
void SkeletalMeshRenderer::SetAnimationPhase(float phase)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetAnimationPhase(phase);
}

/** @brief 同じ GameObject の Animator に終端で折り返すかどうかを渡す */
void SkeletalMeshRenderer::SetLoop(bool loop)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetLoop(loop);
}

/**
 * @details
 * - Animator がない場合や無効な場合は 0 を返す
 * - 有効なら全クリップ共通の再生倍率を返す
 */
float SkeletalMeshRenderer::GetPlaybackSpeed() const
{
	const auto* animator = mOwner->GetComponent<Animator>();
	if (!animator || !animator->IsEnabled()) return 0.0f;
	return animator->GetPlaybackSpeed();
}

/**
 * @details
 * - 同じ GameObject に Animator がなければ 0 秒を返す
 * - Animator があれば現在のトラックのクリップ時刻を秒で返す
 */
float SkeletalMeshRenderer::GetAnimationTime() const
{
	const auto* animator = mOwner->GetComponent<Animator>();
	if (!animator) return 0.0f;
	return animator->GetBlender().GetTime();
}

/**
 * @details
 * - Animator がない場合や通常再生が停止中・無効の場合は nullptr を返す
 * - 再生中なら現在のトラックのクリップを返す
 */
const AnimationClip* SkeletalMeshRenderer::GetPlayingClip() const
{
	const auto* animator = mOwner->GetComponent<Animator>();
	if (!animator || !animator->IsEnabled() || !animator->IsPlaying()) return nullptr;
	return animator->GetBlender().GetClip();
}

/** @brief Animator の読み込み関数へ登録名を渡し、共有クリップを返す */
std::shared_ptr<const AnimationClip> SkeletalMeshRenderer::LoadAnimationClip(const std::string& key) const
{
	return Animator::LoadAnimationClip(key);
}

/**
 * @brief シークや再生切り替えをはさんだ姿勢の間で、武器の軌跡を補間しないようにする
 * @details
 * - 姿勢の連続性を表す番号を進めて、武器の軌跡を区切る
 * - 再計算が必要なときだけ、次の描画で姿勢を更新するようにする
 * @param updateSkin 新しい時刻やクリップで姿勢を作り直すか
 */
void SkeletalMeshRenderer::InvalidateAnimationPose(bool updateSkin)
{
	++mContinuityId;
	// 再生の停止・再開だけなら、最後に描いたIKの姿勢をそのまま表示する。
	if (updateSkin) mIsSkinDirty = true;
}

/** @details
 * - プレビューで進んだ姿勢を次の描画に反映する
 * - 通過した効果音だけを、ゲームの聴覚に通知せず試聴する
 * @param events 今回の更新で通過したイベント
 */
void SkeletalMeshRenderer::PreviewPlaybackEvents(const std::vector<AnimationEventInfo>& events)
{
	mIsSkinDirty = true;
	// Edit中は聴覚などゲーム側の処理が動いておらず、ゲームに影響する音として発生させても意味が無いため、
	// 受け取り側へは通知せず、SEだけを位置に関係なく直接鳴らす。
	for (const AnimationEventInfo& info : events)
	{
		if (info.animationEvent.name != PlaySEEventName)
		{
			continue;
		}
		// 削除・改名されたSEの名前は鳴らせないため、見つかった場合だけ鳴らす。
		const std::optional<SELabel> label = FindSELabel(info.animationEvent.stringParameter);
		if (label)
		{
			SoundManager::GetInstance().PlaySE(*label);
		}
	}
}

/** @details
 * - この更新の姿勢を描き直すよう予約し、イベントがなければ終了する
 * - 同じ所有者の受け取り側を探し、効果音の再生後に各イベントを通知する
 * @param firedEvents 今回の更新で通過したイベント
 */
void SkeletalMeshRenderer::ApplyPlaybackEvents(const std::vector<AnimationEventInfo>& firedEvents)
{
	mIsSkinDirty = true;
	if (firedEvents.empty())
	{
		return;
	}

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
		if (info.animationEvent.name == PlaySEEventName)
		{
			EmitEventSound(info.animationEvent);
		}
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}

void SkeletalMeshRenderer::EmitEventSound(const AnimationEvent& animationEvent)
{
	const std::optional<SELabel> label = FindSELabel(animationEvent.stringParameter);
	if (!label)
	{
		std::cerr << "Unknown SE in animation event: " << animationEvent.stringParameter << std::endl;
		return;
	}

	SoundEmitRequest request{};
	request.seLabel = label;
	request.position = mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;
	// 発生源を自分にし、自分の聴覚が自分の動作音を物音として拾わないようにする。
	request.source = mOwner;
	SoundEventSystem::GetInstance().Emit(request);
}

/**
 * @brief 影や複数ビューで同じ姿勢を使い回し、再生元が外れたら初期姿勢に戻す
 * @details
 * - 直前に描画したクリップの再生元がなくなった場合は、鉈の履歴を区切る
 * - 姿勢が変わった場合だけスキニングする
 */
void SkeletalMeshRenderer::UpdateSkinIfNeeded()
{
	if (mPoseRecord.currentClipTime && !mOwner->GetComponent<Animator>())
		InvalidateAnimationPose(true);
	if (mIsSkinDirty) UpdateSkin();
}

/**
 * @brief 現在時刻のCPUスキニング結果を動的頂点バッファへ転送する
 *
 * @details
 * - Animator のクリップを評価し、再生元がなければモデルの初期姿勢を使う
 * - 混ぜた姿勢に手と視線の補正を適用する
 * - 頂点を更新し、その姿勢に対応する再生時刻と配置を記録する
 *
 * クロスフェード中の各クリップの姿勢をボーン単位で混ぜてから親子を掛け合わせ、
 * スキニングの前に腕のIKで手首を目標へ合わせ、視線制御で首と頭の姿勢を書き換える。
 * どちらも混ぜ終えた姿勢を基準にする必要があるため、合成の後に行う。
 * 首の向きは頭の最終的な位置から求めるため、体の姿勢を変える処理をすべて終えた最後に行う。
 * InspectorのLimb IK Previewが有効なら、AIからの指定の代わりにその値で腕のIKを掛ける。
 */
void SkeletalMeshRenderer::UpdateSkin()
{
	mIsSkinDirty = false;
	if (!mMesh) return;
	const auto* animator = mOwner->GetComponent<Animator>();
	if (animator) animator->GetBlender().EvaluateLocalPose(*mMesh, mLocalPose);
	else mMesh->SampleLocalPose(nullptr, 0.0f, mLocalPose);
	mMesh->BuildModelPose(mLocalPose, mNodePose);
	// プレビューはAIが動いていないEdit中でもIKの効き方を確かめるためのもの。
	// 腕のIKの指定はスキニングのたびに消えるため、毎回ここで指定し直す。チェックを外せば次のスキニングからアニメーションの腕に戻る。
	if (mIsDebugLimbIKEnabled)
	{
		mLimbIKWristOffset = mDebugLimbIKWristOffset;
		mLimbIKWeight = std::clamp(mDebugLimbIKWeight, 0.0f, 1.0f);
	}
	ApplyLimbIK();
	ApplyLookAt();
	// 腕のIKと視線の指定はこのフレームのスキニング専用。
	// 指定元が呼ばなくなったときに、手を伸ばしたまま・古い目標を向いたまま残さない。
	mLimbIKWeight = 0.0f;
	mLookAtWeight = 0.0f;
	mMesh->BuildBoneMatrices(mNodePose, mBoneMatrices);
	mMesh->SkinVertices(mBoneMatrices, mSkinnedVertices);
	mVertexBuffer.Update(mSkinnedVertices);
	RecordPose(animator);
}

/**
 * @brief スキニングを終えた時点の配置と再生情報を、同じ姿勢の番号に結び付ける
 * @details
 * - 影と各ビューで共用する姿勢を1回だけ数え、骨のルート空間からワールドへの変換を固定する
 * - 鉈の判定に使う現在のクリップの時刻と区間を、次の更新までに変わっても参照できるように写す
 * @param animator この姿勢の再生元。ない場合はモデルの初期姿勢
 */
void SkeletalMeshRenderer::RecordPose(const Animator* animator)
{
	mPoseRecord.serial = ++mPoseSerial;
	mPoseRecord.continuityId = mContinuityId;
	// 後から体が回転・移動しても、評価済みの骨はこの描画で使った位置に戻せるようにする。
	mPoseRecord.modelToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	const auto* clip = animator ? animator->GetBlender().GetClip() : nullptr;
	if (!clip)
	{
		mPoseRecord.currentClipTime.reset();
		return;
	}

	const auto& blender = animator->GetBlender();
	const int currentIndex = blender.GetTrackCount() - 1;
	auto& time = mPoseRecord.currentClipTime.emplace();
	time.clipKey = clip->key;
	time.clipDuration = static_cast<float>(clip->GetDurationSeconds());
	time.clipTime = blender.GetTime();
	time.playbackTime = blender.GetPlaybackTime();
	time.weight = blender.GetTrackWeight(currentIndex);
	time.isLooping = animator->IsLooping();
	time.hasReachedEnd = !time.isLooping && blender.HasTrackReachedEnd(currentIndex);
	if (clip->events) time.hitboxRange = clip->events->GetHitboxRange();
}

/**
 * @brief 現在の体の配置が変わっていても、姿勢を作ったときの骨のワールド行列を求める
 * @param nodeName 骨の名前
 * @param nodeToWorld 記録時点の行列の格納先
 * @return 指定の骨が評価済みの場合はtrue
 */
bool SkeletalMeshRenderer::TryGetPosedNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld) const
{
	if (!mMesh || mPoseRecord.serial == 0) return false;
	const int index = mMesh->FindNodeIndex(nodeName);
	if (index < 0 || static_cast<size_t>(index) >= mNodePose.size()) return false;
	// 個別の骨をルート空間から、同じ評価で記録しておいた描画時のワールド空間へ移す。
	nodeToWorld = mNodePose[index] * mPoseRecord.modelToWorld;
	return true;
}

void SkeletalMeshRenderer::SetLookAt(const Vector3& targetPosition, float weight, const LookAtSettings& settings)
{
	mLookAtTarget = targetPosition;
	mLookAtWeight = std::clamp(weight, 0.0f, 1.0f);
	mLookAtSettings = settings;
}

void SkeletalMeshRenderer::SetLimbIK(const Vector3& wristOffset, float weight, const LimbIKSettings& settings)
{
	mLimbIKWristOffset = wristOffset;
	mLimbIKWeight = std::clamp(weight, 0.0f, 1.0f);
	mLimbIKSettings = settings;
}

void SkeletalMeshRenderer::ApplyLimbIK()
{
	if (!mMesh || !mTransform || mLimbIKWeight <= 0.0f)
	{
		return;
	}

	const int upperIndex = mMesh->FindNodeIndex(mLimbIKSettings.upperNodeName);
	const int lowerIndex = mMesh->FindNodeIndex(mLimbIKSettings.lowerNodeName);
	const int endIndex = mMesh->FindNodeIndex(mLimbIKSettings.endNodeName);
	if (upperIndex < 0 || lowerIndex < 0 || endIndex < 0)
	{
		return;
	}

	int followerIndex = -1;
	if (!mLimbIKSettings.elbowFollowerNodeName.empty())
	{
		followerIndex = mMesh->FindNodeIndex(mLimbIKSettings.elbowFollowerNodeName);
		// 前腕に付いた皮の一部がこの骨で動くため、見つからないまま前腕だけを回すと肘のあたりが裂ける。
		// 裂けた腕を見せるより、アニメーションのままにする。
		if (followerIndex < 0)
		{
			return;
		}
		// 前腕の子孫を指定すると、前腕の回転が親から伝わった上にもう一度掛かり、2倍回ってしまう。
		if (IsInSubtree(*mMesh, lowerIndex, followerIndex))
		{
			followerIndex = -1;
		}
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 手首をずらす量はワールド空間で与えられるため、IKもワールド空間で解く。
	const Matrix rootToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	const Matrix worldToRoot = rootToWorld.Invert();

	// 各ノードの姿勢行列の平行移動成分は、そのノードの付け根の位置になる。
	const Vector3 shoulder = (mNodePose[upperIndex] * rootToWorld).Translation();
	const Vector3 elbow = (mNodePose[lowerIndex] * rootToWorld).Translation();
	const Vector3 wrist = (mNodePose[endIndex] * rootToWorld).Translation();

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
	//ある骨から先を、ある点を中心に、ある回転で回すラムダ
	const auto rotateSubtree = [&](int nodeIndex, const Vector3& pivot, const Matrix& rotation)
		{
			// 関節を中心に回すため、関節を原点へ移してから回転し、元の位置へ戻す。
			const Matrix worldTransform = Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);
			mMesh->TransformNodeSubtree(nodeIndex, rootToWorld * worldTransform * worldToRoot, mNodePose);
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

void SkeletalMeshRenderer::ApplyLookAt()
{
	if (!mMesh || !mTransform || mLookAtWeight <= 0.0f)
	{
		return;
	}

	const int headIndex = mMesh->FindNodeIndex(mLookAtSettings.headNodeName);
	if (headIndex < 0)
	{
		return;
	}
	const int neckIndex = mLookAtSettings.neckNodeName.empty()
		? -1
		: mMesh->FindNodeIndex(mLookAtSettings.neckNodeName);

	Vector3 bodyForward;
	if (!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), bodyForward))
	{
		return;
	}

	// 姿勢行列はモデルのルート空間の値なので、描画時と同じ変換でワールド空間と行き来する。
	// 目標位置や体の正面はワールド空間で与えられるため、回転の計算はワールド空間で行う。
	const Matrix rootToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	const Matrix worldToRoot = rootToWorld.Invert();

	const Vector3 headLocalForward = CalculateNodeLocalForward(headIndex, bodyForward, worldToRoot);

	// 首を回すと頭の位置と向きも変わるため、各ボーンを回すたびに最新の姿勢から頭の視線を取り直す。
	const auto getHeadLook = [&](Vector3& position, Vector3& direction)
		{
			const Matrix headToWorld = mNodePose[headIndex] * rootToWorld;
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
		int nodeIndex;
		float share;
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
		const Vector3 pivot = (mNodePose[bone.nodeIndex] * rootToWorld).Translation();
		const Matrix worldRotation =
			Matrix::CreateTranslation(-pivot) * rotation * Matrix::CreateTranslation(pivot);

		// 姿勢行列へ後から掛けられるよう、ワールド空間の回転を「ルート→ワールド→回転→ルート」の順でルート空間の変換へ直す。
		mMesh->TransformNodeSubtree(bone.nodeIndex, rootToWorld * worldRotation * worldToRoot, mNodePose);
	}
}

Vector3 SkeletalMeshRenderer::CalculateNodeLocalForward(int nodeIndex, const Vector3& bodyForward, const Matrix& worldToRoot) const
{
	//体の正面方向を頭のノード空間へ変換
	const Vector3 bodyForwardInRoot = Vector3::TransformNormal(bodyForward, worldToRoot);
	return Vector3::TransformNormal(bodyForwardInRoot, mMesh->GetBindNodeMatrix(nodeIndex).Invert());
}

bool SkeletalMeshRenderer::TryGetNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld)
{
	if (!mMesh || !mTransform)
	{
		return false;
	}

	const int nodeIndex = mMesh->FindNodeIndex(nodeName);
	// 一度も描画されていない間は姿勢行列がまだ無い。
	if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= mNodePose.size())
	{
		return false;
	}

	// 姿勢行列は前回のスキニング時のルート空間の値だが、ワールド空間へは現在の描画行列で変換する。
	// 遅れるのはアニメーションと首の動きの1フレーム分だけになり、移動・回転の分は体とずれない。
	nodeToWorld = mNodePose[nodeIndex] * mMesh->GetGlobalInverse() * GetRenderWorldMatrix();
	return true;
}

bool SkeletalMeshRenderer::TryGetNodeWorldPose(const std::string& nodeName, Vector3& position, Vector3& forward)
{
	Matrix nodeToWorld;
	if (!TryGetNodeWorldMatrix(nodeName, nodeToWorld))
	{
		return false;
	}

	Vector3 bodyForward;
	if (!MathUtility::TryGetHorizontalDirection(mTransform->GetForward(), bodyForward))
	{
		return false;
	}

	// 正面方向の基準となる体の向きをルート空間へ戻すため、ノード行列と同じルート→ワールド変換の逆を使う。
	const int nodeIndex = mMesh->FindNodeIndex(nodeName);
	const Matrix rootToWorld = mMesh->GetGlobalInverse() * GetRenderWorldMatrix();

	position = nodeToWorld.Translation();
	forward = Vector3::TransformNormal(CalculateNodeLocalForward(nodeIndex, bodyForward, rootToWorld.Invert()), nodeToWorld);

	// モデルの拡大率が掛かった長さのままだと、呼び出し側でDot積を角度の比較に使えないため単位ベクトルにそろえる。
	if (forward.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return false;
	}
	forward.Normalize();
	return true;
}

/**
 * @details
 * - モデルとシェーダーが使える場合だけ、描画に必要な姿勢を用意する
 * - サブセットごとにマテリアルとテクスチャを設定して描画する。テクスチャがなければ前回の割り当てを解除する
 */
void SkeletalMeshRenderer::Draw(Renderer* renderer)
{
	if (!mMesh || !mShader.IsValid()) return;
	UpdateSkinIfNeeded();

	Matrix worldMatrix = GetRenderWorldMatrix();
	renderer->SetWorldMatrix(&worldMatrix);

	mShader.SetGPU();
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	for (const Subset& subset : mSubsets)
	{
		if (subset.materialIdx >= mMaterials.size()) continue;
		// 影だけを落とす部位も全身と一緒にスキニングし、通常描画の送信時だけ除く。
		// 影パスはこの判定を通らないため、除いた部位も影は落とす。
		if (!mShadowOnlyMaterial.empty() && subset.materialName == mShadowOnlyMaterial) continue;
		mMaterials[subset.materialIdx]->SetGPU();

		if (subset.materialIdx < mTextures.size() &&
			mTextures[subset.materialIdx] &&
			mTextures[subset.materialIdx]->diffuse)
		{
			mTextures[subset.materialIdx]->diffuse->SetGPU();
		}
		else
		{
			ID3D11ShaderResourceView* nullTexture = nullptr;
			context->PSSetShaderResources(0, 1, &nullTexture);
		}

		context->DrawIndexed(
			subset.indexNum,
			subset.indexBase,
			subset.vertexBase
		);
	}
}

/**
 * @details
 * - 影を落とすモデルに描画対象がある場合だけ、本体と共有する姿勢を用意する
 * - 本体と同じスキニング済み頂点を影の描画に使う
 */
void SkeletalMeshRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mMesh ||
		!mCastShadow ||
		mSubsets.empty())
	{
		return;
	}

	// 影の描画は通常描画より先に行われるため、ここで今フレームの姿勢へ更新しておき、影と本体の姿勢をそろえる。
	UpdateSkinIfNeeded();

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}

/**
 * @brief 通常描画・影描画・視線制御で共有するワールド行列を取得する
 * @return モデル回転補正と配置行列を含むワールド行列、またはTransformがない場合の単位行列
 */
Matrix SkeletalMeshRenderer::GetRenderWorldMatrix()
{
	if (!mTransform)
	{
		return Matrix::Identity;
	}

	const Matrix modelRotation = Matrix::CreateFromYawPitchRoll(
		DirectX::XMConvertToRadians(mModelRotationOffset.y),
		DirectX::XMConvertToRadians(mModelRotationOffset.x),
		DirectX::XMConvertToRadians(mModelRotationOffset.z));
	// 行ベクトルへ右から掛けるため、モデル固有の正面補正→外部から指定された配置→Transformの順に適用される。
	// 正面補正を先に行うことで、配置行列の設定元はモデルの書き出し向きを気にせず+Zを正面として扱える。
	return modelRotation * mLocalRenderMatrix * mTransform->GetMutableWorldMatrix();
}

/**
 * @details
 * - 描画設定とモデルの選択を反映する
 * - Animator があればクリップのイベント欄を表示する
 * - 腕のIKのプレビューを表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	Component::DebugComponent();
	std::string selectedModelKey = mCurrentModelKey;
	if (AssetSelectorGUI::Draw(
		"スケルタルモデル",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey);
	}

	if (mOwner->GetComponent<Animator>()) DrawAnimationEventEditor();
	else ImGui::TextDisabled("Animator がありません");
	DrawLimbIKPreview();
}

void SkeletalMeshRenderer::DrawLimbIKPreview()
{
	if (!ImGui::CollapsingHeader("腕のIKの確認"))
	{
		return;
	}

	bool isChanged = ImGui::Checkbox("腕のIKをプレビュー", &mIsDebugLimbIKEnabled);
	isChanged |= ImGui::DragFloat3("手首のずれ", &mDebugLimbIKWristOffset.x, 0.01f, -20.0f, 20.0f, "%.2f");
	isChanged |= ImGui::SliderFloat("腕のIKの割合", &mDebugLimbIKWeight, 0.0f, 1.0f, "%.2f");
	// Edit・Pause中はUpdateRuntimeが呼ばれず描き直されないため、値を変えたらスキニングし直す印を付けて、すぐ見た目に反映させる。
	if (isChanged)
	{
		mIsSkinDirty = true;
	}
	ImGui::TextDisabled("手首のずれはワールド座標で指定する。");

	// 骨の名前がモデルと合わないとIKは何もせずアニメーションのままになるため、見つからない骨を表示して原因に気づけるようにする。
	const std::string* nodeNames[] =
	{
		&mLimbIKSettings.upperNodeName,
		&mLimbIKSettings.lowerNodeName,
		&mLimbIKSettings.endNodeName,
		&mLimbIKSettings.elbowFollowerNodeName,
	};
	for (const std::string* nodeName : nodeNames)
	{
		// 空の名前は「使わない」という設定なので、探す対象ではない。
		if (nodeName->empty())
		{
			continue;
		}
		const bool isFound = mMesh && mMesh->FindNodeIndex(*nodeName) >= 0;
		ImGui::TextDisabled("%s%s", nodeName->c_str(), isFound ? "" : "  (見つからない)");
	}
}

/**
 * @details
 * - 編集欄が閉じていれば終了し、クリップが未選択なら選択を促す
 * - クリップのイベントと現在時刻を表示し、タイムラインで指定された秒数を進行率に換算して再生位置を変える
 */
void SkeletalMeshRenderer::DrawAnimationEventEditor()
{
	if (!ImGui::CollapsingHeader("アニメーションイベント"))
	{
		return;
	}

	const auto* animator = mOwner->GetComponent<Animator>();
	const AnimationClip* clip = animator ? animator->GetBlender().GetClip() : nullptr;
	if (!clip)
	{
		ImGui::TextDisabled("イベントを編集するクリップを選んでください。");
		return;
	}

	// Play中はゲームが再生を進めているため、プレビュー再生はEdit・Pause中だけ切り替えられるようにする。
	const bool canPreviewPlay = !SceneManager::GetInstance().IsSimulationRunning();
	float requestedTime = 0.0f;
	if (mAnimationEventEditor.Draw(*clip, GetAnimationTime(), canPreviewPlay, requestedTime))
	{
		// 再生位置の指定は進行率で行うため、タイムラインで選んだ秒数をクリップの長さで割って渡す。
		const float duration = static_cast<float>(clip->GetDurationSeconds());
		if (duration > 0.0f)
		{
			SetAnimationPhase(requestedTime / duration);
		}
	}
}

/**
 * @details
 * - 登録プロパティから描画設定を取得する
 * - モデルの登録名を追加する
 */
nlohmann::json SkeletalMeshRenderer::SaveComponent()
{
	auto json = Component::SaveComponent();
	json["ModelPass"] = mCurrentModelKey;
	return json;
}

/**
 * @details
 * - 指定されたモデルを準備する
 * - 影の既定値を設定して描画プロパティを復元する
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// モデルを先に準備してから、保存されている描画設定を復元する。
	if (compJson.contains("ModelPass")) SetModel(compJson["ModelPass"].get<std::string>());
	mCastShadow = true;
	Component::LoadComponent(compJson);
}
