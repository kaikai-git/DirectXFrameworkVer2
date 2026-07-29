#include "NavigationSystem.h"

#include <DetourAlloc.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <Recast.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace
{
	constexpr unsigned short WalkFlag = 0x01;
	constexpr int MaxPathPolygons = 256;
	constexpr int MaxStraightPathPoints = 256;

	struct HeightfieldDeleter
	{
		void operator()(rcHeightfield* value) const { rcFreeHeightField(value); }
	};

	struct CompactHeightfieldDeleter
	{
		void operator()(rcCompactHeightfield* value) const { rcFreeCompactHeightfield(value); }
	};

	struct ContourSetDeleter
	{
		void operator()(rcContourSet* value) const { rcFreeContourSet(value); }
	};

	struct PolyMeshDeleter
	{
		void operator()(rcPolyMesh* value) const { rcFreePolyMesh(value); }
	};

	struct PolyMeshDetailDeleter
	{
		void operator()(rcPolyMeshDetail* value) const { rcFreePolyMeshDetail(value); }
	};
}

NavigationSystem& NavigationSystem::GetInstance()
{
	static NavigationSystem instance;
	return instance;
}

NavigationSystem::~NavigationSystem()
{
	Reset();
}

bool NavigationSystem::BuildFromObj(
	const std::string& filePath,
	const NavigationBuildSettings& settings,
	const DirectX::SimpleMath::Matrix& world)
{
	Reset();

	if (!mSource.LoadFromObj(filePath, world))
	{
		mLastError = mSource.GetLastError();
		return false;
	}

	const std::vector<float>& vertices = mSource.GetVertices();
	const std::vector<int>& indices = mSource.GetIndices();
	const int vertexCount = static_cast<int>(mSource.GetVertexCount());
	const int triangleCount = static_cast<int>(mSource.GetTriangleCount());

	if (vertexCount == 0 || triangleCount == 0)
	{
		mLastError = "Navigation source is empty.";
		return false;
	}

	rcContext context;
	rcConfig config{};
	config.cs = settings.cellSize;
	config.ch = settings.cellHeight;
	config.walkableSlopeAngle = settings.agentMaxSlope;
	config.walkableHeight = static_cast<int>(std::ceil(settings.agentHeight / config.ch));
	config.walkableClimb = static_cast<int>(std::floor(settings.agentMaxClimb / config.ch));
	config.walkableRadius = static_cast<int>(std::ceil(settings.agentRadius / config.cs));
	config.maxEdgeLen = static_cast<int>(settings.edgeMaxLength / config.cs);
	config.maxSimplificationError = settings.edgeMaxError;
	config.minRegionArea = static_cast<int>(rcSqr(settings.regionMinSize));
	config.mergeRegionArea = static_cast<int>(rcSqr(settings.regionMergeSize));
	config.maxVertsPerPoly = settings.verticesPerPolygon;
	config.detailSampleDist =
		settings.detailSampleDistance < 0.9f ? 0.0f : config.cs * settings.detailSampleDistance;
	config.detailSampleMaxError = config.ch * settings.detailSampleMaxError;

	rcCalcBounds(vertices.data(), vertexCount, config.bmin, config.bmax);
	rcCalcGridSize(config.bmin, config.bmax, config.cs, &config.width, &config.height);

	std::unique_ptr<rcHeightfield, HeightfieldDeleter> heightfield(rcAllocHeightfield());
	if (!heightfield ||
		!rcCreateHeightfield(
			&context,
			*heightfield,
			config.width,
			config.height,
			config.bmin,
			config.bmax,
			config.cs,
			config.ch))
	{
		mLastError = "Failed to create Recast heightfield.";
		return false;
	}

	std::vector<unsigned char> triangleAreas(static_cast<std::size_t>(triangleCount), 0);
	rcMarkWalkableTriangles(
		&context,
		config.walkableSlopeAngle,
		vertices.data(),
		vertexCount,
		indices.data(),
		triangleCount,
		triangleAreas.data());

	if (!rcRasterizeTriangles(
		&context,
		vertices.data(),
		vertexCount,
		indices.data(),
		triangleAreas.data(),
		triangleCount,
		*heightfield,
		config.walkableClimb))
	{
		mLastError = "Failed to rasterize navigation triangles.";
		return false;
	}

	rcFilterLowHangingWalkableObstacles(
		&context,
		config.walkableClimb,
		*heightfield);
	rcFilterLedgeSpans(
		&context,
		config.walkableHeight,
		config.walkableClimb,
		*heightfield);
	rcFilterWalkableLowHeightSpans(
		&context,
		config.walkableHeight,
		*heightfield);

	std::unique_ptr<rcCompactHeightfield, CompactHeightfieldDeleter> compactHeightfield(
		rcAllocCompactHeightfield());
	if (!compactHeightfield ||
		!rcBuildCompactHeightfield(
			&context,
			config.walkableHeight,
			config.walkableClimb,
			*heightfield,
			*compactHeightfield))
	{
		mLastError = "Failed to build compact heightfield.";
		return false;
	}

	if (!rcErodeWalkableArea(
		&context,
		config.walkableRadius,
		*compactHeightfield))
	{
		mLastError = "Failed to erode walkable navigation area.";
		return false;
	}

	if (!rcBuildDistanceField(&context, *compactHeightfield) ||
		!rcBuildRegions(
			&context,
			*compactHeightfield,
			0,
			config.minRegionArea,
			config.mergeRegionArea))
	{
		mLastError = "Failed to build navigation regions.";
		return false;
	}

	std::unique_ptr<rcContourSet, ContourSetDeleter> contourSet(rcAllocContourSet());
	if (!contourSet ||
		!rcBuildContours(
			&context,
			*compactHeightfield,
			config.maxSimplificationError,
			config.maxEdgeLen,
			*contourSet))
	{
		mLastError = "Failed to build navigation contours.";
		return false;
	}

	std::unique_ptr<rcPolyMesh, PolyMeshDeleter> polyMesh(rcAllocPolyMesh());
	if (!polyMesh ||
		!rcBuildPolyMesh(
			&context,
			*contourSet,
			config.maxVertsPerPoly,
			*polyMesh))
	{
		mLastError = "Failed to build navigation polygon mesh.";
		return false;
	}

	if (polyMesh->npolys == 0)
	{
		mLastError = "Recast produced no walkable polygons.";
		return false;
	}

	std::unique_ptr<rcPolyMeshDetail, PolyMeshDetailDeleter> detailMesh(
		rcAllocPolyMeshDetail());
	if (!detailMesh ||
		!rcBuildPolyMeshDetail(
			&context,
			*polyMesh,
			*compactHeightfield,
			config.detailSampleDist,
			config.detailSampleMaxError,
			*detailMesh))
	{
		mLastError = "Failed to build navigation detail mesh.";
		return false;
	}

	for (int polygonIndex = 0; polygonIndex < polyMesh->npolys; ++polygonIndex)
	{
		if (polyMesh->areas[polygonIndex] == RC_WALKABLE_AREA)
		{
			polyMesh->areas[polygonIndex] = 0;
		}
		polyMesh->flags[polygonIndex] = WalkFlag;
	}

	dtNavMeshCreateParams params{};
	params.verts = polyMesh->verts;
	params.vertCount = polyMesh->nverts;
	params.polys = polyMesh->polys;
	params.polyAreas = polyMesh->areas;
	params.polyFlags = polyMesh->flags;
	params.polyCount = polyMesh->npolys;
	params.nvp = polyMesh->nvp;
	params.detailMeshes = detailMesh->meshes;
	params.detailVerts = detailMesh->verts;
	params.detailVertsCount = detailMesh->nverts;
	params.detailTris = detailMesh->tris;
	params.detailTriCount = detailMesh->ntris;
	params.walkableHeight = settings.agentHeight;
	params.walkableRadius = settings.agentRadius;
	params.walkableClimb = settings.agentMaxClimb;
	rcVcopy(params.bmin, polyMesh->bmin);
	rcVcopy(params.bmax, polyMesh->bmax);
	params.cs = config.cs;
	params.ch = config.ch;
	params.buildBvTree = true;

	unsigned char* navData = nullptr;
	int navDataSize = 0;
	if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
	{
		mLastError = "Failed to create Detour navigation data.";
		return false;
	}

	mNavMesh = dtAllocNavMesh();
	if (mNavMesh == nullptr)
	{
		dtFree(navData);
		mLastError = "Failed to allocate Detour navmesh.";
		return false;
	}

	dtStatus status = mNavMesh->init(navData, navDataSize, DT_TILE_FREE_DATA);
	if (dtStatusFailed(status))
	{
		dtFree(navData);
		dtFreeNavMesh(mNavMesh);
		mNavMesh = nullptr;
		mLastError = "Failed to initialize Detour navmesh.";
		return false;
	}

	mNavQuery = dtAllocNavMeshQuery();
	if (mNavQuery == nullptr)
	{
		Reset();
		mLastError = "Failed to allocate Detour navmesh query.";
		return false;
	}

	status = mNavQuery->init(mNavMesh, 2048);
	if (dtStatusFailed(status))
	{
		Reset();
		mLastError = "Failed to initialize Detour navmesh query.";
		return false;
	}

	mPolygonCount = polyMesh->npolys;
	return true;
}

bool NavigationSystem::FindPath(
	const DirectX::SimpleMath::Vector3& start,
	const DirectX::SimpleMath::Vector3& end,
	std::vector<DirectX::SimpleMath::Vector3>& outPath) const
{
	outPath.clear();
	if (!IsReady())
	{
		mLastQueryError = "Navigation system is not ready.";
		return false;
	}

	const float startPosition[3] = { start.x, start.y, start.z };
	const float endPosition[3] = { end.x, end.y, end.z };
	const float searchExtents[3] = { 20.0f, 30.0f, 20.0f };

	dtQueryFilter filter;
	filter.setIncludeFlags(WalkFlag);
	filter.setExcludeFlags(0);

	dtPolyRef startRef = 0;
	dtPolyRef endRef = 0;
	float nearestStart[3]{};
	float nearestEnd[3]{};

	if (dtStatusFailed(mNavQuery->findNearestPoly(
			startPosition,
			searchExtents,
			&filter,
			&startRef,
			nearestStart)) ||
		startRef == 0)
	{
		mLastQueryError = "No navigation polygon found near the path start.";
		return false;
	}

	if (dtStatusFailed(mNavQuery->findNearestPoly(
			endPosition,
			searchExtents,
			&filter,
			&endRef,
			nearestEnd)) ||
		endRef == 0)
	{
		mLastQueryError = "No navigation polygon found near the path destination.";
		return false;
	}

	dtPolyRef polygonPath[MaxPathPolygons]{};
	int polygonPathCount = 0;
	if (dtStatusFailed(mNavQuery->findPath(
			startRef,
			endRef,
			nearestStart,
			nearestEnd,
			&filter,
			polygonPath,
			&polygonPathCount,
			MaxPathPolygons)) ||
		polygonPathCount == 0)
	{
		mLastQueryError = "Detour could not find a connected polygon path.";
		return false;
	}

	float straightPathEnd[3] = { nearestEnd[0], nearestEnd[1], nearestEnd[2] };
	if (polygonPath[polygonPathCount - 1] != endRef)
	{
		if (dtStatusFailed(mNavQuery->closestPointOnPoly(
				polygonPath[polygonPathCount - 1],
				nearestEnd,
				straightPathEnd,
				nullptr)))
		{
			mLastQueryError = "Could not clamp a partial path to its final polygon.";
			return false;
		}
	}

	float straightPath[MaxStraightPathPoints * 3]{};
	unsigned char straightPathFlags[MaxStraightPathPoints]{};
	dtPolyRef straightPathRefs[MaxStraightPathPoints]{};
	int straightPathCount = 0;
	if (dtStatusFailed(mNavQuery->findStraightPath(
			nearestStart,
			straightPathEnd,
			polygonPath,
			polygonPathCount,
			straightPath,
			straightPathFlags,
			straightPathRefs,
			&straightPathCount,
			MaxStraightPathPoints)) ||
		straightPathCount == 0)
	{
		mLastQueryError = "Detour could not create a straight path.";
		return false;
	}

	outPath.reserve(static_cast<std::size_t>(straightPathCount));
	for (int pointIndex = 0; pointIndex < straightPathCount; ++pointIndex)
	{
		const int positionIndex = pointIndex * 3;
		outPath.emplace_back(
			straightPath[positionIndex],
			straightPath[positionIndex + 1],
			straightPath[positionIndex + 2]);
	}

	mLastQueryError.clear();
	return true;
}

void NavigationSystem::Reset()
{
	if (mNavQuery != nullptr)
	{
		dtFreeNavMeshQuery(mNavQuery);
		mNavQuery = nullptr;
	}
	if (mNavMesh != nullptr)
	{
		dtFreeNavMesh(mNavMesh);
		mNavMesh = nullptr;
	}

	mSource.Clear();
	mLastError.clear();
	mLastQueryError.clear();
	mPolygonCount = 0;
}
