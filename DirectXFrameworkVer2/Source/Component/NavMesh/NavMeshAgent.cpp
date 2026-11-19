#include "NavMeshAgent.h"
#include "Physics/MathUtility.h"
#include "Transform.h"
#include "GameObject.h"
#include "NavigationSystem.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
NavMeshAgent::NavMeshAgent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("MoveSpeed", "MoveSpeed", mMoveSpeed, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("StoppingDistance", "StoppingDistance", mStoppingDistance, 0.1f, 0.1f, 10.0f);
	RegisterBoolProperty("DrawPath", "Draw Path", mDrawPath);

}

void NavMeshAgent::StartRuntime()
{
}

void NavMeshAgent::UpdateRuntime(float deltaTime)
{
	mMoveDirection = Vector3::Zero;

	// 一時停止中は移動方向も0のままにし、体の向きは立ち止まって行う動作の側で決めさせる。
	if (!mTransform ||
		mIsPaused ||
		!mHasPath ||
		mCurrentPathIndex >= mPath.size())
	{
		return;
	}

	const Vector3 currentPosition = mTransform->GetWorldPosition();
	Vector3 targetPosition = mPath[mCurrentPathIndex];

	Vector3 toTarget = targetPosition - currentPosition;

	float distance = toTarget.Length();

	//現在の通過地点へ到着
	if (distance <= mStoppingDistance)
	{
		++mCurrentPathIndex;

		// 最終地点まで到着
		if (mCurrentPathIndex >= mPath.size())
		{
			CompletePath();
			return;
		}

		//次の通過地点へ向かう方向を改めて計算する
		targetPosition = mPath[mCurrentPathIndex];
		toTarget = targetPosition - currentPosition;
		distance = toTarget.Length();
	}

	if (distance <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	toTarget.Normalize();
	mMoveDirection = toTarget;

	const float moveDistance = mMoveSpeed * deltaTime;

	//目的地を通りすぎるときは目的地丁度に補正
	if (moveDistance >= distance)
	{
		mTransform->SetWorldPosition(targetPosition);

		++mCurrentPathIndex;

		if (mCurrentPathIndex >= mPath.size())
		{
			CompletePath();
		}

		return;
	}

	mTransform->SetWorldPosition(currentPosition +toTarget * moveDistance);
}

/**
 * @brief 経路線をDebugDrawを経由せずGPUへ直接デバッグ描画する
 *
 * Scene Passで描画するとデバッグ表示の切り替えが効かず、GameViewではポストプロセスもかかるため、
 * 他のNavMesh表示と同じDebug Passで描画する。
 * @param renderer ワールド行列を設定するレンダラー
 */
void NavMeshAgent::DrawDebug(Renderer* renderer)
{
	if (!renderer)
	{
		return;
	}

	// デバッグ頂点はすでにワールド座標なので、
   // 描画時のワールド行列には単位行列を使う
	DirectX::SimpleMath::Matrix identity = DirectX::SimpleMath::Matrix::Identity;

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

	renderer->SetWorldMatrix(&identity);

	//経路線を描画
	if (mDrawPath && mHasPathDebugMesh && !mPathDebugLineIndices.empty())
	{
		deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

		mDebugShader.SetGPU();
		mPathDebugVertexBuffer.SetGPU();
		mPathDebugIndexBuffer.SetGPU();

		deviceContext->DrawIndexed(static_cast<UINT>(mPathDebugLineIndices.size()), 0, 0);
	}
}

bool NavMeshAgent::SetDestination(const DirectX::SimpleMath::Vector3& destination)
{
	return StartPath(destination, false);
}

bool NavMeshAgent::SetDestinationNear(const DirectX::SimpleMath::Vector3& destination)
{
	return StartPath(destination, true);
}

bool NavMeshAgent::StartPath(const DirectX::SimpleMath::Vector3& destination, bool allowClosestReachable)
{
	mPath.clear();
	mCurrentPathIndex = 0;
	mHasPath = false;
	mHasArrived = false;

	if (!mTransform)
	{
		return false;
	}

	const Vector3 startPosition =mTransform->GetWorldPosition();

	//目的地があればその経路をmPathに入れる
	const NavigationSystem& navigationSystem = NavigationSystem::GetInstance();
	const bool found = allowClosestReachable
		? navigationSystem.FindPathToClosestReachablePoint(startPosition, destination, mPath)
		: navigationSystem.FindPath(startPosition, destination, mPath);
	if (found)
	{
		// 経路線は目的地を決めるたびにGPUバッファとシェーダーを作り直すため、敵が行き先を選び直すほど負荷になる。
		// Releaseビルドでは表示しないので作らない。
		if constexpr (DebugDrawSettings::IsAvailable)
		{
			if (!CreatePathDebugMesh(mPath))
			{
				std::cerr << "Failed to create path debug mesh." << std::endl;
			}
		}
	}
	else
	{
		return false;

	}
	
	if (mPath.empty())
	{
		return false;
	}

	//for (const auto& point : mPath)
	//{
	//	std::cout << point.x << ", " << point.y << ", " << point.z << std::endl;
	//}

 //  // 0番は現在地点に近いため、
 //  // 2点以上ある場合は1番目から追従する
	mCurrentPathIndex = mPath.size() > 1 ? 1 : 0;

	mHasPath = true;

	return true;
}

void NavMeshAgent::Stop()
{
	mPath.clear();
	mCurrentPathIndex = 0;
	mHasPath = false;
	mHasArrived = false;
	mMoveDirection = Vector3::Zero;
}

void NavMeshAgent::CompletePath()
{
	mPath.clear();
	mCurrentPathIndex = 0;
	mHasPath = false;
	mHasArrived = true;
}


bool NavMeshAgent::CreatePathDebugMesh(const std::vector<DirectX::SimpleMath::Vector3>& pathPoints)
{
	mHasPathDebugMesh = false;

	mPathDebugVertices.clear();
	mPathDebugLineIndices.clear();

	// 線を描くには最低2点必要
	if (pathPoints.size() < 2)
	{
		return false;
	}

	mPathDebugVertices.reserve(pathPoints.size());

	//経路座標を描画用頂点へ変換
	for (const auto& point : pathPoints)
	{
		Vertex3D vertex{};
		vertex.position = point;

		// NavMesh面との重なりを避けるため少し上げる
		vertex.position.y += 0.08f;

		// 経路は赤色で表示
		vertex.color = DirectX::SimpleMath::Color(
			1.0f,
			0.0f,
			0.0f,
			1.0f);

		mPathDebugVertices.push_back(vertex);
	}

	//隣り合う通過地点を線で結ぶ
	for (size_t i = 0; i + 1 < pathPoints.size(); ++i)
	{
		mPathDebugLineIndices.push_back(static_cast<unsigned int>(i));

		mPathDebugLineIndices.push_back(static_cast<unsigned int>(i + 1));
	}

	//GPUバッファを生成する
	mPathDebugVertexBuffer.Create(mPathDebugVertices);
	mPathDebugIndexBuffer.Create(mPathDebugLineIndices);
	if (FAILED(mDebugShader.Create("Shader/VertexShader.hlsl","Shader/DebugLinePixelShader.hlsl",InputElementType::Model)))
	{
		return false;
	}

	mHasPathDebugMesh = true;

	return true;
}
