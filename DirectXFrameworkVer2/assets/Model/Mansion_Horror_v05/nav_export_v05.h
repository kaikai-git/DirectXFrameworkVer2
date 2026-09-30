#include <DetourAlloc.h>
#include <cstring>

/**
 * @brief 検証済みタイルをテストシーンのワールド座標へ変換して保存し、再読込を確認する
 * @param nav メートル単位で生成したナビメッシュ
 * @param path 新版の保存先
 */
void exportSceneNav(const dtNavMesh* nav, const char* path)
{
    struct Header { int magic, version, count; dtNavMeshParams params; };
    struct TileHeader { dtTileRef ref; int size; };
    constexpr float scale = 10.0f;
    const float offset[3] = { 0.0f, -5.0f, 1.2000000476837158f };
    Header header{0x4D534554, 1, 1, *nav->getParams()};
    // ステージのTransformと同じ単位へ変換し、NavMeshだけが旧サイズで残るのを防ぐ。
    for (int axis=0; axis<3; ++axis) header.params.orig[axis]=header.params.orig[axis]*scale+offset[axis];
    header.params.tileWidth*=scale; header.params.tileHeight*=scale;
    const dtMeshTile* source=nav->getTile(0);
    check(source && source->header,"export source tile");
    unsigned char* copy=static_cast<unsigned char*>(dtAlloc(source->dataSize,DT_ALLOC_PERM));
    check(copy!=nullptr,"export allocation");
    std::memcpy(copy,source->data,source->dataSize);
    auto converted=dtAllocNavMesh();
    check(dtStatusSucceed(converted->init(copy,source->dataSize,DT_TILE_FREE_DATA)),"export conversion init");
    const dtMeshTile* tile=static_cast<const dtNavMesh*>(converted)->getTile(0);
    for(int i=0;i<tile->header->vertCount;++i)
        for(int axis=0;axis<3;++axis)tile->verts[i*3+axis]=tile->verts[i*3+axis]*scale+offset[axis];
    for(int i=0;i<tile->header->detailVertCount;++i)
        for(int axis=0;axis<3;++axis)tile->detailVerts[i*3+axis]=tile->detailVerts[i*3+axis]*scale+offset[axis];
    for(int axis=0;axis<3;++axis){tile->header->bmin[axis]=tile->header->bmin[axis]*scale+offset[axis];tile->header->bmax[axis]=tile->header->bmax[axis]*scale+offset[axis];}
    // BV木の整数座標は維持し、逆変換係数だけを更新すると同じ領域を参照できる。
    tile->header->bvQuantFactor/=scale;
    tile->header->walkableHeight*=scale;tile->header->walkableRadius*=scale;tile->header->walkableClimb*=scale;
    check(tile->header->offMeshConCount==0,"off-mesh conversion requires explicit connection mapping");
    TileHeader tileHeader{nav->getTileRef(source),tile->dataSize};
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(&header),sizeof(header));
    out.write(reinterpret_cast<const char*>(&tileHeader),sizeof(tileHeader));
    out.write(reinterpret_cast<const char*>(tile->data),tile->dataSize);
    check(out.good(),"nav file write");out.close();dtFreeNavMesh(converted);

    // エンジンと同じ形式で再読込し、座標変換後の入口を検索できることまで確認する。
    std::ifstream in(path,std::ios::binary);Header h{};TileHeader th{};
    in.read(reinterpret_cast<char*>(&h),sizeof(h));in.read(reinterpret_cast<char*>(&th),sizeof(th));
    auto loaded=dtAllocNavMesh();check(dtStatusSucceed(loaded->init(&h.params)),"nav reload init");
    auto bytes=static_cast<unsigned char*>(dtAlloc(th.size,DT_ALLOC_PERM));
    in.read(reinterpret_cast<char*>(bytes),th.size);check(in.good(),"nav reload bytes");
    check(dtStatusSucceed(loaded->addTile(bytes,th.size,DT_TILE_FREE_DATA,th.ref,nullptr)),"nav reload add tile");
    auto query=dtAllocNavMeshQuery();query->init(loaded,4096);dtQueryFilter filter;
    float point[3]={0,-4,8.8923f},extent[3]={2.5f,2.0f,2.5f},nearest[3];dtPolyRef ref=0;
    query->findNearestPoly(point,extent,&filter,&ref,nearest);check(ref!=0,"world-space spawn on reloaded nav");
    dtFreeNavMeshQuery(query);dtFreeNavMesh(loaded);
    std::cout<<"SCENE_NAV_EXPORT_AND_RELOAD_PASS "<<path<<"\n";
}
