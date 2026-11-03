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

	// 布として動かすモデルのAssetRegistry上のキー。頂点が格子状に並ぶモデルでないと布の計算ができず、動かさずに描く。
	std::string mModelKey = "GEO_Curtain_001";
	// 最後に読み込みを試したキー。InspectorでmModelKeyが変わったことを検出し、粒子と描画資源を作り直すために使う。
	std::string mLoadedModelKey;
	// 読み込みを試したか。キーが空同士でも未試行と区別でき、失敗したモデルを毎フレーム読み直さないよう、
	// mLoadedModelKeyとは別に持つ。
	bool mHasTriedLoad = false;

	// 以下の布と風の調整値は、BuildSettingsで範囲と非有限値を直してからClothSimulationへ渡す。
	// 長さと速さはモデルのローカル空間の単位なので、TransformのScaleを変えても揺れ方は変わらない。

	// 縦横と斜めのバネの硬さ。大きいほど布が伸びにくいが、発散しないよう計算の刻みが細かくなり処理が増える。
	float mStiffness = 1500.0f;
	// 1つ飛ばしのバネの硬さ。大きいほど折れ曲がりにくく、モデルのひだの形が保たれる。
	float mBendStiffness = 200.0f;
	// 速度に比例する空気抵抗。大きいほど揺れがすぐ収まる。
	float mDamping = 0.8f;
	// 粒子1個の質量。重いほど風に押されにくく、バネによる揺れもゆっくりになる。
	float mMass = 1.0f;
	// 重力加速度。布が下へ垂れる強さを決める。
	float mGravity = 10.0f;
	// 風の向き（ローカル空間）。計算時に正規化するので、長さは風の強さに影響しない。
	// 既定の-Zは、壁のある裏側(+Z)から布の表側へ吹き抜ける向き。
	DirectX::SimpleMath::Vector3 mWindDirection = DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f);
	// 風の速さ。布との相対速度が面を押す力になるので、布が風と同じ向きへ動くほど受ける力は弱まる。
	float mWindStrength = 6.0f;
	// 突風の強弱の深さ。0で一定の風、1に近いほど風の止まる時間ができる。
	float mGustStrength = 0.8f;
	// 突風の強弱が巡る頻度（毎秒）。0にすると強弱が変化しない。
	float mGustFrequency = 0.15f;
	// 場所による風のむらと横揺れの大きさ。大きいほど布全体が一様に動かず、細かく波打つ。
	float mTurbulence = 0.5f;
	// 布の裏側に壁を置くか。風や揺れで布が壁や窓を突き抜けて見えるのを防ぐ。
	bool mUseWall = true;
	// モデル原点から+Z方向の壁までの距離（ローカル単位）。粒子はこれより+Z側へ進めない。
	float mWallDistance = 0.6f;
	// Editでも布を動かして揺れ方を確認するか。falseにするとモデルの形へ戻して止める。
	bool mPreviewInEditor = true;
	// 他の描画Componentと同じく、既定で影を落とす。
	bool mCastShadow = true;

	float mPhase = 0.0f;			// 並べたカーテンが同じ動きにならないよう、UUIDから作る位相
	// Editのプレビューで布が動いているか。プレビューを止めたときに、一度だけモデルの形へ戻すために使う。
	bool mIsPreviewing = false;

	// 布の粒子とバネの計算。座標はモデルのローカル空間で、結果をWriteVerticesで描画用頂点へ書き込む。
	ClothSimulation mSimulation;
	// 読み込んだモデル。ResourceManagerがパス単位でキャッシュして他の描画Componentと共有するので、
	// 頂点は直接書き換えず、mBaseVerticesへ複製して使う。
	std::shared_ptr<StaticMesh> mMesh;
	std::vector<Vertex3D> mBaseVertices;	// モデルのままの頂点。UVと、ひだの陰影を持つ法線の元になる
	// モデルの各頂点が対応する粒子の番号。空の場合はモデルが格子にならず布の計算ができないので、動かさずに描く。
	std::vector<int> mVertexToParticle;
	std::vector<Vertex3D> mDrawVertices;	// 前半が表、後半が裏の描画用頂点
	// 表裏を合わせた描画用インデックスの総数。複製した裏面の分も含む。
	unsigned int mDrawIndexCount = 0;

	// mDrawVerticesを毎フレーム書き換えて送る動的頂点バッファ。通常描画と影で共有し、影も布と一緒に揺れるようにする。
	VertexBuffer<Vertex3D> mVertexBuffer;
	// 表面と、巻き順を反転した裏面のインデックス。布が動いても頂点のつながりは変わらないので、作成時に一度だけ書き込む。
	IndexBuffer mIndexBuffer;
	// モデルのMaterialDataから作ったマテリアル。Subset::materialIdxで引く。
	std::vector<std::unique_ptr<Material>> mMaterials;
	// 表裏を合わせ直した描画範囲。裏面の頂点は全頂点の後ろに並ぶため、インデックスを頂点配列全体での番号に直し、
	// vertexBaseは0にしている。
	std::vector<Subset> mSubsets;
	// マテリアル番号ごとのテクスチャ。テクスチャの無い番号は、前に描いた物のテクスチャが残らないよう外して描く。
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;
};
