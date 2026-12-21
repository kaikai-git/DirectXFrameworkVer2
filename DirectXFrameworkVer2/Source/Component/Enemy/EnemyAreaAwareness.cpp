#include "EnemyAreaAwareness.h"
#include "System/GameLoop/GameTime.h"
#include "Enemy/EnemyVision.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <imgui.h>
#include <iterator>

using DirectX::SimpleMath::Color;
using DirectX::SimpleMath::Vector3;

namespace
{
	// ノードの十字と隣接線を床から浮かせる高さの、ノード間隔に対する割合。
	// NavMeshの面と同じ高さに描くと深度が競合してちらつくため、ステージの縮尺に合わせて間隔に比例させる。
	constexpr float DebugHeightRatio = 0.1f;

	// ノードの十字の腕の長さの、ノード間隔に対する割合。隣のノードの十字と重ならない大きさにする。
	constexpr float NodeMarkerSizeRatio = 0.15f;

	// 敵の最寄りのノードがノード間隔のこの倍数より遠ければ、グリッドとつながっていない場所へ動かされたとみなす。
	constexpr float OffGridDistanceRatio = 2.0f;

	// 平面上で確率が広がるとき、広がる距離の2乗の平均は「拡散の速さ × 経過時間」のこの倍数になる。
	// 1秒後の広がりを設定した半径に合わせるため、半径の2乗をこの値で割って拡散の速さを求める。
	constexpr float SpreadSquaredPerDiffusion = 4.0f;

	// AreaAwarenessMapは直交の隣へ重み1、斜めの隣へ重み0.5で確率を流すため、上下左右の隣だけへ流す場合のこの倍数の速さで広がる。
	// （直交4本×重み1×距離1² ＋ 斜め4本×重み0.5×距離√2²）÷ 上下左右だけの場合の4 ＝ 2。
	// AreaAwarenessMapの重みを変えた場合は、この式で計算し直して合わせる。
	constexpr float EightNeighborSpreadRatio = 2.0f;

	//ノードは緑で描く。
	const Color NodeColor(0.25f, 1.0f, 0.35f, 1.0f);

	// 捜索・巡回で向かっている目的地のノードはマゼンタで描く。
	const Color TargetNodeColor(1.0f, 0.2f, 1.0f, 1.0f);

	// 8方向でつなぐと格子ごとに×字の線が重なって見づらいため、斜めの隣接線は直交方向より薄く描く。
	constexpr float StraightEdgeAlpha = 0.55f;
	constexpr float DiagonalEdgeAlpha = 0.25f;

	// ヒートマップ表示中の隣接線の灰色にする。
	const Color HeatmapEdgeColor(0.7f, 0.7f, 0.7f, 1.0f);

	constexpr std::size_t VerticesPerNode = 6;	//ノード一つの頂点数
	constexpr std::size_t VerticesPerEdge = 2;	//ノードをつなぐ線の頂点数

	// ヒートマップの色をGPUへ転送する間隔（秒）。
	// 未確認度は1分ほど、存在確率も数秒かけてゆっくり変わるため、毎フレーム数千個の頂点を転送するより、間引いても見た目は変わらない。
	constexpr float HeatmapRefreshInterval = 0.1f;

	// ヒートマップの3色。値が0（最近見た・いそうにない）なら青、0.5なら黄、1（長く見ていない・最もいそう）なら赤にして、
	// 敵が次に見に行きたい場所ほど目立つ暖色にする。
	const Color HeatLowColor(0.2f, 0.55f, 1.0f, 1.0f);
	const Color HeatMiddleColor(1.0f, 0.9f, 0.2f, 1.0f);
	const Color HeatHighColor(1.0f, 0.25f, 0.2f, 1.0f);

	/**
	 * @brief 0～1の値を、青・黄・赤の3色の間で補間した色に変える
	 * @param value 色にする値。範囲外は0～1に収める
	 * @return 値に応じた色
	 */
	Color GetHeatColor(float value)
	{
		const float clampedValue = std::clamp(value, 0.0f, 1.0f);

		// 0～0.5を青から黄、0.5～1を黄から赤へ分け、それぞれの区間の中の割合を0～1に引き伸ばして補間する。
		if (clampedValue < 0.5f)
		{
			return Color::Lerp(HeatLowColor, HeatMiddleColor, clampedValue * 2.0f);
		}
		return Color::Lerp(HeatMiddleColor, HeatHighColor, (clampedValue - 0.5f) * 2.0f);
	}
}

/**
 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序。視界（30）の後、AI（40）の前に更新し、後のフェーズで視界の結果をAIへ渡す位置に置く
 */
EnemyAreaAwareness::EnemyAreaAwareness(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// ノード間隔は保存だけを標準のPropertyに任せ、Inspectorでは下の独自表示で編集する。
	RegisterFloatProperty("NodeSpacing", "ノード間隔", mNodeSpacing, 0.1f, MinNodeSpacing, MaxNodeSpacing, PropertyFlags::Serialize);

	// ドラッグ中に値が変わるたびに作り直すと、広いマップでは1回の構築に時間がかかりEditorの操作が止まるため、
	// ドラッグしている間は作り直しを待ち、離したときにまとめて作り直す。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			ImGui::DragFloat("ノード間隔", &mNodeSpacing, 0.1f, MinNodeSpacing, MaxNodeSpacing, "%.2f");
			mIsEditingSpacing = ImGui::IsItemActive();
			ImGui::SetItemTooltip("グリッドのノードの間隔。スライダーを離したときにグリッドを作り直す。");
		});

	RegisterBoolProperty("DrawNodes", "ノード描画", mDrawNodes);
	RegisterBoolProperty("DrawEdges", "隣接線描画", mDrawEdges);
	RegisterBoolProperty("DrawProbes", "観測点描画", mDrawProbes);
	// 太さは描画のたびにシェーダーへ渡すだけなので、変えてもグリッドや頂点を作り直さずにすぐ反映される。
	RegisterFloatProperty("NodeLineWidth", "ノード線の太さ (px)", mNodeLineWidth, 0.1f, 1.0f, 20.0f);
	RegisterFloatProperty("EdgeLineWidth", "隣接線の太さ (px)", mEdgeLineWidth, 0.1f, 1.0f, 20.0f);
	RegisterEnumProperty("HeatmapMode", "ヒートマップ表示", mHeatmapMode);
	RegisterBoolProperty("UnseenPatrol", "未確認度で巡回", mIsUnseenPatrolEnabled);

	RegisterFloatProperty("ProbeHeight", "観測点の高さ", mProbeHeight, 0.1f, 0.0f, 100.0f);
	RegisterIntProperty("MaxRaycastsPerFrame", "1フレームの最大レイ数", mMaxRaycastsPerFrame, 1.0f, 1, 1024);
	RegisterFloatProperty("UnseenRecoveryTime", "未確認に戻るまでの時間 (秒)", mUnseenRecoveryTime, 1.0f, 1.0f, 3600.0f);
	RegisterFloatProperty("PresenceSpreadRadius", "存在確率の拡散半径 (1秒)", mPresenceSpreadRadius, 0.5f, 0.0f, 1000.0f);

	RegisterEnumProperty("GridState", "グリッド状態", mGridState, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("NodeCount", "ノード数", mNodeCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("EdgeCount", "隣接辺の数", mEdgeCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("BuildMilliseconds", "構築時間 (ms)", mBuildMilliseconds, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("NodesInView", "視野内のノード数", mNodesInView, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);

	// NavMeshの世代番号やノード間隔が変わらないまま結果を確かめ直したいときのために、手動でも作り直せるようにする。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			if (ImGui::Button("グリッドを再構築"))
			{
				mIsRebuildRequested = true;
			}
			ImGui::SetItemTooltip("敵の位置からグリッドを作り直す。\nNavMesh・ノード間隔・敵のいるエリアが変わったときも自動で作り直す。");
		});
}

/** @brief 開始直後の巡回先選択にも使えるよう、利用可能なNavMeshからグリッドを準備する */
void EnemyAreaAwareness::StartRuntime()
{
	InitDebugShader();
	mEnemyVision = mOwner->GetComponent<EnemyVision>();
	RefreshGrid();
}

void EnemyAreaAwareness::UpdateRuntime()
{
	// 巡回先の選択や視界の観測に使うグリッドを、現在のNavMeshにそろえる。
	RefreshGrid();

	const float deltaTime = Time::GetDeltaTime();

	// 見ていない時間の分だけ、どの場所も見に行く優先度を上げる。
	// 戻るまでの秒数が0に近い設定では、見た直後でもすぐに未確認へ戻す。
	float unseenIncrease = 1.0f;
	if (mUnseenRecoveryTime > MathUtility::ZeroEpsilon)
	{
		unseenIncrease = deltaTime / mUnseenRecoveryTime;
	}
	mMap.IncreaseUnseen(unseenIncrease);

	// 見失ったプレイヤーが動けた分だけ確率を広げてから観測する。
	// 先に広げることで、今フレームに見えている場所へ流れ込んだ確率も、観測でそのまま消せる。
	SpreadPresence(deltaTime);

	// 増やした後に観測することで、今フレームに見えている場所は0のまま表示される。
	ObserveNodes();

	// プレイヤーが見えている場所は観測で消えるため、消した後に集め直す。
	// 先に集めると、プレイヤーのいるノード自体も見えているノードとして消えてしまう。
	ObservePlayer();

	// 観測で消した確率の分を、まだ見ていない場所へ配り直す。
	mMap.NormalizePresence();
	UpdateHeatmap(deltaTime);
}

void EnemyAreaAwareness::StartEditor()
{
	InitDebugShader();
}

void EnemyAreaAwareness::UpdateEditor(float deltaTime)
{
	RefreshGrid();

	// Edit中は観測しないため値は変わらないが、Inspectorで表示方法を切り替えたときは色を塗り直す。
	UpdateHeatmap(deltaTime);
}

void EnemyAreaAwareness::InitDebugShader()
{
	if (mIsDebugShaderRequested)
	{
		return;
	}
	mIsDebugShaderRequested = true;

	// Releaseビルドではグリッドを描画しないため、デバッグ線用シェーダーを作らない。
	// シェーダーが無効なままでもDrawDebugが描画を止めるだけで、グリッドの構築と観測には影響しない。
	if constexpr (!DebugDrawSettings::IsAvailable)
	{
		return;
	}

	// NavMeshSurfaceと同じく頂点カラーだけを出力するデバッグ線用シェーダーに、線を画面上で太くするジオメトリシェーダーを挟んだものを使う。
	// 作成に失敗した場合はIsValidがfalseのままになり、描画だけを止めてグリッドの構築は続ける。
	if (FAILED(mDebugShader.Create()))
	{
		return;
	}
}

void EnemyAreaAwareness::RefreshGrid()
{
	// Inspectorの描画は毎フレームこの値を設定し直すため、ここで読み取って戻しておく。
	// ドラッグ中にInspectorを閉じた場合も、次のフレームで編集が終わったものとして扱える。
	const bool isEditingSpacing = mIsEditingSpacing;
	mIsEditingSpacing = false;

	const NavigationSystem& navigation = NavigationSystem::GetInstance();
	if (!navigation.IsReady())
	{
		// NavMeshが破棄された後も古いグリッドを表示し続けると、無くなった床の上にノードが残って見えるため一度だけ消す。
		if (mGridState != AreaGridState::NavMeshNotReady)
		{
			mMap.Clear();
			mGridState = AreaGridState::NavMeshNotReady;
			mNodeCount = 0;
			mEdgeCount = 0;
			RebuildDebugMesh();
		}
		return;
	}

	const bool isNavMeshChanged = navigation.GetNavMeshGeneration() != mBuiltNavMeshGeneration;
	const bool isSpacingChanged = std::fabs(mNodeSpacing - mBuiltNodeSpacing) > MathUtility::ZeroEpsilon && !isEditingSpacing;
	if (mIsRebuildRequested || isNavMeshChanged || isSpacingChanged || IsOwnerOutsideGrid())
	{
		RebuildGrid();
		return;
	}

	// Inspectorで調べる高さを変えた場合は、縦線の先端を新しい高さへ合わせるため、表示だけを作り直す。
	if (std::fabs(mProbeHeight - mDebugMeshProbeHeight) > MathUtility::ZeroEpsilon)
	{
		RebuildDebugMesh();
	}
}

bool EnemyAreaAwareness::IsOwnerOutsideGrid() const
{
	if (!mTransform)
	{
		return false;
	}

	const Vector3 ownerPosition = mTransform->GetWorldPosition();
	if (Vector3::DistanceSquared(ownerPosition, mBuiltStartPosition) <= MathUtility::ZeroEpsilon)
	{
		return false;
	}

	// 同じ区画の中にいれば近くに必ずノードがあるため、最寄りのノードまでの距離で区画を出たかを判断する。
	const int nearestNode = mMap.FindNearestNode(ownerPosition);
	if (nearestNode < 0)
	{
		return true;
	}

	const float offGridDistance = mBuiltNodeSpacing * OffGridDistanceRatio;
	return Vector3::DistanceSquared(ownerPosition, mMap.GetNodes()[nearestNode].position) > offGridDistance * offGridDistance;
}

void EnemyAreaAwareness::RebuildGrid()
{
	// JSONから範囲外の間隔が読み込まれた場合も、格子の数が極端にならないよう範囲内に収める。
	mNodeSpacing = std::clamp(mNodeSpacing, MinNodeSpacing, MaxNodeSpacing);

	Vector3 startPosition = Vector3::Zero;
	if (mTransform)
	{
		startPosition = mTransform->GetWorldPosition();
	}

	const std::chrono::steady_clock::time_point buildStart = std::chrono::steady_clock::now();
	mGridState = AreaAwarenessGridBuilder::Build(mNodeSpacing, startPosition, mMap);
	const std::chrono::steady_clock::time_point buildEnd = std::chrono::steady_clock::now();
	mBuildMilliseconds = std::chrono::duration<float, std::milli>(buildEnd - buildStart).count();

	mBuiltNodeSpacing = mNodeSpacing;
	mBuiltNavMeshGeneration = NavigationSystem::GetInstance().GetNavMeshGeneration();
	mBuiltStartPosition = startPosition;
	mIsRebuildRequested = false;

	// 作り直したグリッドではノードの番号とノードの数が変わるため、観測の続きの位置を最初に戻す。
	mObservationCursor = 0;

	mNodeCount = mMap.GetNodeCount();
	mEdgeCount = mMap.GetEdgeCount();
	RebuildDebugMesh();
}

void EnemyAreaAwareness::RebuildDebugMesh()
{
	mDebugVertices.clear();
	mDebugIndices.clear();
	mNodeIndexCount = 0;
	mEdgeIndexCount = 0;
	mProbeIndexCount = 0;
	mHasDebugMesh = false;
	mDebugMeshProbeHeight = mProbeHeight;

	// Releaseビルドではグリッドを描画しないため、ノード数に比例する数千個の頂点とGPUバッファを作らない。
	// 上で調べる高さを記録してあるので、RefreshGridが高さの変化とみなして作り直しを繰り返すことはない。
	// mHasDebugMeshがfalseのままなので、ヒートマップの塗り直しも行われない。
	if constexpr (!DebugDrawSettings::IsAvailable)
	{
		return;
	}

	const Vector3 lift(0.0f, mBuiltNodeSpacing * DebugHeightRatio, 0.0f);
	const float markerHalfSize = mBuiltNodeSpacing * NodeMarkerSizeRatio;
	const Vector3 probeOffset(0.0f, mProbeHeight, 0.0f);

	// 頂点を1つ追加し、その頂点の番号を返す。
	// 隣接線は斜めかどうかで透明度を変えるため、ノードの十字とは頂点を共有せず、線ごとに頂点を作る。
	auto addVertex = [this](const Vector3& position, const Color& color)
	{
		const unsigned int vertexIndex = static_cast<unsigned int>(mDebugVertices.size());

		Vertex3D vertex{};
		vertex.normal = Vector3::Up;
		vertex.color = color;
		vertex.position = position;
		mDebugVertices.push_back(vertex);
		return vertexIndex;
	};

	// Draw Nodes・Draw Edges・Draw Probesを個別に切り替えられるよう、インデックスは十字・隣接線・縦線の3つに分けて作り、
	// 最後にこの順でつなげて、描画するときに範囲を指定する。
	std::vector<unsigned int> nodeIndices;
	std::vector<unsigned int> edgeIndices;
	std::vector<unsigned int> probeIndices;

	const std::vector<AreaAwarenessMap::Node>& nodes = mMap.GetNodes();
	const float peakPresence = mMap.GetPeakPresence();

	// 頂点はノードごとにVerticesPerNode個ずつ、ノードと同じ順番で並べる。ヒートマップの塗り直しはこの並びを前提にする。
	for (std::size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		const AreaAwarenessMap::Node& node = nodes[nodeIndex];
		const Vector3 center = node.position + lift;
		const Color color = GetNodeColor(static_cast<int>(nodeIndex), peakPresence);

		nodeIndices.push_back(addVertex(center - Vector3::UnitX * markerHalfSize, color));
		nodeIndices.push_back(addVertex(center + Vector3::UnitX * markerHalfSize, color));
		nodeIndices.push_back(addVertex(center - Vector3::UnitZ * markerHalfSize, color));
		nodeIndices.push_back(addVertex(center + Vector3::UnitZ * markerHalfSize, color));

		// 十字の中心から、観測で遮蔽を調べる点までの縦線。
		// 十字は床の位置を示すために床すれすれに描くため、実際に調べている点がどこかを画面で確かめられるようにする。
		probeIndices.push_back(addVertex(center, color));
		probeIndices.push_back(addVertex(node.position + probeOffset, color));
	}

	// 隣接線の頂点は、ノードの頂点の後ろに、隣接と同じ順番でVerticesPerEdge個ずつ並べる。表示方法を切り替えたときの塗り直しはこの並びを前提にする。
	for (const AreaAwarenessMap::Edge& edge : mMap.GetEdges())
	{
		const Color color = GetEdgeColor(edge);
		edgeIndices.push_back(addVertex(nodes[edge.nodeA].position + lift, color));
		edgeIndices.push_back(addVertex(nodes[edge.nodeB].position + lift, color));
	}
	mAppliedHeatmapMode = mHeatmapMode;
	mAppliedTargetNode = mTargetNode;
	mHeatmapRefreshTimer = HeatmapRefreshInterval;

	mNodeIndexCount = static_cast<unsigned int>(nodeIndices.size());
	mEdgeIndexCount = static_cast<unsigned int>(edgeIndices.size());
	mProbeIndexCount = static_cast<unsigned int>(probeIndices.size());
	mDebugIndices.insert(mDebugIndices.end(), nodeIndices.begin(), nodeIndices.end());
	mDebugIndices.insert(mDebugIndices.end(), edgeIndices.begin(), edgeIndices.end());
	mDebugIndices.insert(mDebugIndices.end(), probeIndices.begin(), probeIndices.end());

	// 空の配列からはGPUバッファを作れないため、ノードが無い場合は描画しない状態のままにする。
	if (mDebugIndices.empty())
	{
		return;
	}

	mDebugVertexBuffer.Create(mDebugVertices);
	mDebugIndexBuffer.Create(mDebugIndices);
	mHasDebugMesh = true;
}

void EnemyAreaAwareness::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mHasDebugMesh || !mDebugShader.IsValid())
	{
		return;
	}

	if (!mDrawNodes && !mDrawEdges && !mDrawProbes)
	{
		return;
	}

	// 頂点はすでにワールド座標で作っているため、ワールド行列には単位行列を使う。
	DirectX::SimpleMath::Matrix identity = DirectX::SimpleMath::Matrix::Identity;
	renderer->SetWorldMatrix(&identity);

	// 斜めの隣接線を薄く描くために半透明の合成を使う。直前に描いたComponentが合成方法を変えている場合もあるため設定し直す。
	Renderer::SetBlendState(BlendState::AlphaBlend);

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
	mDebugVertexBuffer.SetGPU();
	mDebugIndexBuffer.SetGPU();

	// デバッグ描画は深度を書き込まないため、後に描いた線が手前に見える。
	// 上下左右の隣接線は十字の腕と同じ位置を通るので、隣接線を先に描き、ノードの色が半透明の線に混ざらないよう十字を最後に重ねる。
	// インデックスは十字・隣接線・縦線の順に並んでいるため、それぞれの先頭の位置を指定して描く。
	// 十字と隣接線で太さを変えるため、太さを渡し直してから描く。ビューポートが無く太さを換算できない場合は描かない。
	if ((mDrawEdges && mEdgeIndexCount > 0) || (mDrawProbes && mProbeIndexCount > 0))
	{
		if (mDebugShader.SetGPU(mEdgeLineWidth))
		{
			if (mDrawEdges && mEdgeIndexCount > 0)
			{
				deviceContext->DrawIndexed(mEdgeIndexCount, mNodeIndexCount, 0);
			}

			if (mDrawProbes && mProbeIndexCount > 0)
			{
				deviceContext->DrawIndexed(mProbeIndexCount, mNodeIndexCount + mEdgeIndexCount, 0);
			}
		}
	}

	if (mDrawNodes && mNodeIndexCount > 0 && mDebugShader.SetGPU(mNodeLineWidth))
	{
		deviceContext->DrawIndexed(mNodeIndexCount, 0, 0);
	}

	// ジオメトリシェーダーを残すと、Shaderクラスを通さずにシェーダーを設定する後続の描画で三角形が描かれなくなるため外しておく。
	ThickLineShader::Unbind();
}

/**
 * @brief レイを毎回視野内すべてに飛ばすのは重いから一旦4本だけ飛ばす
 *
 */
void EnemyAreaAwareness::ObserveNodes()
{
	mNodesInView = 0;

	const int nodeCount = mMap.GetNodeCount();
	if (!mEnemyVision || nodeCount == 0)
	{
		return;
	}

	// 視界コーンやプレイヤーの判定と同じ視線を使い、首を振って見回した方向もそのまま観測に反映する。
	EnemyVision::EyePose eye;
	if (!mEnemyVision->TryGetEyePose(eye))
	{
		return;
	}

	//高さを調整できるようにする
	const Vector3 probeOffset(0.0f, mProbeHeight, 0.0f);
	const std::vector<AreaAwarenessMap::Node>& nodes = mMap.GetNodes();
	int raycastCount = 0;
	int nextCursor = mObservationCursor;

	// 前回の続きから全ノードを1周する。視野の判定は内積だけで軽いため全ノードに行い、
	// 重い遮蔽のレイだけを上限の本数までに抑える。上限に達した後も、視野内のノードの数を数えるために1周を続ける。
	for (int step = 0; step < nodeCount; ++step)
	{
		const int nodeIndex = (mObservationCursor + step) % nodeCount;
		const Vector3 probePosition = nodes[nodeIndex].position + probeOffset;
		if (!mEnemyVision->IsPointInsideVision(eye, probePosition))
		{
			continue;
		}
		++mNodesInView;

		// 上限を超えた視野内のノードは、レイを飛ばさず次のフレームに回す。
		// 調べていないノードを見えたことにはしないため、未確認度も存在確率もそのまま残る。
		if (raycastCount >= mMaxRaycastsPerFrame)
		{
			continue;
		}
		++raycastCount;

		// 次のフレームは、最後にレイを飛ばしたノードの次から調べる。
		// こうすると視野内のノードが上限より多くても、全員に順番が回ってくる。
		nextCursor = nodeIndex + 1;

		if (mEnemyVision->HasLineOfSight(eye, probePosition))
		{
			mMap.MarkSeen(nodeIndex);
		}
	}

	mObservationCursor = nextCursor % nodeCount;
}

void EnemyAreaAwareness::SpreadPresence(float deltaTime)
{
	// 間隔の決まっていないグリッドでは、広がる距離をノードの数に直せない。
	if (!mMap.HasPresence() || mBuiltNodeSpacing <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	// 1秒後に設定した半径だけ広がる、拡散の速さを求める。
	// 広がりは時間の平方根でしか伸びない（1秒後に30なら、4秒後は30×√4＝60、9秒後は30×√9＝90）
	// 物理の拡散式 平面（x と y の2方向）で広がるとき：1秒後の広がりの2乗 ＝ 4 × D
	// そのため半径を2倍にするには速さを4倍にする必要があり、半径の2乗から求める。
	const float spreadRadiusSquared = mPresenceSpreadRadius * mPresenceSpreadRadius;
	const float diffusionSpeed = spreadRadiusSquared / SpreadSquaredPerDiffusion;

	// フレームレートが変わっても1秒間に広がる量が同じになるよう、このフレームの経過時間の分だけに
	const float frameDiffusion = diffusionSpeed * deltaTime;

	// ここまではワールドの長さの単位なので、ノード間隔を1とした単位に直す。
	// 間隔が狭いほど同じ距離に多くのノードが並ぶため多く流す必要があり、広がりは平方根でしか伸びないため間隔の2乗で割る。
	// こうしておくことで、ノード間隔を変えてもワールド上での広がる速さが変わらない。
	const float nodeSpacingSquared = mBuiltNodeSpacing * mBuiltNodeSpacing;
	const float frameDiffusionInNodeUnits = frameDiffusion / nodeSpacingSquared;

	// 斜めの隣にも流す分だけ速く広がるため、その倍率で割って狙った速さに戻す。
	// 数式で書くと、拡散の式 ∂p/∂t = D∇²p を8方向の格子で1フレーム進める割合 D・dt / (2h²) を求めている。
	const float spreadAmount = frameDiffusionInNodeUnits / EightNeighborSpreadRatio;
	mMap.DiffusePresence(spreadAmount);
}

void EnemyAreaAwareness::ObservePlayer()
{
	if (!mEnemyVision || EnemyPerceptionDebugSettings::IsPlayerVisionBlocked() || !mEnemyVision->CanSeeTarget())
	{
		return;
	}

	GameObject* target = mEnemyVision->GetTarget();
	if (!target || !target->GetTransform())
	{
		return;
	}

	NotifyPlayerPosition(target->GetTransform()->GetWorldPosition());
}

void EnemyAreaAwareness::NotifyPlayerPosition(const Vector3& position)
{
	// 作り直しの途中など、グリッドを作ったときの間隔が分からない間は、位置をノードへ対応付けられない。
	if (mBuiltNodeSpacing <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	const int nearestPlayerNodeIndex = AreaAwarenessGridBuilder::FindNodeForPosition(mMap, mBuiltNodeSpacing, position);

	// グリッドを広げきれなかった場所や、敵が歩いて行けない場所にいる場合は、地図の上で位置を表せない。
	// 推測を捨てるより、最後にグリッドの上で見た位置から広げた推測を続ける方が、見失った後の手掛かりが残る。
	if (nearestPlayerNodeIndex < 0)
	{
		return;
	}

	mMap.ConcentratePresence(nearestPlayerNodeIndex);
}

int EnemyAreaAwareness::FindOwnerNode() const
{
	if (!mTransform || mBuiltNodeSpacing <= MathUtility::ZeroEpsilon)
	{
		return -1;
	}

	const Vector3 ownerPosition = mTransform->GetWorldPosition();

	// 薄い壁のそばで壁の向こうのノードを敵の居場所にすると、隣接をたどった距離が実際に歩く距離とずれるため、歩いて行けるノードから測る。
	int startNode = AreaAwarenessGridBuilder::FindNodeForPosition(mMap, mBuiltNodeSpacing, ownerPosition);

	// 敵がNavMeshの縁に立っているなどで歩いて行けるノードが見つからなくても捜索や巡回を止めないよう、最寄りのノードから測る。
	if (startNode < 0)
	{
		startNode = mMap.FindNearestNode(ownerPosition);
	}
	return startNode;
}

int EnemyAreaAwareness::FindSearchTarget(float distanceScale, const std::vector<int>& excludedNodes) const
{
	if (!mMap.HasPresence())
	{
		return -1;
	}

	return mMap.FindSearchTarget(FindOwnerNode(), distanceScale, excludedNodes);
}

int EnemyAreaAwareness::FindPatrolTarget(float distanceScale, float minPathDistance, const std::vector<int>& excludedNodes) const
{
	return mMap.FindPatrolTarget(FindOwnerNode(), distanceScale, minPathDistance, excludedNodes);
}

void EnemyAreaAwareness::MarkVisited(int nodeIndex)
{
	mMap.MarkSeen(nodeIndex);

	// 消した存在確率の分を残りの場所へ配り直す
	mMap.NormalizePresence();
}

/**
 * @details
 * - 目的地のノードなら、表示方法にかかわらず目的地の色を返して終了する
 * - 未確認度の表示なら、未確認度をヒートマップの色にする
 * - 存在確率の表示なら、最も高いノードに対する割合をヒートマップの色にする
 * - 色分けしない表示なら、ノードの色を返す
 */
DirectX::SimpleMath::Color EnemyAreaAwareness::GetNodeColor(int nodeIndex, float peakPresence) const
{
	// 目的地はヒートマップの値より優先して塗り、値の色に埋もれずにどこへ向かっているかを見分けられるようにする。
	// グリッドを作り直した直後は、ステートが古いグリッドの番号を持っている場合があるが、範囲外の番号はどのノードとも一致しないため塗られない。
	if (nodeIndex == mTargetNode)
	{
		return TargetNodeColor;
	}

	const AreaAwarenessMap::Node& node = mMap.GetNodes()[nodeIndex];
	if (mHeatmapMode == AreaHeatmapMode::Unseen)
	{
		return GetHeatColor(node.unseen);
	}

	if (mHeatmapMode == AreaHeatmapMode::Presence)
	{
		// 推測していない間は、どこにもいる手掛かりが無いことを、最も低い色で表す。
		if (peakPresence <= MathUtility::ZeroEpsilon)
		{
			return GetHeatColor(0.0f);
		}

		// 確率の値はノード数に応じて小さくなるため、最も高いノードを1とした割合で塗り、どこが一番いそうかを見分けられるようにする。
		return GetHeatColor(node.presence / peakPresence);
	}
	return NodeColor;
}

DirectX::SimpleMath::Color EnemyAreaAwareness::GetEdgeColor(const AreaAwarenessMap::Edge& edge) const
{
	Color color = NodeColor;
	if (mHeatmapMode != AreaHeatmapMode::Off)
	{
		color = HeatmapEdgeColor;
	}

	color.w = StraightEdgeAlpha;
	if (edge.isDiagonal)
	{
		color.w = DiagonalEdgeAlpha;
	}
	return color;
}

void EnemyAreaAwareness::ApplyEdgeColors()
{
	// 隣接線の頂点は、すべてのノードの頂点の後ろから始まる（並びはVerticesPerNodeの説明を参照）。
	const std::vector<AreaAwarenessMap::Edge>& edges = mMap.GetEdges();
	const std::size_t firstEdgeVertex = mMap.GetNodes().size() * VerticesPerNode;
	for (std::size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex)
	{
		const Color color = GetEdgeColor(edges[edgeIndex]);
		const std::size_t firstVertex = firstEdgeVertex + edgeIndex * VerticesPerEdge;

		// 頂点配列がグリッドより短い場合は、作り直しの途中で並びが合っていないため塗らない。
		if (firstVertex + VerticesPerEdge > mDebugVertices.size())
		{
			break;
		}

		for (std::size_t vertex = 0; vertex < VerticesPerEdge; ++vertex)
		{
			mDebugVertices[firstVertex + vertex].color = color;
		}
	}
}

void EnemyAreaAwareness::ApplyNodeColors()
{
	// ノードごとの頂点（十字と縦線）は、すべて同じ色で塗る。
	const std::vector<AreaAwarenessMap::Node>& nodes = mMap.GetNodes();
	const float peakPresence = mMap.GetPeakPresence();
	for (std::size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex)
	{
		const Color color = GetNodeColor(static_cast<int>(nodeIndex), peakPresence);
		const std::size_t firstVertex = nodeIndex * VerticesPerNode;

		// 頂点配列がグリッドより短い場合は、作り直しの途中で並びが合っていないため塗らない。
		if (firstVertex + VerticesPerNode > mDebugVertices.size())
		{
			break;
		}

		for (std::size_t vertex = 0; vertex < VerticesPerNode; ++vertex)
		{
			mDebugVertices[firstVertex + vertex].color = color;
		}
	}
}

void EnemyAreaAwareness::UpdateHeatmap(float deltaTime)
{
	if (!mHasDebugMesh)
	{
		return;
	}

	// 十字も隣接線も縦線も表示していない間は、色を作り直しても見えないため転送しない。
	// 毎回数千個の頂点を送ることになるため、デバッグ表示を切った普段のプレイで無駄な処理をしないようにする。
	if ((!mDrawNodes && !mDrawEdges && !mDrawProbes) || !DebugDrawSettings::IsEnabled())
	{
		return;
	}

	// Inspectorで表示方法を切り替えた場合は、待たずにすぐ塗り直す。
	const bool isModeChanged = mHeatmapMode != mAppliedHeatmapMode;

	// 目的地が変わった場合も、間引きの間隔を待たずに塗り直す。
	// 待つと選び直した直後に古い目的地が光ったままになり、どのノードへ向かっているのかを見誤るため。
	const bool isTargetChanged = mTargetNode != mAppliedTargetNode;
	if (!isModeChanged && !isTargetChanged)
	{
		// 色分けしない間は、目的地が変わらない限り色が変わらないため、転送しない。
		if (mHeatmapMode == AreaHeatmapMode::Off)
		{
			return;
		}

		mHeatmapRefreshTimer -= deltaTime;
		if (mHeatmapRefreshTimer > 0.0f)
		{
			return;
		}
	}

	ApplyNodeColors();

	// 隣接線の色は表示方法だけで決まり、値では変わらないため、切り替えたときだけ塗り直す。
	if (isModeChanged)
	{
		ApplyEdgeColors();
	}
	mDebugVertexBuffer.Update(mDebugVertices);
	mAppliedHeatmapMode = mHeatmapMode;
	mAppliedTargetNode = mTargetNode;
	mHeatmapRefreshTimer = HeatmapRefreshInterval;
}
