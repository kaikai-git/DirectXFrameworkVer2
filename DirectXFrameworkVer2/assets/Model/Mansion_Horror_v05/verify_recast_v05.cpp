#include <Recast.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <iostream>
#include <cmath>
#include <stdexcept>

/** @brief 検証失敗を例外として報告する。 */
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
#include "nav_export_v05.h"

/**
 * @brief 書き出した当たり判定から姿勢別のNavMeshを生成し、指定地点への到達を検証する。
 * @param argc 引数数
 * @param argv OBJ、検証地点ファイル、standingまたはcrouching、任意の新版保存先を指定する
 * @return 全地点が期待どおりなら0、経路不一致なら2、生成失敗なら1
 */
int main(int argc,char**argv){try{
    check(argc==4 || argc==5,"Expected OBJ, targets, standing|crouching");
    bool crouch=std::string(argv[3])=="crouching";
    float height=crouch?.95f:1.8f,radius=crouch?.28f:.35f,climb=.20f;
    std::ifstream in(argv[1]);check(bool(in),"OBJ open failed");
    std::vector<float> vertices;std::vector<int> triangles;std::vector<bool> ductFaces;std::string line,objectName;
    while(std::getline(in,line)){
        std::istringstream ss(line);std::string tag;ss>>tag;
        if(tag=="o")ss>>objectName;
        // エンジンのAssimp左手系変換と一致させ、同じ座標と面の向きで検証する。
        if(tag=="v"){float x,y,z;ss>>x>>y>>z;vertices.insert(vertices.end(),{x,y,-z});}
        if(tag=="f"){std::string a,b,c;ss>>a>>b>>c;triangles.insert(triangles.end(),{std::stoi(c)-1,std::stoi(b)-1,std::stoi(a)-1});ductFaces.push_back(objectName.find("COL_Duct_")==0&&objectName.find("_Floor")!=std::string::npos);}
    }
    rcContext ctx;rcConfig c{};c.cs=crouch?.05f:.1f;c.ch=.05f;c.walkableSlopeAngle=45;
    // 必要な頭上空間と半径を切り上げ、ボクセル化で実際より狭い場所を許可しない。
    c.walkableHeight=int(std::ceil(height/c.ch));c.walkableRadius=int(std::ceil(radius/c.cs));c.walkableClimb=int(std::floor(climb/c.ch));
    c.maxEdgeLen=int(12/c.cs);c.maxSimplificationError=1.1f;c.minRegionArea=64;c.mergeRegionArea=400;c.maxVertsPerPoly=6;c.detailSampleDist=.3f;c.detailSampleMaxError=.05f;
    rcCalcBounds(vertices.data(),int(vertices.size()/3),c.bmin,c.bmax);rcCalcGridSize(c.bmin,c.bmax,c.cs,&c.width,&c.height);
    auto hf=rcAllocHeightfield();check(rcCreateHeightfield(&ctx,*hf,c.width,c.height,c.bmin,c.bmax,c.cs,c.ch),"heightfield");
    std::vector<unsigned char> areas(triangles.size()/3,RC_NULL_AREA);
    rcMarkWalkableTriangles(&ctx,45,vertices.data(),int(vertices.size()/3),triangles.data(),int(triangles.size()/3),areas.data());
    // ダクト面を区別し、通常の廊下へ迂回した経路が通り抜け試験を通過しないようにする。
    for(size_t i=0;i<areas.size();++i)if(areas[i]!=RC_NULL_AREA)areas[i]=ductFaces[i]?2:1;
    check(rcRasterizeTriangles(&ctx,vertices.data(),int(vertices.size()/3),triangles.data(),areas.data(),int(triangles.size()/3),*hf,c.walkableClimb),"rasterize");
    rcFilterLowHangingWalkableObstacles(&ctx,c.walkableClimb,*hf);rcFilterLedgeSpans(&ctx,c.walkableHeight,c.walkableClimb,*hf);rcFilterWalkableLowHeightSpans(&ctx,c.walkableHeight,*hf);
    auto chf=rcAllocCompactHeightfield();check(rcBuildCompactHeightfield(&ctx,c.walkableHeight,c.walkableClimb,*hf,*chf),"compact");rcFreeHeightField(hf);
    check(rcErodeWalkableArea(&ctx,c.walkableRadius,*chf),"erode");check(rcBuildDistanceField(&ctx,*chf),"distance");check(rcBuildRegions(&ctx,*chf,0,c.minRegionArea,c.mergeRegionArea),"regions");
    auto contours=rcAllocContourSet();check(rcBuildContours(&ctx,*chf,c.maxSimplificationError,c.maxEdgeLen,*contours),"contours");
    auto mesh=rcAllocPolyMesh();check(rcBuildPolyMesh(&ctx,*contours,6,*mesh),"polymesh");
    auto detail=rcAllocPolyMeshDetail();check(rcBuildPolyMeshDetail(&ctx,*mesh,*chf,c.detailSampleDist,c.detailSampleMaxError,*detail),"detail");
    // 通常移動では両方の面を許可し、ダクト専用試験ではフラグ2だけを許可する。
    for(int i=0;i<mesh->npolys;++i)mesh->flags[i]=mesh->areas[i]==2?2:1;
    dtNavMeshCreateParams p{};p.verts=mesh->verts;p.vertCount=mesh->nverts;p.polys=mesh->polys;p.polyAreas=mesh->areas;p.polyFlags=mesh->flags;p.polyCount=mesh->npolys;p.nvp=mesh->nvp;
    p.detailMeshes=detail->meshes;p.detailVerts=detail->verts;p.detailVertsCount=detail->nverts;p.detailTris=detail->tris;p.detailTriCount=detail->ntris;
    p.walkableHeight=height;p.walkableRadius=radius;p.walkableClimb=climb;p.cs=c.cs;p.ch=c.ch;p.buildBvTree=true;rcVcopy(p.bmin,mesh->bmin);rcVcopy(p.bmax,mesh->bmax);
    unsigned char*data=nullptr;int size=0;check(dtCreateNavMeshData(&p,&data,&size),"Detour data");
    auto nav=dtAllocNavMesh();check(dtStatusSucceed(nav->init(data,size,DT_TILE_FREE_DATA)),"Detour init");
    auto q=dtAllocNavMeshQuery();check(dtStatusSucceed(q->init(nav,16384)),"query init");dtQueryFilter filter;
    float spawn[]={0,.10f,.76923f},ext[]={.25f,.20f,.25f},nearestStart[3];dtPolyRef start=0;
    q->findNearestPoly(spawn,ext,&filter,&start,nearestStart);check(start!=0,"spawn nearest");
    std::ifstream targets(argv[2]);check(bool(targets),"targets open");bool all=true;int count=0;
    std::cout<<"Mode "<<argv[3]<<"; grid "<<c.width<<" x "<<c.height<<"; polygons "<<mesh->npolys<<"\n";
    while(std::getline(targets,line)){
        if(line.empty())continue;
        std::istringstream ss(line);std::string name;float end[3];int expected;ss>>name>>end[0]>>end[1]>>end[2]>>expected;
        if(name=="ROUTE"){
            float from[]={end[0],end[1],end[2]};ss>>end[0]>>end[1]>>end[2];
            dtQueryFilter onlyDuct;onlyDuct.setIncludeFlags(2);dtPolyRef a=0,b=0;float na[3],nb[3];
            q->findNearestPoly(from,ext,&onlyDuct,&a,na);q->findNearestPoly(end,ext,&onlyDuct,&b,nb);
            dtPolyRef route[8192];int n=0;
            // ダクトの両端が同じ通行領域につながり、全区間を移動できるかを確認する。
            bool ok=a&&b&&dtStatusSucceed(q->findPath(a,b,na,nb,&onlyDuct,route,&n,8192))&&n>0&&route[n-1]==b;
            all&=ok;++count;std::cout<<"DUCT_THROUGH_ROUTE: "<<(ok?"PASS":"FAIL")<<" path="<<n<<" from="<<a<<" to="<<b<<"\n";continue;
        }
        dtPolyRef ref=0;float nearest[3];q->findNearestPoly(end,ext,&filter,&ref,nearest);
        dtPolyRef path[8192];int n=0;
        // Detourの部分経路を成功と誤認しないよう、最後のポリゴンが目的地かを確認する。
        bool reachable=ref&&dtStatusSucceed(q->findPath(start,ref,nearestStart,nearest,&filter,path,&n,8192))&&n>0&&path[n-1]==ref;
        bool ok=expected?reachable:ref==0;all&=ok;++count;
        std::cout<<name<<": "<<(ok?"PASS":"FAIL")<<" expected="<<expected<<" nearest="<<ref<<" reachable="<<reachable<<" path="<<n<<"\n";
    }
    if(all && argc==5) exportSceneNav(nav,argv[4]);
    dtFreeNavMeshQuery(q);dtFreeNavMesh(nav);rcFreePolyMeshDetail(detail);rcFreePolyMesh(mesh);rcFreeContourSet(contours);rcFreeCompactHeightfield(chf);
    std::cout<<"ALL_EXPECTATIONS_MET="<<(all?"true":"false")<<" targets="<<count<<"\n";return all?0:2;
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
