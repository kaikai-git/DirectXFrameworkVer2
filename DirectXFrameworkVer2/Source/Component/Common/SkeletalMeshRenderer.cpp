#include "SkeletalMeshRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourseManager.h"
#include "ShadowRenderer.h"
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
	componentName = "SkeletalMeshRenderer";
	SetModel(modelKey);
	if (!animationKey.empty()) SetAnimation(animationKey);
}

/**
 * @brief コンポーネント開始処理
 *
 * 現在はモデルの読み込みをコンストラクタと設定復元時に行うため、
 * 開始時に追加の初期化は必要ない。
 */
void SkeletalMeshRenderer::Start()
{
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
	currentModelKey = modelKey;
	const std::string modelPath = AssetRegistry::GetInstance().GetModelPath(modelKey);
	if (modelPath.empty())
	{
		mesh.reset();
		return;
	}

	const std::string textureDirectory =
		std::filesystem::path(modelPath).parent_path().generic_string();
	mesh = ResourseManager::LoadSkeletalMesh(modelPath, textureDirectory);
	if (!mesh)
	{
		std::cerr << "Skeletal model not found: " << modelKey << std::endl;
		return;
	}

	mesh->BuildSkinnedVertices(nullptr, 0.0f, skinnedVertices);
	vertexBuffer.Create(skinnedVertices);
	indexBuffer.Create(mesh->GetIndices());
	subsets = mesh->GetSubsets();
	textures = mesh->GetTextures();

	materials.clear();
	for (const MATERIAL& source : mesh->GetMaterials())
	{
		auto material = std::make_unique<Material>();
		material->Create(source);
		materials.push_back(std::move(material));
	}

	if (FAILED(shader.Create(
		"Shader/ModelVertexShader.hlsl",
		"Shader/ModelPixelShader.hlsl",
		InputElementType::MODEL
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
	currentAnimationKey = animationKey;
	animationTime = 0.0f;

	const std::string animationPath =
		AssetRegistry::GetInstance().GetModelPath(animationKey);
	animation = animationPath.empty()
		? SkeletalMesh::AnimationClip{}
		: SkeletalMesh::LoadAnimation(animationPath);

	if (!animation.IsValid())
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
void SkeletalMeshRenderer::Update(float deltaTime)
{
	if (!mesh) return;

	if (playing && animation.IsValid())
	{
		animationTime += deltaTime * playbackSpeed;
		const float durationSeconds = static_cast<float>(
			animation.durationTicks / animation.ticksPerSecond
		);
		if (durationSeconds > 0.0f)
		{
			if (loop)
			{
				animationTime = std::fmod(animationTime, durationSeconds);
			}
			else
			{
				animationTime = (std::min)(animationTime, durationSeconds - 0.0001f);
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
	if (!mesh) return;
	const SkeletalMesh::AnimationClip* activeClip =
		animation.IsValid() ? &animation : nullptr;
	mesh->BuildSkinnedVertices(activeClip, animationTime, skinnedVertices);
	vertexBuffer.Update(skinnedVertices);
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
	if (!mesh || !shader.IsValid()) return;

	Matrix worldMatrix = GetRenderWorldMatrix();
	renderer->SetWorldMatrix(&worldMatrix);

	shader.SetGPU();
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	vertexBuffer.SetGPU();
	indexBuffer.SetGPU();

	for (const SUBSET& subset : subsets)
	{
		if (subset.materialIdx >= materials.size()) continue;
		materials[subset.materialIdx]->SetGPU();

		if (subset.materialIdx < textures.size() &&
			textures[subset.materialIdx] &&
			textures[subset.materialIdx]->diffuse)
		{
			textures[subset.materialIdx]->diffuse->SetGPU();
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
	if (!mesh ||
		!mCastShadow ||
		subsets.empty())
	{
		return;
	}

	// CPUスキニング済みの頂点バッファを使うため、Shadow専用のBone Bufferは不要。
	vertexBuffer.SetGPU();
	indexBuffer.SetGPU();

	const Matrix world = GetRenderWorldMatrix();
	shadowRenderer.DrawMesh(world, subsets);
}

/**
 * @brief 通常描画と影描画で共有するワールド行列を取得する
 * @return モデル回転補正を含むワールド行列、またはTransformがない場合の単位行列
 */
Matrix SkeletalMeshRenderer::GetRenderWorldMatrix()
{
	Transform* transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
	if (!transform)
	{
		return Matrix::Identity;
	}

	const Matrix modelRotation = Matrix::CreateFromYawPitchRoll(
		DirectX::XMConvertToRadians(modelRotationOffset.y),
		DirectX::XMConvertToRadians(modelRotationOffset.x),
		DirectX::XMConvertToRadians(modelRotationOffset.z));
	return modelRotation * transform->GetWolrdMatrix();
}

/**
 * @brief モデル、アニメーションおよび再生設定を編集するGUIを表示する
 */
void SkeletalMeshRenderer::DebugComponent()
{
	std::string selectedModelKey = currentModelKey;
	if (AssetSelectorGUI::Draw(
		"Skeletal Model",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey);
	}

	std::string selectedAnimationKey = currentAnimationKey;
	if (AssetSelectorGUI::Draw(
		"Animation",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetAnimation(selectedAnimationKey);
	}

	ImGui::Checkbox("Playing", &playing);
	ImGui::Checkbox("Loop", &loop);
	ImGui::Checkbox("Cast Shadow", &mCastShadow);
	ImGui::DragFloat("Playback Speed", &playbackSpeed, 0.05f, 0.0f, 5.0f);
	ImGui::DragFloat3("Model Rotation Offset", &modelRotationOffset.x, 1.0f, -180.0f, 180.0f);
}

/**
 * @brief コンポーネントの設定をJSONへ保存する
 * @return シーン保存用のJSONデータ
 */
nlohmann::json SkeletalMeshRenderer::SaveComponent()
{
	nlohmann::json json;
	json["Type"] = componentName;
	json["ModelPass"] = currentModelKey;
	json["AnimationPass"] = currentAnimationKey;
	json["PlaybackSpeed"] = playbackSpeed;
	json["CastShadow"] = mCastShadow;
	json["ModelRotationOffset"] = {
		{ "x", modelRotationOffset.x },
		{ "y", modelRotationOffset.y },
		{ "z", modelRotationOffset.z }
	};
	json["Playing"] = playing;
	json["Loop"] = loop;
	return json;
}

/**
 * @brief JSONからモデル、アニメーションおよび再生設定を復元する
 * @param compJson 復元元のコンポーネントJSON
 */
void SkeletalMeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("ModelRotationOffset"))
	{
		const auto& rotationOffset = compJson["ModelRotationOffset"];
		modelRotationOffset.x = rotationOffset.value("x", modelRotationOffset.x);
		modelRotationOffset.y = rotationOffset.value("y", modelRotationOffset.y);
		modelRotationOffset.z = rotationOffset.value("z", modelRotationOffset.z);
	}

	if (compJson.contains("ModelPass"))
	{
		SetModel(compJson["ModelPass"].get<std::string>());
	}
	if (compJson.contains("AnimationPass"))
	{
		SetAnimation(compJson["AnimationPass"].get<std::string>());
	}
	playbackSpeed = compJson.value("PlaybackSpeed", playbackSpeed);
	mCastShadow = compJson.value("CastShadow", true);
	playing = compJson.value("Playing", playing);
	loop = compJson.value("Loop", loop);
}
