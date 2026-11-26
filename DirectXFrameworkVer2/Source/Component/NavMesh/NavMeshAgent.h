#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "ThickLineShader.h"
#include "VertexBuffer.h"
#include <algorithm>
#include <optional>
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
	std::optional<DirectX::SimpleMath::Vector3> mDestination;
	bool mAllowsClosestReachable = false;
	unsigned int mPathRevision = 0;
	DirectX::SimpleMath::Vector3 mMoveDirection =
		DirectX::SimpleMath::Vector3::Zero;            //現在フレームで実際に移動した方向

	//経路探索のデバッグ用
	ThickLineShader mDebugShader;                       ///< 経路線を画面上で指定したピクセル幅に広げて描くシェーダー
	bool mDrawPath = true;                              ///< NavMeshの経路を描画するか
	float mPathLineWidth = 4.0f;                        ///< 経路線の太さ（ピクセル）。グリッドやNavMeshの線と重なっても見分けられるよう、それらより太くする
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
	/**
	 * @brief 障害物の破壊などで通路が変わった後、現在地から最後に指定した目的地へ経路を引き直す
	 * @return 目的地が残っており、新しい経路を取得できた場合はtrue
	 */
	bool Repath();
	void Stop();
	void SetMoveSpeed(float moveSpeed) { mMoveSpeed = (std::max)(moveSpeed, 0.0f); }
	bool HasPath() const{return mHasPath;}
	bool HasArrived() const { return mHasArrived; }
	const DirectX::SimpleMath::Vector3& GetMoveDirection() const
	{
		return mMoveDirection;
	}
};
