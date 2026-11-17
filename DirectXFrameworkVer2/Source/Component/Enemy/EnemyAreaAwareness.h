#pragma once
#include "Component.h"
#include "AI/AreaAwarenessGridBuilder.h"
#include "AI/AreaAwarenessMap.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include <vector>

/**
 * @brief 敵の巡回・捜索に使う、敵が歩いて行ける範囲に並べたグリッドを持つ
 *
 * NavMeshが読み込まれた時点、焼き直された時点、ノード間隔を変えた時点、敵がグリッドの外へ動かされた時点でグリッドを作り直す。
 * Edit中も構築するため、Playせずにノードの並びや部屋同士のつながりを確認しながら間隔を調整できる。
 * 現時点ではグリッドの生成とデバッグ表示だけを行い、敵AIの判断には使っていない。
 */
class EnemyAreaAwareness : public Component
{
	DECLARE_COMPONENT(EnemyAreaAwareness)

private:
	static constexpr float MinNodeSpacing = 1.0f;	//最低のノードの幅
	static constexpr float MaxNodeSpacing = 50.0f;	//最大のノードの幅

	AreaAwarenessMap mMap;
	AreaGridState mGridState = AreaGridState::NotBuilt;

	float mNodeSpacing = 5.0f;		//ノードの間隔。AlphaSceneはステージを5倍に拡大しているため、実寸でおよそ1m
	bool mDrawNodes = true;
	bool mDrawEdges = true;

	// Inspectorで構築結果を確認するための値。構築のたびに更新する
	int mNodeCount = 0;
	int mEdgeCount = 0;
	float mBuildMilliseconds = 0.0f;	//前回の構築にかかった時間。ノード間隔を決める目安にする

	// 前回構築したときの条件。現在の値と比べ、作り直しが必要かを判断する
	float mBuiltNodeSpacing = 0.0f;
	unsigned int mBuiltNavMeshGeneration = 0;
	DirectX::SimpleMath::Vector3 mBuiltStartPosition = DirectX::SimpleMath::Vector3::Zero;	//広げ始めた敵の位置
	bool mIsRebuildRequested = true;	//Inspectorのボタンや初回の更新で、条件が変わっていなくても作り直す
	bool mIsEditingSpacing = false;		//Inspectorでノード間隔をドラッグ中か。離すまで作り直しを待つ

	// デバッグ表示用のGPU資源。ノードと隣接線を1つのバッファにまとめ、描画呼び出しの回数を抑える
	Shader mDebugShader;
	bool mIsDebugShaderRequested = false;	//シェーダーの作成を試みたか。失敗した場合に毎フレーム作り直さないようにする
	VertexBuffer<Vertex3D> mDebugVertexBuffer;
	IndexBuffer mDebugIndexBuffer;
	std::vector<Vertex3D> mDebugVertices;
	std::vector<unsigned int> mDebugIndices;
	unsigned int mNodeIndexCount = 0;	//mDebugIndicesの先頭からノードの十字に使うインデックスの数。残りが隣接線
	bool mHasDebugMesh = false;

	/** @brief デバッグ表示用のシェーダーを一度だけ作成する */
	void InitDebugShader();

	/**
	 * @brief NavMeshや設定、敵の位置が前回の構築から変わっていれば、グリッドを作り直す
	 *
	 * NavMeshSurfaceの開始はシーン内の並び順で決まり、この敵より後にNavMeshが読み込まれる場合もあるため、
	 * 開始時ではなく毎フレームの更新で読み込みを待つ。
	 */
	void RefreshGrid();

	/**
	 * @brief 敵がグリッドから離れた、つながっていない場所へ動かされたか調べる
	 *
	 * 同じ区画の中で動いただけなら近くにノードがあるため作り直さない。
	 * NavMeshから外れた場所に置かれてノードを置けない場合に毎フレーム作り直さないよう、前回の構築から動いていなければfalseを返す。
	 * @return 前回の構築時から動いており、最寄りのノードがノード間隔の数倍より遠い場合はtrue
	 */
	bool IsOwnerOutsideGrid() const;

	/** @brief 現在の設定と敵の位置でグリッドを作り直し、Inspectorの集計値とデバッグ表示を更新する */
	void RebuildGrid();

	/** @brief グリッドの内容から、ノードの十字と隣接線の頂点・インデックスを作り直してGPUへ転送する */
	void RebuildDebugMesh();

public:
	EnemyAreaAwareness(GameObject* owner, int updateOrder = 35);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void StartEditor() override;
	void UpdateEditor(float deltaTime) override;
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }

	const AreaAwarenessMap& GetMap() const { return mMap; }
	AreaGridState GetGridState() const { return mGridState; }
};
