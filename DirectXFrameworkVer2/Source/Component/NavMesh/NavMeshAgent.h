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
	Transform* mTransform = nullptr;

	std::vector<DirectX::SimpleMath::Vector3> mPath;	//FindPath()で取得した通過地点
	size_t mCurrentPathIndex = 0;						// 現在向かっている通過地点番号

	float mMoveSpeed = 3.0f;
	float mStoppingDistance = 0.1f;						//この距離以下なら到着したとみなす
	bool mHasPath = false;
	bool mHasArrived = false;                             //設定した経路の最終地点へ到着したか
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

public:
	NavMeshAgent(GameObject* owner,const int& updateOrder = 10);
	void Start() override;
	void Update(float deltaTime) override;
	void Draw(Renderer* renderer)override;
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);
	void Stop();
	void SetMoveSpeed(float moveSpeed) { mMoveSpeed = (std::max)(moveSpeed, 0.0f); }
	bool HasPath() const{return mHasPath;}
	bool HasArrived() const { return mHasArrived; }
	const DirectX::SimpleMath::Vector3& GetMoveDirection() const
	{
		return mMoveDirection;
	}
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

