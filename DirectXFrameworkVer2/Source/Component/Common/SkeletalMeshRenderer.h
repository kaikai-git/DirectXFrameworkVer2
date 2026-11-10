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

	/** @brief 再生時刻を進め、スキニング結果を更新する */
	void UpdateRuntime(float deltaTime) override;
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

	/** @brief 攻撃などの単発モーションが終端で再開しないよう再生方式を設定する */
	void SetLoop(bool loop) { mLoop = loop; }
	/** @brief アニメーション再生を開始する */
	void Play() { mPlaying = true; }
	/** @brief アニメーション再生を一時停止する */
	void Pause() { mPlaying = false; }
	/** @brief 現在の再生時刻を取得する。ループ再生ではクリップの長さで先頭へ折り返した値になる @return 再生時刻（秒） */
	float GetAnimationTime() const { return mAnimationTime; }

private:
	/** @brief 現在時刻のスキニング結果を動的頂点バッファへ反映する */
	void UpdateSkin();


	/**
	 * @brief 通常描画と影描画で共有するワールド行列を取得する
	 * @return モデル回転補正を含むワールド行列、またはTransformがない場合の単位行列
	 */
	DirectX::SimpleMath::Matrix GetRenderWorldMatrix();

	std::shared_ptr<SkeletalMesh> mMesh;
	std::shared_ptr<const SkeletalMesh::AnimationClip> mAnimation;
	std::vector<Vertex3D> mSkinnedVertices;

	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	std::vector<std::unique_ptr<Material>> mMaterials;
	std::vector<Subset> mSubsets;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
	Shader mShader;

	std::string mCurrentModelKey = "Default";
	std::string mCurrentAnimationKey;
	float mAnimationTime = 0.0f;
	float mPlaybackSpeed = 1.0f;
	DirectX::SimpleMath::Vector3 mModelRotationOffset = DirectX::SimpleMath::Vector3::Zero;	//モデル固有の正面方向を補正する描画時回転
	// 既存のシーンでも影を使えるよう既定は有効にし、不要なObjectだけ個別に除外する。
	bool mCastShadow = true;
	bool mPlaying = true;
	bool mLoop = true;
};
