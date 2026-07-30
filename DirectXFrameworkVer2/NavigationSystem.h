#pragma once
#include "NavigationBuildSource.h"
#include <vector>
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

	NavigationSystem(const NavigationSystem&) = delete;					///<コピーコンストラクタ削除
	NavigationSystem& operator = (const NavigationSystem&) = delete;	///<コピー代入演算子削除

};

