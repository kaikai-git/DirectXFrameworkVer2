#include "Recast.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "Test.h"

void Test::TestRecastIntegration()
{
    // Recastのコンテキスト生成
    rcContext context;

    // DetourのNavMeshを確保
    dtNavMesh* navMesh = dtAllocNavMesh();
    if (!navMesh)
    {
        return;
    }

    // Detourの問い合わせオブジェクトを確保
    dtNavMeshQuery* navMeshQuery =
        dtAllocNavMeshQuery();

    if (!navMeshQuery)
    {
        dtFreeNavMesh(navMesh);
        return;
    }

    dtFreeNavMeshQuery(navMeshQuery);
    dtFreeNavMesh(navMesh);
}
