#pragma once

#include "Component.h"
#include "IndexBuffer.h"
#include "Material.h"
#include "Shader.h"
#include "SkeletalMesh.h"
#include "VertexBuffer.h"
#include "IShadowCaster.h"
#include <memory>
#include <string>
#include <vector>

class Transform;

/**
 * @brief スケルタルメッシュのアニメーション更新と描画を行うコンポーネント
 *
 * CPU上でスキニングした頂点を動的頂点バッファへ転送し、
 * 既存のモデル用シェーダーを使用して描画する。
 */
class SkeletalMeshRenderer : public Component, public IShadowCaster
{
	DECLARE_COMPONENT(SkeletalMeshRenderer)

public:
	/**
	 * @brief コンストラクタ
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序
	 * @param modelKey AssetRegistryへ登録されたモデルキー
	 * @param animationKey AssetRegistryへ登録されたアニメーションキー
	 */
	SkeletalMeshRenderer(
		GameObject* owner,
		const int& updateOrder = 0,
		const std::string& modelKey = "Default",
		const std::string& animationKey = ""
	);

	/** @brief コンポーネント開始処理 */
	void Start() override;
	/** @brief 再生時刻を進め、スキニング結果を更新する */
	void Update(float deltaTime) override;
	/** @brief 現在のスキニング結果を描画する */
	void Draw(Renderer* renderer) override;
	/**
	 * @brief CPUスキニング済み頂点をShadow Passへ描画する
	 * @param shadowRenderer Shadow PassとShadow用ConstantBufferを管理するRenderer
	 */
	void DrawShadow(ShadowRenderer& shadowRenderer) override;
	/** @brief モデルとアニメーションの編集GUIを表示する */
	void DebugComponent() override;
	/** @return シーン保存用のJSONデータ */
	nlohmann::json SaveComponent() override;
	/** @brief JSONデータから設定を復元する */
	void LoadComponent(const nlohmann::json& compJson) override;

	/** @brief 描画するスケルタルモデルをモデルキーで変更する */
	void SetModel(const std::string& modelKey);
	/** @brief 再生するアニメーションをモデルキーで変更する */
	void SetAnimation(const std::string& animationKey);
	/** @brief アニメーション再生を開始する */
	void Play() { playing = true; }
	/** @brief アニメーション再生を一時停止する */
	void Pause() { playing = false; }

private:
	/** @brief 現在時刻のスキニング結果を動的頂点バッファへ反映する */
	void UpdateSkin();

	Transform* mTransform = nullptr;	
	/**
	 * @brief 通常描画と影描画で共有するワールド行列を取得する
	 * @return モデル回転補正を含むワールド行列、またはTransformがない場合の単位行列
	 */
	DirectX::SimpleMath::Matrix GetRenderWorldMatrix();

	std::shared_ptr<SkeletalMesh> mesh;
	SkeletalMesh::AnimationClip animation;
	std::vector<Vertex3D> skinnedVertices;

	VertexBuffer<Vertex3D> vertexBuffer;
	IndexBuffer indexBuffer;
	std::vector<std::unique_ptr<Material>> materials;
	std::vector<SUBSET> subsets;
	std::vector<std::shared_ptr<Texture::TextureType>> textures;
	Shader shader;

	std::string currentModelKey = "Default";
	std::string currentAnimationKey;
	float animationTime = 0.0f;
	float playbackSpeed = 1.0f;
	DirectX::SimpleMath::Vector3 modelRotationOffset = DirectX::SimpleMath::Vector3::Zero;	//モデル固有の正面方向を補正する描画時回転
	// 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
	bool mCastShadow = true;
	bool playing = true;
	bool loop = true;
};
