#pragma once
#include "NavigationBuildSource.h"
#include <vector>
#include "NavigationBuildSetting.h"
#include "DetourNavMesh.h"
#include <string>
class dtNavMesh;
class dtNavMeshQuery;
/**
 * @brief NavMeshの生成と経路探索を行う
 */
class NavigationSystem
{

private:

	static constexpr int MAX_QUERY_NODES = 2048;	// 経路を探す途中で調査・記録できる量
	static constexpr unsigned short NAV_FLAG_WALK = 0x01; //歩いて通行可能であることを表す 検索フィルタ
	static constexpr unsigned char NAV_AREA_GROUND = 0;        //通常の地面を表すAreaID


	NavigationSystem() = default;

	dtNavMeshQuery* mNavMeshQuery = nullptr;	///<dtNavMeshに保存されているナビメッシュを使って、経路探索や位置検索を行うクラス
	dtNavMesh* mNavMesh = nullptr;	///<Detourが経路探索に使用する実行時の完成したナビメッシュデータ
									///<Recastナビメッシュを生成する　Detour生成されたナビメッシュ上で経路探索する
public:
	~NavigationSystem();
	void Clear();

	bool IsReady()const
	{
		return mNavMesh != nullptr && mNavMeshQuery != nullptr;
	}
	static NavigationSystem& GetInstance()
	{
		static NavigationSystem instance;
		return instance;
	}

	bool CollectGeometry
	(
		const std::vector<NavigationBuildSource>& sources,
		std::vector<float>& outVertices,
		std::vector<int>& outIndices
	);

	bool Build
	(
		const std::vector<float>& vertices,
		const std::vector<int>& indices,
		const NavigationBuildSetting& settings
	);

	bool CollectNavMeshDebugGeometry(std::vector<float>& outVertices, std::vector<unsigned int>& outLineIndices, std::vector<unsigned int>& outTriangleIndices) const;

	bool FindNearestPoint(	///< 指定した座標に最も近いナビメッシュ上の地点と、その地点が属するポリゴンを探す
		const DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& outNearestPosition,
		dtPolyRef& outPolyRef	//dtPolyRef : Detour内のNavMeshポリゴンを識別するID
	) const;

	bool FindPolygonPath(	///<開始ポリゴンから目的ポリゴンまでのポリゴン経路を取得
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		std::vector<dtPolyRef>& outPolygonPath,
		DirectX::SimpleMath::Vector3& outNearestStart,
		DirectX::SimpleMath::Vector3& outNearestEnd
	) const;

	bool FindPath(
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		std::vector<DirectX::SimpleMath::Vector3>& outPath
	) const;

	bool FindRandomPointAround(
		const DirectX::SimpleMath::Vector3& centerPosition,
		float radius,
		DirectX::SimpleMath::Vector3& outRandomPosition
	) const;

	bool SaveNavMesh(const std::string& filePath) const;
	bool LoadNavMesh(const std::string& filePath);


	NavigationSystem(const NavigationSystem&) = delete;					///<コピーコンストラクタ削除
	NavigationSystem& operator = (const NavigationSystem&) = delete;	///<コピー代入演算子削除

};

