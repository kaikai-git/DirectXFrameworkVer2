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

	std::string mModelKey = "GEO_Curtain_001";	// 布として動かすモデルのキー
	std::string mLoadedModelKey;				// 読み込み済みのキー。変更されたら作り直す
	bool mHasTriedLoad = false;					// 読み込みを試したか。失敗時に毎フレーム再試行しない

	// 布と風の調整値。BuildSettingsで補正して計算へ渡す。単位はモデルのローカル空間
	float mStiffness = 1500.0f;		// 伸びにくさ。上げると計算回数が増える
	float mBendStiffness = 200.0f;	// 折れ曲がりにくさ。ひだの形を保つ
	float mDamping = 0.8f;			// 空気抵抗。大きいほど揺れがすぐ収まる
	float mMass = 1.0f;				// 粒子1個の質量。重いほど風に押されにくい
	float mGravity = 10.0f;			// 重力加速度
	DirectX::SimpleMath::Vector3 mWindDirection = DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f);	// 風の向き。正規化して使う
	float mWindStrength = 6.0f;		// 風の速さ
	float mGustStrength = 0.8f;		// 突風の強弱。0で一定、1で風の止む時間ができる
	float mGustFrequency = 0.15f;	// 突風の頻度（毎秒）
	float mTurbulence = 0.5f;		// 場所による風のむら。大きいほど細かく波打つ
	bool mUseWall = true;			// 裏側の壁で布の突き抜けを防ぐか
	float mWallDistance = 0.6f;		// 原点から+Z方向の壁までの距離
	bool mPreviewInEditor = true;	// Editでも揺れをプレビューするか
	bool mCastShadow = true;		// 他の描画Componentと同じく、既定で影を落とす

	float mPhase = 0.0f;			// 並べたカーテンが同じ動きにならないよう、UUIDから作る位相
	bool mIsPreviewing = false;		// Editのプレビュー中か。停止時にモデルの形へ戻すために使う

	ClothSimulation mSimulation;			// 布の計算。座標はモデルのローカル空間
	std::shared_ptr<StaticMesh> mMesh;		// 読み込んだモデル。他と共有するので書き換えない
	std::vector<Vertex3D> mBaseVertices;	// モデルのままの頂点。UVと、ひだの陰影を持つ法線の元になる
	std::vector<int> mVertexToParticle;		// 各頂点に対応する粒子番号。空なら布を動かさない
	std::vector<Vertex3D> mDrawVertices;	// 前半が表、後半が裏の描画用頂点
	unsigned int mDrawIndexCount = 0;		// 表裏を合わせたインデックス数

	VertexBuffer<Vertex3D> mVertexBuffer;	// 毎フレーム更新する動的頂点バッファ。影と共有
	IndexBuffer mIndexBuffer;				// 表と裏のインデックス。作成時のみ書き込む
	std::vector<std::unique_ptr<Material>> mMaterials;	// Subset::materialIdxで引くマテリアル
	std::vector<Subset> mSubsets;			// 表裏をまとめた描画範囲。インデックスは全頂点の通し番号
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;	// マテリアル番号ごとのテクスチャ
};
