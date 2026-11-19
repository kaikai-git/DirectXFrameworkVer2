#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include <algorithm>
class Transform;
/**
 * @brief ナビメッシュで求めた経路に沿って、キャラクターを実際に移動させる
 */
class NavMeshAgent :public Component
{
	DECLARE_COMPONENT(NavMeshAgent)

	private:

	std::vector<DirectX::SimpleMath::Vector3> mPath;	//FindPath()で取得した通過地点
	size_t mCurrentPathIndex = 0;						// 現在向かっている通過地点番号

	float mMoveSpeed = 3.0f;
	float mStoppingDistance = 0.1f;						//この距離以下なら到着したとみなす
	bool mHasPath = false;
	bool mHasArrived = false;                             //設定した経路の最終地点へ到着したか
	bool mIsPaused = false;                               //経路を保ったまま移動だけを止めているか
	DirectX::SimpleMath::Vector3 mMoveDirection =
		DirectX::SimpleMath::Vector3::Zero;            //現在フレームで実際に移動した方向

	//経路探索のデバッグ用
	Shader mDebugShader;
	bool mDrawPath = true;                              ///< NavMeshの経路を描画するか
	bool mHasPathDebugMesh = false;                     ///< NavMesh経路用GPUバッファが生成済みか
	std::vector<Vertex3D> mPathDebugVertices;           ///<  経路上の座標と色
	std::vector<unsigned int> mPathDebugLineIndices;     ///<どの頂点同士を線で結ぶか
	VertexBuffer<Vertex3D> mPathDebugVertexBuffer;     ///<GPUへ送る頂点バッファ
	IndexBuffer mPathDebugIndexBuffer;                  ///<GPUへ送る線分インデックス
	bool CreatePathDebugMesh(const std::vector<DirectX::SimpleMath::Vector3>& pathPoints);      ///<経路を線分へ変換する
	void CompletePath();                                ///<経路の最終地点へ到着したときの終了処理
	/**
	 * @brief 現在地から目的地までの経路を求めて追従を始める
	 * @param destination 目的地
	 * @param allowClosestReachable 目的地へ届かない場合に、到達できる範囲で目的地の近くの地点を代わりに使うか
	 * @return 経路を設定できた場合はtrue
	 */
	bool StartPath(const DirectX::SimpleMath::Vector3& destination, bool allowClosestReachable);

public:
	NavMeshAgent(GameObject* owner,int updateOrder = 10);
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void DrawDebug(Renderer* renderer)override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::NavMesh; }
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);
	/**
	 * @brief 目的地へ届かない場合でも、到達できる範囲で目的地の近くの地点へ向かう
	 * @param destination 向かいたい座標。NavMeshの上とは限らない
	 * @return 経路を設定できた場合はtrue
	 */
	bool SetDestinationNear(const DirectX::SimpleMath::Vector3& destination);
	void Stop();
	void SetMoveSpeed(float moveSpeed) { mMoveSpeed = (std::max)(moveSpeed, 0.0f); }
	/**
	 * @brief 経路を保ったまま、移動だけを止める・再開する
	 *
	 * ドアを開けるなど、経路の途中で少し立ち止まって別の動作をするために使う。Stopと違い経路を捨てないため、再開すると続きから進む。
	 * @param isPaused 止める場合true
	 */
	void SetPaused(bool isPaused) { mIsPaused = isPaused; }
	bool IsPaused() const { return mIsPaused; }
	/** @brief 求めた経路の通過地点の一覧 @return 通過地点。経路が無い場合は空 */
	const std::vector<DirectX::SimpleMath::Vector3>& GetPath() const { return mPath; }
	/** @brief 今向かっている通過地点の番号 @return GetPathの添字 */
	size_t GetCurrentPathIndex() const { return mCurrentPathIndex; }
	bool HasPath() const{return mHasPath;}
	bool HasArrived() const { return mHasArrived; }
	const DirectX::SimpleMath::Vector3& GetMoveDirection() const
	{
		return mMoveDirection;
	}
};
