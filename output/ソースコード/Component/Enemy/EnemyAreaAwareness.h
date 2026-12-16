#pragma once
#include "Component.h"
#include "AI/AreaAwarenessGridBuilder.h"
#include "AI/AreaAwarenessMap.h"
#include "IndexBuffer.h"
#include "ThickLineShader.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include <cstddef>
#include <iterator>
#include <vector>

class EnemyVision;

/**
 * @brief ノードの十字を何の値で色分けするか
 */
enum class AreaHeatmapMode
{
	Off,	//色分けせず、グリッドの形だけを確認する
	Unseen,		//未確認度。最近見た場所ほど青く、長く見ていない場所ほど赤くする
	// 存在確率。最も高いノードを最大として、プレイヤーがいそうな場所ほど赤くする。
	// 確率の値そのものはノード数に応じて小さくなり、そのまま色にするとほぼ全部が青になるため、最大値に対する割合で塗る。
	Presence,
};

/**
 * @brief 敵の巡回・捜索に使う、敵が歩いて行ける範囲に並べたグリッドを持つ
 *
 * NavMeshが読み込まれた時点、焼き直された時点、ノード間隔を変えた時点、敵がグリッドの外へ動かされた時点でグリッドを作り直す。
 * Edit中も構築するため、Playせずにノードの並びや部屋同士のつながりを確認しながら間隔を調整できる。
 * Play中は敵の視界でノードを調べ、見た場所の未確認度を0に戻す。作り直したグリッドでは、どの場所も未確認から始まる。
 * また、プレイヤーを見ている間はその位置のノードへ存在確率を集め、見失った後は時間とともに隣接するノードへ広げ、
 * 見通せた場所の確率を消すことで、見失ったプレイヤーがどこにいそうかを推測する。作り直したグリッドでは推測をやめる。
 * 存在確率は、プレイヤーを見失った後の捜索（StateSearch）が、次に確かめに行く場所を選ぶのに使う。
 * 未確認度は、巡回（StatePatrol）が次に見に行く場所を選ぶのに使う。Patrol By Unseenを切ると、巡回は巡回地点を順に回る。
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
	// 十字から観測で調べる点（mProbeHeight）までの縦線を描くか。
	// 縦線が多いと画面がにぎやかになるため、観測の結果を確かめたいときだけ表示する。
	bool mDrawProbes = false;
	// 十字の線の太さ（ピクセル）。グリッドの中で一番見たい印なので、隣接線より太くして目立たせる
	float mNodeLineWidth = 3.0f;
	// 隣接線と縦線の太さ（ピクセル）。8方向の隣接線は本数が多く、太すぎると格子が塗りつぶされて十字が埋もれるため細めにする
	float mEdgeLineWidth = 1.5f;
	AreaHeatmapMode mHeatmapMode = AreaHeatmapMode::Unseen;
	// 巡回で、巡回地点の代わりに未確認度で見に行く場所を選ぶか。
	// 巡回地点を置かなくても見回りをさせられるよう有効から始め、決まった順路を歩かせたい敵だけ切る。
	bool mIsUnseenPatrolEnabled = true;

	// 視界による観測の設定
	// ノードから遮蔽を調べる点までの高さ。AlphaSceneのプレイヤーがしゃがんだときの当たり判定の高さ（5.0）より少し低くし、
	// しゃがんだプレイヤーの頭が見える位置なら、その場所を見たとみなす。
	float mProbeHeight = 4.0f;
	// 1フレームに飛ばす遮蔽判定のレイの上限。視野内のノードがこれより多い場合は、残りを次のフレーム以降に回す。
	// AlphaSceneではレイ1本に約0.3ms（Debugビルド）かかるため、4本（約1.2ms）に抑える。
	// 敵の視野に入るノードは40個ほどなので、4本ずつでも10フレームほどで全部を調べ終わり、1分かけて変わる未確認度には十分間に合う。
	int mMaxRaycastsPerFrame = 4;
	// 見た直後（0）から完全に未確認（1）へ戻るまでの秒数。短いほど、同じ場所を見に行く間隔が短くなる
	float mUnseenRecoveryTime = 60.0f;
	// 見失ってから1秒後に、存在確率が広がる距離の目安（ワールド単位）。
	// 拡散で広げるため、その後は経過時間の平方根に比例して広がる（4秒後に2倍、9秒後に3倍）。
	// AlphaSceneでは、しゃがんだプレイヤー（速さ15）が5秒で動ける距離（75）に、5秒後の広がり（約67）が近くなる値にしている。
	float mPresenceSpreadRadius = 30.0f;

	// Inspectorで構築結果を確認するための値。構築のたびに更新する
	int mNodeCount = 0;
	int mEdgeCount = 0;
	float mBuildMilliseconds = 0.0f;	//前回の構築にかかった時間。ノード間隔を決める目安にする
	int mNodesInView = 0;				//前回の観測で視野内にあったノードの数。レイの上限と比べ、全部を調べ終えるまでのフレーム数の目安にする

	EnemyVision* mEnemyVision = nullptr;	//視線の位置と向き、遮蔽の判定を借りる
	int mObservationCursor = 0;				//次の観測で最初に調べるノードの番号。レイの上限を超えた分を、次のフレームで続きから調べるために使う
	float mHeatmapRefreshTimer = 0.0f;		//次にヒートマップの色をGPUへ転送するまでの残り時間
	std::optional<AreaHeatmapMode> mAppliedHeatmapMode;	//頂点の色を最後に作ったときの表示方法。まだ作っていなければ空。切り替えをすぐに反映するため覚えておく
	int mTargetNode = -1;			//捜索・巡回のステートが今向かっている目的地のノードの番号。目的地が無ければ-1。デバッグ表示で目的地だけを別の色で塗るために使う
	int mAppliedTargetNode = -1;	//頂点の色を最後に作ったときの目的地のノードの番号。目的地の変化をすぐに反映するため覚えておく

	// 前回構築したときの条件。現在の値と比べ、作り直しが必要かを判断する
	float mBuiltNodeSpacing = 0.0f;
	unsigned int mBuiltNavMeshGeneration = 0;
	DirectX::SimpleMath::Vector3 mBuiltStartPosition = DirectX::SimpleMath::Vector3::Zero;	//広げ始めた敵の位置
	bool mIsRebuildRequested = true;	//Inspectorのボタンや初回の更新で、条件が変わっていなくても作り直す
	bool mIsEditingSpacing = false;		//Inspectorでノード間隔をドラッグ中か。離すまで作り直しを待つ

	// デバッグ表示用のGPU資源。ノードと隣接線を1つのバッファにまとめ、描画呼び出しの回数を抑える
	// 通常の線は1ピクセルで見づらいため、画面上で決まったピクセル幅に広げる太線用のシェーダーで描く
	ThickLineShader mDebugShader;
	bool mIsDebugShaderRequested = false;	//シェーダーの作成を試みたか。失敗した場合に毎フレーム作り直さないようにする
	VertexBuffer<Vertex3D> mDebugVertexBuffer;
	IndexBuffer mDebugIndexBuffer;
	std::vector<Vertex3D> mDebugVertices;
	std::vector<unsigned int> mDebugIndices;
	// mDebugIndicesは十字・隣接線・縦線の順に並ぶ。表示を個別に切り替えるため、それぞれのインデックスの数を覚えて描く範囲を決める
	unsigned int mNodeIndexCount = 0;
	unsigned int mEdgeIndexCount = 0;
	unsigned int mProbeIndexCount = 0;
	float mDebugMeshProbeHeight = 0.0f;	//縦線を作ったときの調べる高さ。Inspectorで変えたら縦線を作り直すために覚えておく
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

	/** @brief グリッドの内容から、ノードの十字・隣接線・調べる点までの縦線の頂点とインデックスを作り直してGPUへ転送する */
	void RebuildDebugMesh();

	/**
	 * @brief 敵の視界の中にあるノードを調べ、遮られずに見えたノードの未確認度と存在確率を0に戻す
	 *
	 * 視野の内側かどうかは全ノードについて内積で調べ、遮蔽のレイは1フレームにmMaxRaycastsPerFrame本までに抑える。
	 * 上限を超えた分は、次のフレームでmObservationCursorから続きを調べる。
	 * レイを飛ばしていないノードは見えたものとして扱わない。
	 * 消した存在確率は配り直していないため、呼び出し側で合計を1へ戻す。
	 */
	void ObserveNodes();

	/**
	 * @brief 見失ったプレイヤーが経過時間の間に動けた分だけ、存在確率を隣接するノードへ広げる
	 * @param deltaTime 前フレームからの経過時間
	 */
	void SpreadPresence(float deltaTime);

	/**
	 * @brief 敵の視界にプレイヤーが映っていれば、その位置のノードへ存在確率を集める
	 *
	 * 敵AIが最後に見た位置を記録する条件と合わせ、疑念度にかかわらずプレイヤーが少しでも見えていれば位置が分かったものとする。
	 * デバッグ設定でプレイヤーの発見を止めている間は、敵AIと同じく見えていないものとして扱う。
	 */
	void ObservePlayer();

	/**
	 * @brief ノードの値と、目的地かどうかに合わせて十字の色を決める
	 * @param nodeIndex 色を決めるノードの番号。グリッドの範囲内であること
	 * @param peakPresence 全ノードの存在確率の最大値。存在確率の表示で、色の最大に対応させる
	 * @return 目的地のノードなら目的地の色、それ以外はヒートマップの表示方法に応じた色
	 */
	DirectX::SimpleMath::Color GetNodeColor(int nodeIndex, float peakPresence) const;

	/**
	 * @brief 隣接線の色を決める
	 * @param edge 色を決める隣接
	 * @return 表示方法と、斜めかどうかに応じた色
	 */
	DirectX::SimpleMath::Color GetEdgeColor(const AreaAwarenessMap::Edge& edge) const;

	/** @brief 頂点配列の中のノードの十字と縦線の色を、現在の値で塗り直す。GPUへの転送は呼び出し側で行う */
	void ApplyNodeColors();

	/** @brief 頂点配列の中の隣接線の色を、現在の表示方法で塗り直す。GPUへの転送は呼び出し側で行う */
	void ApplyEdgeColors();

	/**
	 * @brief ヒートマップの色を一定間隔でGPUへ転送する。表示方法が切り替わった場合はすぐに反映する
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateHeatmap(float deltaTime);

	/**
	 * @brief 行き先を選ぶときの出発点として、敵がいるノードを求める
	 * @return 敵がいるノードの番号。グリッドが無い場合は-1
	 */
	int FindOwnerNode() const;

public:
	EnemyAreaAwareness(GameObject* owner, int updateOrder = 35);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void StartEditor() override;
	void UpdateEditor(float deltaTime) override;
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AreaAwareness; }

	/**
	 * @brief プレイヤーの位置が分かったことを伝え、その位置のノードへ存在確率を集める
	 *
	 * 視界でプレイヤーを見ている間は毎フレーム自分で呼ぶ。視界以外でプレイヤーの位置が分かった場合にも外から呼べる。
	 * 位置に対応するノードが無い場合（グリッドを広げきれなかった場所など）は、それまでの推測をそのまま続ける。
	 * @param position プレイヤーのワールド座標
	 */
	void NotifyPlayerPosition(const DirectX::SimpleMath::Vector3& position);

	/**
	 * @brief 見失ったプレイヤーを探しに行く先として、存在確率が高く、敵から歩いて近いノードを選ぶ(Mapのほうに近いノードを選ぶ評価がある)
	 *
	 * 敵の位置に対応するノードから隣接をたどった距離で確率を割り引き、最も評価の高いノードを選ぶ（AreaAwarenessMap::FindSearchTarget）。
	 * @param distanceScale 確率を割り引く距離の目安（ワールド単位）。この距離だけ離れた場所は、確率が半分のすぐそばの場所と同じ評価になる
	 * @param excludedNodes 経路を作れなかったなど、行き先に選ばないノードの番号
	 * @return 選んだノードの番号。推測していない場合や、確率があり歩いて行ける場所が無い場合は-1
	 */
	int FindSearchTarget(float distanceScale, const std::vector<int>& excludedNodes) const;

	/**
	 * @brief 巡回で次に見に行く先として、長く見ていない場所で、敵から歩いて近いノードを選ぶ
	 *
	 * 敵の位置に対応するノードから隣接をたどった距離で未確認度を割り引き、最も評価の高いノードを選ぶ（AreaAwarenessMap::FindPatrolTarget）
	 * @param distanceScale 未確認度を割り引く距離の目安（ワールド単位）
	 * @param minPathDistance 行き先にする最短の距離（ワールド単位）。これより近い場所は、着いた後の見回しで見えるため選ばない
	 * @param excludedNodes 経路を作れなかったなど、行き先に選ばないノードの番号
	 * @return 選んだノードの番号。グリッドがまだ無い場合や、条件に合う場所が無い場合は-1
	 */
	int FindPatrolTarget(float distanceScale, float minPathDistance, const std::vector<int>& excludedNodes) const;

	/**
	 * @brief 敵がノードの場所まで行って確かめたことを伝え、そこを見たものとして未確認度と存在確率を消す
	 *
	 * 視界の観測は視野の外（背後や足元など）のノードを調べないため、行き先に着いてもそのノードの値が残ることがある。
	 * 残ったままだと同じ場所を行き先に選び続けるため、着いた時点で見たものとして扱う。
	 * 消した存在確率は残りの場所へ配り直し、確率のある場所が無くなった場合は推測をやめる。
	 * @param nodeIndex 確かめたノードの番号。範囲外の番号は無視する
	 */
	void MarkVisited(int nodeIndex);

	/**
	 * @brief 捜索・巡回で今向かっている目的地のノードを伝え、デバッグ表示でそのノードの十字を目的地の色で塗る
	 *
	 * 目的地の色はヒートマップの値の色より優先し、表示方法にかかわらず塗る。
	 * 目的地を外したときやステートを抜けるときは-1を渡し、古い目的地が塗られたまま残らないようにする。
	 * @param nodeIndex 目的地のノードの番号。目的地が無い場合は-1
	 */
	void SetTargetNode(int nodeIndex) { mTargetNode = nodeIndex; }

	bool IsUnseenPatrolEnabled() const { return mIsUnseenPatrolEnabled; }
	void SetUnseenPatrolEnabled(bool isEnabled) { mIsUnseenPatrolEnabled = isEnabled; }

	const AreaAwarenessMap& GetMap() const { return mMap; }
	AreaGridState GetGridState() const { return mGridState; }
	int GetNodesInView() const { return mNodesInView; }
};
