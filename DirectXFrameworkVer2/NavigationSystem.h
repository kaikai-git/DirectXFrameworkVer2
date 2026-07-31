#pragma once
#include "NavigationBuildSource.h"
#include <vector>
#include "NavigationBuildSetting.h"
#include "DetourNavMesh.h"

class dtNavMesh;
class dtNavMeshQuery;
/**
 * @brief NavMeshの生成と経路探索を行う
 */
class NavigationSystem
{

private:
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

	bool FindNearestPoint(
		const DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& outNearestPosition,
		dtPolyRef& outPolyRef	//dtPolyRef : Detour内のNavMeshポリゴンを識別するID
	) const;
	NavigationSystem(const NavigationSystem&) = delete;					///<コピーコンストラクタ削除
	NavigationSystem& operator = (const NavigationSystem&) = delete;	///<コピー代入演算子削除

};

