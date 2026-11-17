#include "EnemyAreaAwareness.h"
#include "NavigationSystem.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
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
	// 壁際など格子の中心から吸着位置がずれる場所でも、同じ区画の中なら最寄りのノードはこれより近くにある。
	constexpr float OffGridDistanceRatio = 2.0f;

	// NavMeshSurfaceが水色で塗るため、重なっても見分けられるようノードは緑で描く。
	const Color NodeColor(0.25f, 1.0f, 0.35f, 1.0f);

	// 8方向でつなぐと格子ごとに×字の線が重なって見づらいため、斜めの隣接線は直交方向より薄く描く。
	constexpr float StraightEdgeAlpha = 0.55f;
	constexpr float DiagonalEdgeAlpha = 0.25f;
}

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序。視界（30）の後、AI（40）の前に更新し、後のフェーズで視界の結果をAIへ渡す位置に置く
 */
EnemyAreaAwareness::EnemyAreaAwareness(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// ノード間隔は保存だけを標準のPropertyに任せ、Inspectorでは下の独自表示で編集する。
	RegisterFloatProperty("NodeSpacing", "Node Spacing", mNodeSpacing, 0.1f, MinNodeSpacing, MaxNodeSpacing, PropertyFlags::Serialize);

	// ドラッグ中に値が変わるたびに作り直すと、広いマップでは1回の構築に時間がかかりEditorの操作が止まるため、
	// ドラッグしている間は作り直しを待ち、離したときにまとめて作り直す。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			ImGui::DragFloat("Node Spacing", &mNodeSpacing, 0.1f, MinNodeSpacing, MaxNodeSpacing, "%.2f");
			mIsEditingSpacing = ImGui::IsItemActive();
			ImGui::SetItemTooltip("Distance between grid nodes. The grid is rebuilt when you release the slider.");
		});

	RegisterBoolProperty("DrawNodes", "Draw Nodes", mDrawNodes);
	RegisterBoolProperty("DrawEdges", "Draw Edges", mDrawEdges);

	RegisterEnumProperty("GridState", "Grid State", mGridState, AreaGridStateNames, std::size(AreaGridStateNames), PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("NodeCount", "Node Count", mNodeCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterIntProperty("EdgeCount", "Edge Count", mEdgeCount, 1.0f, 0, 0, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	RegisterFloatProperty("BuildMilliseconds", "Build Time (ms)", mBuildMilliseconds, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);

	// NavMeshの世代番号やノード間隔が変わらないまま結果を確かめ直したいときのために、手動でも作り直せるようにする。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			if (ImGui::Button("Rebuild Grid"))
			{
				mIsRebuildRequested = true;
			}
			ImGui::SetItemTooltip("Rebuilds the grid from the enemy's position. It also rebuilds automatically when the NavMesh, Node Spacing or the enemy's area changes.");
		});
}

void EnemyAreaAwareness::StartRuntime()
{
	InitDebugShader();
}

void EnemyAreaAwareness::UpdateRuntime(float deltaTime)
{
	RefreshGrid();
}

void EnemyAreaAwareness::StartEditor()
{
	InitDebugShader();
}

void EnemyAreaAwareness::UpdateEditor(float deltaTime)
{
	RefreshGrid();
}

void EnemyAreaAwareness::InitDebugShader()
{
	if (mIsDebugShaderRequested)
	{
		return;
	}
	mIsDebugShaderRequested = true;

	// NavMeshSurfaceと同じく、テクスチャを使わず頂点カラーだけを出力するデバッグ線用シェーダーを使う。
	// 作成に失敗した場合はIsValidがfalseのままになり、描画だけを止めてグリッドの構築は続ける。
	if (FAILED(mDebugShader.Create("Shader/VertexShader.hlsl", "Shader/DebugLinePixelShader.hlsl", InputElementType::Model)))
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

	const auto buildStart = std::chrono::steady_clock::now();
	mGridState = AreaAwarenessGridBuilder::Build(mNodeSpacing, startPosition, mMap);
	const auto buildEnd = std::chrono::steady_clock::now();
	mBuildMilliseconds = std::chrono::duration<float, std::milli>(buildEnd - buildStart).count();

	mBuiltNodeSpacing = mNodeSpacing;
	mBuiltNavMeshGeneration = NavigationSystem::GetInstance().GetNavMeshGeneration();
	mBuiltStartPosition = startPosition;
	mIsRebuildRequested = false;

	mNodeCount = mMap.GetNodeCount();
	mEdgeCount = mMap.GetEdgeCount();
	RebuildDebugMesh();
}

void EnemyAreaAwareness::RebuildDebugMesh()
{
	mDebugVertices.clear();
	mDebugIndices.clear();
	mNodeIndexCount = 0;
	mHasDebugMesh = false;

	const Vector3 lift(0.0f, mBuiltNodeSpacing * DebugHeightRatio, 0.0f);
	const float markerHalfSize = mBuiltNodeSpacing * NodeMarkerSizeRatio;

	// 線分ごとに頂点を2つ追加する。隣接線は斜めかどうかで透明度を変えるため、ノードの十字とは頂点を共有しない。
	auto addLine = [this](const Vector3& start, const Vector3& end, const Color& color)
	{
		const unsigned int firstIndex = static_cast<unsigned int>(mDebugVertices.size());

		Vertex3D vertex{};
		vertex.normal = Vector3::Up;
		vertex.color = color;
		vertex.position = start;
		mDebugVertices.push_back(vertex);
		vertex.position = end;
		mDebugVertices.push_back(vertex);

		mDebugIndices.push_back(firstIndex);
		mDebugIndices.push_back(firstIndex + 1);
	};

	const std::vector<AreaAwarenessMap::Node>& nodes = mMap.GetNodes();

	// ノードの十字を先に並べ、Draw NodesとDraw Edgesを個別に切り替えられるよう、インデックスの範囲を隣接線と分ける。
	for (const AreaAwarenessMap::Node& node : nodes)
	{
		const Vector3 center = node.position + lift;
		addLine(center - Vector3::UnitX * markerHalfSize, center + Vector3::UnitX * markerHalfSize, NodeColor);
		addLine(center - Vector3::UnitZ * markerHalfSize, center + Vector3::UnitZ * markerHalfSize, NodeColor);
	}
	mNodeIndexCount = static_cast<unsigned int>(mDebugIndices.size());

	for (const AreaAwarenessMap::Edge& edge : mMap.GetEdges())
	{
		Color color = NodeColor;
		color.w = StraightEdgeAlpha;
		if (edge.isDiagonal)
		{
			color.w = DiagonalEdgeAlpha;
		}

		addLine(nodes[edge.nodeA].position + lift, nodes[edge.nodeB].position + lift, color);
	}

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

	if (!mDrawNodes && !mDrawEdges)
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
	mDebugShader.SetGPU();
	mDebugVertexBuffer.SetGPU();
	mDebugIndexBuffer.SetGPU();

	if (mDrawNodes && mNodeIndexCount > 0)
	{
		deviceContext->DrawIndexed(mNodeIndexCount, 0, 0);
	}

	const unsigned int edgeIndexCount = static_cast<unsigned int>(mDebugIndices.size()) - mNodeIndexCount;
	if (mDrawEdges && edgeIndexCount > 0)
	{
		deviceContext->DrawIndexed(edgeIndexCount, mNodeIndexCount, 0);
	}
}
