#pragma once
#include "NavigationBuildSource.h"
#include <vector>
#include "NavigationBuildSetting.h"
/**
 * @brief NavMeshの生成と経路探索を行う
 */
class NavigationSystem
{

private:
	NavigationSystem() = default;

public:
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

	NavigationSystem(const NavigationSystem&) = delete;					///<コピーコンストラクタ削除
	NavigationSystem& operator = (const NavigationSystem&) = delete;	///<コピー代入演算子削除

};

