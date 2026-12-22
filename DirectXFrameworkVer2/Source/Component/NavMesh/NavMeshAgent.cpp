#include "NavMeshAgent.h"
#include "System/GameLoop/GameTime.h"
#include "Physics/MathUtility.h"
#include <iostream>
#include "Transform.h"
#include "GameObject.h"
#include "NavigationSystem.h"

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
NavMeshAgent::NavMeshAgent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("MoveSpeed", "移動速度", mMoveSpeed, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("StoppingDistance", "停止距離", mStoppingDistance, 0.1f, 0.1f, 10.0f);
	RegisterBoolProperty("DrawPath", "経路描画", mDrawPath);
	RegisterFloatProperty("PathLineWidth", "経路線の太さ (px)", mPathLineWidth, 0.1f, 1.0f, 20.0f);

}

void NavMeshAgent::StartRuntime()
{
}

/**
 * @brief 通行制限が変わった場合は未完了の経路を更新してから追従する
 */
void NavMeshAgent::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	mMoveDirection = Vector3::Zero;

	// 前回の経路が見つからなかった場合も、障害物が壊れて新たにつながった可能性があるため再探索する。
	if (mDestination && !mHasArrived && mPathRevision != NavigationSystem::GetInstance().GetPathRevision())
	{
		Repath();
	}

	if (!mTransform ||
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
 * Scene Passで描画するとデバッグ表示の切り替えが効かず、ポストプロセスもかかってしまうため、
 * 他のNavMesh表示と同じDebug Passで描画する。
 * 1ピクセルの線では遠くの経路が見えにくいため、画面上でmPathLineWidthピクセルの太さに広げて描く。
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

		// ピクセル幅をクリップ空間の大きさへ換算するにはビューポートの大きさが要るため、
		// ビューポートが無く換算できない場合は描かない。
		if (mDebugShader.SetGPU(mPathLineWidth))
		{
			mPathDebugVertexBuffer.SetGPU();
			mPathDebugIndexBuffer.SetGPU();

			deviceContext->DrawIndexed(static_cast<UINT>(mPathDebugLineIndices.size()), 0, 0);
		}

		// ジオメトリシェーダーを残すと、Shaderクラスを通さずにシェーダーを設定する後続の描画で三角形が描かれなくなるため外しておく。
		ThickLineShader::Unbind();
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
	// 到達可能な代替点を選んだ場合や探索に失敗した場合も、引き直す先は最初に指定された地点にする。
	mDestination = destination;
	mAllowsClosestReachable = allowClosestReachable;
	const NavigationSystem& navigationSystem = NavigationSystem::GetInstance();
	mPathRevision = navigationSystem.GetPathRevision();
	mPath.clear();
	mCurrentPathIndex = 0;
	mHasPath = false;
	mHasArrived = false;
	mHasPathDebugMesh = false;

	if (!mTransform)
	{
		return false;
	}

	const Vector3 startPosition =mTransform->GetWorldPosition();

	//目的地があればその経路をmPathに入れる
	const bool found = allowClosestReachable
		? navigationSystem.FindPathToClosestReachablePoint(startPosition, destination, mPath)
		: navigationSystem.FindPath(startPosition, destination, mPath);
	if (found)
	{
		// 経路線は目的地を決めるたびにGPUバッファを作り直すため、敵が行き先を選び直すほど負荷になる。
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

	//for (const DirectX::SimpleMath::Vector3& point : mPath)
	//{
	//	std::cout << point.x << ", " << point.y << ", " << point.z << std::endl;
	//}

 //  // 0番は現在地点に近いため、
 //  // 2点以上ある場合は1番目から追従する
	mCurrentPathIndex = mPath.size() > 1 ? 1 : 0;

	mHasPath = true;

	return true;
}

bool NavMeshAgent::Repath()
{
	if (!mDestination)
	{
		return false;
	}
	const Vector3 destination = *mDestination;
	return StartPath(destination, mAllowsClosestReachable);
}

/** @brief 経路と再探索用の目的地を破棄し、通行制限が変わっても移動を再開しないようにする */
void NavMeshAgent::Stop()
{
	mDestination.reset();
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
	for (const DirectX::SimpleMath::Vector3& point : pathPoints)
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
	// シェーダーは経路が変わっても同じものを使えるため、最初の1回だけ作る。
	// 経路を引き直すたびに作ると、太さを渡す定数バッファまで毎回作り直すことになる。
	if (!mDebugShader.IsValid() && FAILED(mDebugShader.Create()))
	{
		return false;
	}

	mHasPathDebugMesh = true;

	return true;
}
