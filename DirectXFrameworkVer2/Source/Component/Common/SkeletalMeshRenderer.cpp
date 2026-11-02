#include "SkeletalMeshRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace DirectX::SimpleMath;

/**
 * @brief スケルタルメッシュ描画コンポーネントを初期化する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 * @param modelKey 初期モデルのアセットキー
 * @param animationKey 初期アニメーションのアセットキー
 */
SkeletalMeshRenderer::SkeletalMeshRenderer(
	GameObject* owner,
	const int& updateOrder,
	const std::string& modelKey,
	const std::string& animationKey
)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("Playing", "Playing", mPlaying);
	RegisterBoolProperty("Loop", "Loop", mLoop);
	RegisterBoolProperty("CastShadow", "Cast Shadow", mCastShadow);
	RegisterFloatProperty("PlaybackSpeed", "Playback Speed", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);
	RegisterVector3Property("ModelRotationOffset", "Model Rotation Offset", mModelRotationOffset, 1.0f, -180.0f, 180.0f);

	SetModel(modelKey);
	if (!animationKey.empty()) SetAnimation(animationKey);
}

/**
 * @brief 描画対象のモデルを読み込み、GPUリソースを再構築する
 * @param modelKey AssetRegistryへ登録されたモデルキー
 *
 * 初期頂点にはバインドポーズを使用し、サブセット、マテリアル、
 * テクスチャおよび既存のモデル用シェーダーを準備する。
 */
void SkeletalMeshRenderer::SetModel(const std::string& modelKey)
{
	mCurrentModelKey = modelKey;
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

/**
 * @brief 再生するアニメーションを読み込む
 * @param animationKey AssetRegistryへ登録されたアニメーションキー
 *
 * アニメーション変更時には再生位置を先頭へ戻す。
 */
void SkeletalMeshRenderer::SetAnimation(const std::string& animationKey)
{
	mCurrentAnimationKey = animationKey;
	mAnimationTime = 0.0f;

	const std::string animationPath =
		AssetRegistry::GetInstance().GetModelPath(animationKey);
	mAnimation = animationPath.empty()
		? SkeletalMesh::AnimationClip{}
		: SkeletalMesh::LoadAnimation(animationPath);

	if (!mAnimation.IsValid())
	{
		std::cerr << "Animation not found: " << animationKey << std::endl;
	}
}

/**
 * @brief 再生時刻を進め、現在フレームのスキニング結果を更新する
 * @param deltaTime 前フレームからの経過時間（秒）
 *
 * ループ無効時はクリップ終端で停止し、終端を越えた評価を防止する。
 */
void SkeletalMeshRenderer::UpdateRuntime(float deltaTime)
{
	if (!mMesh) return;

	if (mPlaying && mAnimation.IsValid())
	{
		mAnimationTime += deltaTime * mPlaybackSpeed;
		const float durationSeconds = static_cast<float>(
			mAnimation.durationTicks / mAnimation.ticksPerSecond
		);
		if (durationSeconds > 0.0f)
		{
			if (mLoop)
			{
				mAnimationTime = std::fmod(mAnimationTime, durationSeconds);
			}
			else
			{
				mAnimationTime = (std::min)(mAnimationTime, durationSeconds - 0.0001f);
			}
		}
	}

	UpdateSkin();
}

/**
 * @brief 現在時刻のCPUスキニング結果を動的頂点バッファへ転送する
 */
void SkeletalMeshRenderer::UpdateSkin()
{
	if (!mMesh) return;
	const SkeletalMesh::AnimationClip* activeClip =
		mAnimation.IsValid() ? &mAnimation : nullptr;
	mMesh->BuildSkinnedVertices(activeClip, mAnimationTime, mSkinnedVertices);
	mVertexBuffer.Update(mSkinnedVertices);
}

/**
 * @brief スキニング済みのメッシュをサブセット単位で描画する
 * @param renderer 描画状態とワールド行列を管理するレンダラー
 *
 * 各サブセットへ対応するマテリアルとテクスチャを設定して描画する。
 * テクスチャがない場合は、前回のSRVが残らないよう明示的に解除する。
 */
void SkeletalMeshRenderer::Draw(Renderer* renderer)
{
	if (!mMesh || !mShader.IsValid()) return;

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
 * @brief CPUスキニング済み頂点を通常描画と同じ姿勢でShadow Passへ送る
 * @param shadowRenderer Shadow PassとShadow用ConstantBufferを管理するRenderer
 *
 * Shadow PassではBone Bufferを使わず、UpdateSkin()が更新したVertex3Dをそのまま使用する。
 * これにより通常描画と影描画で異なるスキニング結果になることを防ぐ。
 */
void SkeletalMeshRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mMesh ||
		!mCastShadow ||
		mSubsets.empty())
	{
		return;
	}

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}

/**
 * @brief 通常描画と影描画で共有するワールド行列を取得する
 * @return モデル回転補正を含むワールド行列、またはTransformがない場合の単位行列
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
	return modelRotation * mTransform->GetMutableWorldMatrix();
}

/**
 * @brief モデル、アニメーションおよび再生設定を編集するGUIを表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	Component::DebugComponent();
	std::string selectedModelKey = mCurrentModelKey;
	if (AssetSelectorGUI::Draw(
		"Skeletal Model",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey);
	}

	std::string selectedAnimationKey = mCurrentAnimationKey;
	if (AssetSelectorGUI::Draw(
		"Animation",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetAnimation(selectedAnimationKey);
	}
}

/**
 * @brief コンポーネントの設定をJSONへ保存する
 * @return シーン保存用のJSONデータ
 */
nlohmann::json SkeletalMeshRenderer::SaveComponent()
{
	auto json = Component::SaveComponent();
	json["ModelPass"] = mCurrentModelKey;
	json["AnimationPass"] = mCurrentAnimationKey;
	return json;
}

/**
 * @brief JSONからモデル、アニメーションおよび再生設定を復元する
 * @param compJson 復元元のコンポーネントJSON
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// アセット差し替え時の再生初期化を先に行い、保存された再生設定は最後に復元する。
	if (compJson.contains("ModelPass")) SetModel(compJson["ModelPass"].get<std::string>());
	if (compJson.contains("AnimationPass")) SetAnimation(compJson["AnimationPass"].get<std::string>());
	mCastShadow = true;
	Component::LoadComponent(compJson);
}
