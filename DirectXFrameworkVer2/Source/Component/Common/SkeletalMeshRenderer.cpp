#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Physics/MathUtility.h"
#include "Transform.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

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
	mWasPoseEvaluatedByAnimator = false;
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

/**
 * @brief 影や複数ビューで同じ姿勢を使い回し、再生元が外れたら初期姿勢に戻す
 * @details
 * - 直前の姿勢を作った Animator が外れたら、鉈の履歴を区切って初期姿勢へ戻す
 * - 姿勢が変わった場合だけスキニングする
 */
void SkeletalMeshRenderer::UpdateSkinIfNeeded()
{
	if (mWasPoseEvaluatedByAnimator && !mOwner->GetComponent<Animator>())
		InvalidateAnimationPose(true);
	if (mIsSkinDirty) UpdateSkin();
}

/**
 * @details
 * - モデルがなければ、更新の予約を消して終了する
 * - Animator に姿勢の評価を任せる。プレビュー中は手首のずれを評価前に指定し、Animator がなければ初期姿勢を使う
 * - 頂点バッファを更新し、その姿勢に対応する再生時刻と配置を記録する
 */
void SkeletalMeshRenderer::UpdateSkin()
{
	mIsSkinDirty = false;
	if (!mMesh) return;

	auto* animator = mOwner->GetComponent<Animator>();
	if (animator)
	{
		// 腕の IK の指定は姿勢を作るたびに消費されるため、プレビュー中は評価の直前に毎回渡す。
		if (mIsDebugLimbIKEnabled)
		{
			animator->SetLimbIKOffset(mDebugLimbIKWristOffset, mDebugLimbIKWeight);
		}
		animator->EvaluatePose(*mMesh, GetRenderWorldMatrix(), mNodePose);
	}
	else
	{
		mMesh->EvaluatePose(nullptr, 0.0f, mNodePose);
	}
	mMesh->BuildBoneMatrices(mNodePose, mBoneMatrices);
	mMesh->SkinVertices(mBoneMatrices, mSkinnedVertices);
	mVertexBuffer.Update(mSkinnedVertices);
	mWasPoseEvaluatedByAnimator = animator != nullptr;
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
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetLookAt(targetPosition, weight, settings);
}

void SkeletalMeshRenderer::SetLimbIK(const Vector3& wristOffset, float weight, const LimbIKSettings& settings)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetLimbIK(wristOffset, weight, settings);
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
	forward = Vector3::TransformNormal(Animator::CalculateNodeLocalForward(*mMesh, nodeIndex, bodyForward, rootToWorld.Invert()), nodeToWorld);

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
 * - Animator があればクリップのイベント欄と腕の IK のプレビューを表示する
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

	if (const auto* animator = mOwner->GetComponent<Animator>())
	{
		DrawAnimationEventEditor();
		DrawLimbIKPreview(*animator);
	}
	else
	{
		ImGui::TextDisabled("Animator がありません");
	}
}

/**
 * @details
 * - 欄が開いているときにプレビューの値を編集し、変更したら次の描画で姿勢を作り直す
 * - Animator の腕の設定を読み、モデルに見つからない骨を表示する
 */
void SkeletalMeshRenderer::DrawLimbIKPreview(const Animator& animator)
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
	const auto& settings = animator.GetLimbIKSettings();
	const std::string* nodeNames[] =
	{
		&settings.upperNodeName,
		&settings.lowerNodeName,
		&settings.endNodeName,
		&settings.elbowFollowerNodeName,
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
