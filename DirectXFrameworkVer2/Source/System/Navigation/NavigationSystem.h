#pragma once

#include "NavigationMeshSource.h"

#include <SimpleMath.h>

#include <cstddef>
#include <string>
#include <vector>

class dtNavMesh;
class dtNavMeshQuery;

struct NavigationBuildSettings
{
	float cellSize = 0.3f;
	float cellHeight = 0.2f;
	float agentHeight = 2.0f;
	float agentRadius = 0.6f;
	float agentMaxClimb = 0.9f;
	float agentMaxSlope = 45.0f;
	float regionMinSize = 8.0f;
	float regionMergeSize = 20.0f;
	float edgeMaxLength = 12.0f;
	float edgeMaxError = 1.3f;
	int verticesPerPolygon = 6;
	float detailSampleDistance = 6.0f;
	float detailSampleMaxError = 1.0f;
};

class NavigationSystem
{
public:
	static NavigationSystem& GetInstance();

	NavigationSystem(const NavigationSystem&) = delete;
	NavigationSystem& operator=(const NavigationSystem&) = delete;

	bool BuildFromObj(
		const std::string& filePath,
		const NavigationBuildSettings& settings = NavigationBuildSettings{},
		const DirectX::SimpleMath::Matrix& world = DirectX::SimpleMath::Matrix::Identity);

	bool FindPath(
		const DirectX::SimpleMath::Vector3& start,
		const DirectX::SimpleMath::Vector3& end,
		std::vector<DirectX::SimpleMath::Vector3>& outPath) const;

	void Reset();

	bool IsReady() const { return mNavMesh != nullptr && mNavQuery != nullptr; }
	const std::string& GetLastError() const { return mLastError; }
	const std::string& GetLastQueryError() const { return mLastQueryError; }
	std::size_t GetSourceVertexCount() const { return mSource.GetVertexCount(); }
	std::size_t GetSourceTriangleCount() const { return mSource.GetTriangleCount(); }
	int GetPolygonCount() const { return mPolygonCount; }

private:
	NavigationSystem() = default;
	~NavigationSystem();

	NavigationMeshSource mSource;
	dtNavMesh* mNavMesh = nullptr;
	dtNavMeshQuery* mNavQuery = nullptr;
	std::string mLastError;
	mutable std::string mLastQueryError;
	int mPolygonCount = 0;
};
