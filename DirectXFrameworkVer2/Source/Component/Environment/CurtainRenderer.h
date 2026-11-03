#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "IShadowCaster.h"
#include "Material.h"
#include "Physics/ClothSimulation.h"
#include "Texture.h"
#include "VertexBuffer.h"
#include <memory>
#include <string>
#include <vector>

class StaticMesh;

/**
 * @brief 上端を固定した布をClothSimulationで動かし、風でたなびくカーテンとして描く
 *
 * モデルの頂点から粒子を作り、計算結果を毎フレーム動的頂点バッファへ書き込む。
 * 通常描画と影で同じ頂点を使うので、影も布と一緒に揺れる。
 * 布の計算はモデルのローカル空間で行うので、TransformのScaleを変えても揺れ方は変わらない。
 */
class CurtainRenderer : public Component, public IShadowCaster
{
	DECLARE_COMPONENT(CurtainRenderer)

public:
	/**
	 * @brief 布と風の調整項目をInspectorとシーン保存の対象に登録する
	 * @param owner カーテンのレール中央の位置を持つGameObject
	 * @param updateOrder 更新順序
	 */
	CurtainRenderer(GameObject* owner, const int& updateOrder = 100);

	/** @brief Playの開始時に布を垂らした状態から始める */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void StartEditor() override;
	/** @brief Editでは設定に応じて揺れをプレビューし、Pauseでは今の形のまま止める */
	void UpdateEditor(float deltaTime) override;
	void Draw(Renderer* renderer) override;
	void DrawShadow(ShadowRenderer& shadowRenderer) override;

	const ClothSimulation& GetSimulation() const { return mSimulation; }
	const std::vector<Vertex3D>& GetDrawVertices() const { return mDrawVertices; }
	unsigned int GetDrawIndexCount() const { return mDrawIndexCount; }

private:
	/**
	 * @brief モデルを読み込み、粒子と描画資源を作る。モデルが変わった場合は作り直す
	 * @return 描画できる状態ならtrue
	 */
	bool EnsureResources();
	/** @brief 調整値の範囲と不正な値を直して、計算に渡す設定を作る @return 計算に使う設定 */
	ClothSimulation::Settings BuildSettings() const;
	/** @brief 粒子の位置と向きを、表裏の頂点へ書き込んでGPUへ送る */
	void WriteVertices();

	std::string mModelKey = "GEO_Curtain_001";
	std::string mLoadedModelKey;
	bool mHasTriedLoad = false;

	float mStiffness = 1500.0f;
	float mBendStiffness = 200.0f;
	float mDamping = 0.8f;
	float mMass = 1.0f;
	float mGravity = 10.0f;
	DirectX::SimpleMath::Vector3 mWindDirection = DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f);
	float mWindStrength = 6.0f;
	float mGustStrength = 0.8f;
	float mGustFrequency = 0.15f;
	float mTurbulence = 0.5f;
	bool mUseWall = true;
	float mWallDistance = 0.6f;
	bool mPreviewInEditor = true;
	// 他の描画Componentと同じく、既定で影を落とす。
	bool mCastShadow = true;

	float mPhase = 0.0f;			// 並べたカーテンが同じ動きにならないよう、UUIDから作る位相
	bool mIsPreviewing = false;		// Editのプレビューで布が動いているか

	ClothSimulation mSimulation;
	std::shared_ptr<StaticMesh> mMesh;
	std::vector<Vertex3D> mBaseVertices;	// モデルのままの頂点。UVと、ひだの陰影を持つ法線の元になる
	std::vector<int> mVertexToParticle;		// モデルの各頂点が対応する粒子の番号
	std::vector<Vertex3D> mDrawVertices;	// 前半が表、後半が裏の描画用頂点
	unsigned int mDrawIndexCount = 0;

	VertexBuffer<Vertex3D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	std::vector<std::unique_ptr<Material>> mMaterials;
	std::vector<Subset> mSubsets;
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
};
