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
#include "Transform.h"
#include "imgui.h"
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

/**
 * @brief スケルタルメッシュ描画コンポーネントを初期化する
 * @details
 * - 影とモデルの描画設定を Inspector と保存用に登録する
 * - モデルを読み込み、Animator に姿勢の入力を渡す
 * - 初期クリップの指定があれば再生を指示する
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
	: Component(owner, updateOrder), mPoseSource(std::make_shared<AnimationPoseSource>())
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("CastShadow", "影を落とす", mCastShadow);
	RegisterVector3Property("ModelRotationOffset", "モデル回転補正", mModelRotationOffset, 1.0f, -180.0f, 180.0f);
	RegisterStringProperty("ShadowOnlyMaterial", "影専用マテリアル", mShadowOnlyMaterial);

	UpdatePoseCorrection();
	SetModel(modelKey);
	CaptureRenderWorld();
	if (auto* animator = mOwner->GetComponent<Animator>())
	{
		ConnectAnimator(*animator);
	}
	if (!animationKey.empty()) SetAnimation(animationKey);
}

/**
 * @details
 * - モデルの版を進め、以前の骨とアップロード済み姿勢の対応を破棄する
 * - 登録名からモデルを読み込み、Animator が次の後更新から評価できるよう渡す
 * - モデルが見つかった場合だけ初期頂点とインデックス、マテリアルとシェーダーを用意する
 */
void SkeletalMeshRenderer::SetModel(const std::string& modelKey)
{
	mCurrentModelKey = modelKey;
	mPendingModelKey.reset();
	++mPoseSource->modelRevision;
	mUploadedPoseSerial = 0;
	mNeedsSkinUpload = false;
	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(modelKey);
	if (modelPath.empty())
	{
		mMesh.reset();
		mPoseSource->mesh.reset();
		return;
	}

	const std::string textureDirectory =
		std::filesystem::path(modelPath).parent_path().generic_string();
	mMesh = ResourceManager::LoadSkeletalMesh(modelPath, textureDirectory);
	mPoseSource->mesh = mMesh;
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

void SkeletalMeshRenderer::ConnectAnimator(Animator& animator)
{
	if (animator.ConnectPoseSource(mPoseSource)) mNeedsSkinUpload = true;
}

/**
 * @details
 * - モデルの持ち主が外れて接続が空いた場合は、同じ GameObject の Animator へ入力を渡す
 * - 新しいモデルの選択が予約されていれば、後更新に間に合うように読み込む
 */
void SkeletalMeshRenderer::UpdateModel()
{
	if (auto* animator = mOwner->GetComponent<Animator>()) ConnectAnimator(*animator);
	if (!mPendingModelKey) return;
	const std::string modelKey = *mPendingModelKey;
	SetModel(modelKey);
}

void SkeletalMeshRenderer::UpdateRuntime()
{
	UpdateModel();
}

void SkeletalMeshRenderer::UpdateEditor(float deltaTime)
{
	UpdateModel();
}

void SkeletalMeshRenderer::LateUpdateRuntime(float deltaTime)
{
	CaptureRenderWorld();
}

void SkeletalMeshRenderer::LateUpdateEditor(float deltaTime)
{
	CaptureRenderWorld();
}

/** @details
 * - 通過した効果音だけを、ゲームの聴覚に通知せず試聴する
 * @param events 今回の更新で通過したイベント
 */
void SkeletalMeshRenderer::PreviewPlaybackEvents(const std::vector<AnimationEventInfo>& events)
{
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
 * @details
 * - 完成した姿勢の番号を読み、頂点バッファに反映済みであれば終了する
 * - 完成した姿勢をスキニングし、姿勢がなければモデルの初期頂点に戻す
 * - 更新した頂点を影と各ビューで共有する
 */
void SkeletalMeshRenderer::UpdateSkinIfNeeded()
{
	const auto* animator = FindPoseAnimator();
	const std::vector<Matrix>* pose = nullptr;
	std::uint64_t serial = 0;
	if (animator)
	{
		pose = animator->GetFinalPose();
		serial = animator->GetPoseRecord().serial;
	}
	if (!mNeedsSkinUpload && serial == mUploadedPoseSerial) return;

	if (pose)
	{
		mMesh->BuildBoneMatrices(*pose, mBoneMatrices);
		mMesh->SkinVertices(mBoneMatrices, mSkinnedVertices);
	}
	else
	{
		mMesh->BuildSkinnedVertices(nullptr, 0.0f, mSkinnedVertices);
	}
	mVertexBuffer.Update(mSkinnedVertices);
	mUploadedPoseSerial = serial;
	mNeedsSkinUpload = false;
}

const PoseRecord& SkeletalMeshRenderer::GetPoseRecord() const
{
	static const PoseRecord EmptyPose;
	if (const auto* animator = FindPoseAnimator()) return animator->GetPoseRecord();
	return EmptyPose;
}

bool SkeletalMeshRenderer::TryGetPosedNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld) const
{
	if (const auto* animator = FindPoseAnimator())
	{
		return animator->TryGetNodeWorldMatrix(nodeName, nodeToWorld, true);
	}
	return false;
}

void SkeletalMeshRenderer::SetLookAt(const Vector3& targetPosition, float weight, const LookAtSettings& settings)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetLookAt(targetPosition, weight, settings);
}

void SkeletalMeshRenderer::SetLimbIK(const Vector3& wristOffset, float weight, const LimbIKSettings& settings)
{
	if (auto* animator = mOwner->GetComponent<Animator>()) animator->SetLimbIK(wristOffset, weight, settings);
}

/**
 * @details
 * - Animator が付いていれば、評価した骨の行列を取得する
 * - Renderer 単独では、バインド姿勢の骨を現在の描画位置に移す
 */
bool SkeletalMeshRenderer::TryGetNodeWorldMatrix(const std::string& nodeName, Matrix& nodeToWorld)
{
	if (const auto* animator = FindPoseAnimator())
	{
		return animator->TryGetNodeWorldMatrix(nodeName, nodeToWorld);
	}
	if (!mMesh || !mTransform) return false;

	const int index = mMesh->FindNodeIndex(nodeName);
	if (index < 0) return false;
	nodeToWorld = mMesh->GetBindNodeMatrix(index) * mMesh->GetGlobalInverse() * mRenderWorld;
	return true;
}

bool SkeletalMeshRenderer::TryGetNodeWorldPose(const std::string& nodeName, Vector3& position, Vector3& forward,
	bool useEvaluatedPlacement)
{
	if (const auto* animator = FindPoseAnimator())
	{
		return animator->TryGetNodeWorldPose(nodeName, position, forward, useEvaluatedPlacement);
	}
	return false;
}

/**
 * @details
 * - モデルとシェーダーが使える場合だけ、完成した姿勢を描画用の頂点に反映する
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
 * - 影を落とすモデルに描画対象がある場合だけ、完成した姿勢を本体と共有する頂点に反映する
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

	// 最初に描くパスだけが評価済みの姿勢を頂点に反映し、後続のパスでは頂点を使い回す。
	UpdateSkinIfNeeded();

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}

/**
 * @details
 * - 有効な Animator が評価を終えていれば、姿勢を作った時点の配置を使う
 * - 初期姿勢と停止した姿勢には、この Renderer の後更新で確定した配置を使う
 */
Matrix SkeletalMeshRenderer::GetRenderWorldMatrix()
{
	const auto* animator = FindPoseAnimator();
	if (animator && animator->IsEnabled() && animator->GetFinalPose()) return animator->GetPoseRenderWorldMatrix();
	return mRenderWorld;
}

const Animator* SkeletalMeshRenderer::FindPoseAnimator() const
{
	const auto* animator = mOwner->GetComponent<Animator>();
	// 同じ GameObject の別モデル用の行列を渡すと、骨の番号とスキニング行列の対応が崩れる。
	if (!animator || !animator->IsUsingPoseSource(*mPoseSource)) return nullptr;
	return animator;
}

void SkeletalMeshRenderer::CaptureRenderWorld()
{
	if (mTransform)
	{
		// 停止中や未評価のモデルも、描画途中のギズモで影と本体がずれないよう配置を先に確定する。
		mRenderWorld = mPoseSource->modelToOwner * mTransform->GetMutableWorldMatrix();
	}
}

void SkeletalMeshRenderer::SetLocalRenderMatrix(const Matrix& matrix)
{
	mLocalRenderMatrix = matrix;
	UpdatePoseCorrection();
}

/**
 * @details
 * - モデル固有の回転を、書き出し時の向きを補正する行列へ変換する
 * - キャラクターの見た目だけに使う配置を掛け、Animator と描画側で共有する
 */
void SkeletalMeshRenderer::UpdatePoseCorrection()
{
	const Matrix modelRotation = Matrix::CreateFromYawPitchRoll(
		DirectX::XMConvertToRadians(mModelRotationOffset.y),
		DirectX::XMConvertToRadians(mModelRotationOffset.x),
		DirectX::XMConvertToRadians(mModelRotationOffset.z));
	// 正面を補正してからモデルだけを配置することで、配置の指定元はモデルの書き出し向きを意識せずに済む。
	mPoseSource->modelToOwner = modelRotation * mLocalRenderMatrix;
}

/**
 * @details
 * - 描画設定とモデルの選択を反映する
 * - Animator があればクリップのイベント欄と腕の IK のプレビューを表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	const Vector3 previousRotation = mModelRotationOffset;
	Component::DebugComponent();
	if (previousRotation != mModelRotationOffset) UpdatePoseCorrection();
	std::string selectedModelKey = mPendingModelKey.value_or(mCurrentModelKey);
	if (AssetSelectorGUI::Draw(
		"スケルタルモデル",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		// Inspector は影と本体の間に動くため、次の更新まではモデルと姿勢の組を保持する。
		mPendingModelKey = std::move(selectedModelKey);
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
 * - 欄が開いているときに、次の後更新で使うプレビューの値を編集する
 * - Animator の腕の設定を読み、モデルに見つからない骨を表示する
 */
void SkeletalMeshRenderer::DrawLimbIKPreview(const Animator& animator)
{
	if (!ImGui::CollapsingHeader("腕のIKの確認"))
	{
		return;
	}

	ImGui::Checkbox("腕のIKをプレビュー", &mPoseSource->isLimbPreviewEnabled);
	ImGui::DragFloat3("手首のずれ", &mPoseSource->previewWristOffset.x, 0.01f, -20.0f, 20.0f, "%.2f");
	ImGui::SliderFloat("腕のIKの割合", &mPoseSource->previewWeight, 0.0f, 1.0f, "%.2f");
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
	json["ModelPass"] = mPendingModelKey.value_or(mCurrentModelKey);
	return json;
}

/**
 * @details
 * - 指定されたモデルを準備する
 * - 描画プロパティを復元し、次の後更新で使う配置を更新する
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// モデルを先に準備してから、保存されている描画設定を復元する。
	if (compJson.contains("ModelPass")) SetModel(compJson["ModelPass"].get<std::string>());
	mCastShadow = true;
	Component::LoadComponent(compJson);
	UpdatePoseCorrection();
	CaptureRenderWorld();
}
