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
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(int argc,char**argv){try{
 check(argc==2,"Expected collision OBJ path");
 std::ifstream in(argv[1]);check(bool(in),"OBJ open failed");std::string line;std::vector<float> v;std::vector<int> t;
 while(std::getline(in,line)){std::istringstream s(line);std::string tag;s>>tag;
  if(tag=="v"){float x,y,z;s>>x>>y>>z;v.insert(v.end(),{x,y,-z});}
  if(tag=="f"){std::string a,b,c;s>>a>>b>>c;t.insert(t.end(),{std::stoi(c)-1,std::stoi(b)-1,std::stoi(a)-1});}}
 // Reflect Z and reverse winding exactly as aiProcess_ConvertToLeftHanded.
 rcContext ctx;rcConfig c{};c.cs=.1f;c.ch=.1f;c.walkableSlopeAngle=45;c.walkableHeight=18;c.walkableClimb=2;c.walkableRadius=4;
 c.maxEdgeLen=120;c.maxSimplificationError=1.3f;c.minRegionArea=64;c.mergeRegionArea=400;c.maxVertsPerPoly=6;c.detailSampleDist=.6f;c.detailSampleMaxError=.1f;
 rcCalcBounds(v.data(),int(v.size()/3),c.bmin,c.bmax);rcCalcGridSize(c.bmin,c.bmax,c.cs,&c.width,&c.height);
 auto hf=rcAllocHeightfield();check(rcCreateHeightfield(&ctx,*hf,c.width,c.height,c.bmin,c.bmax,c.cs,c.ch),"create heightfield");
 std::vector<unsigned char> areas(t.size()/3,RC_NULL_AREA);rcMarkWalkableTriangles(&ctx,45,v.data(),int(v.size()/3),t.data(),int(t.size()/3),areas.data());
 check(rcRasterizeTriangles(&ctx,v.data(),int(v.size()/3),t.data(),areas.data(),int(t.size()/3),*hf,c.walkableClimb),"rasterize");
 rcFilterLowHangingWalkableObstacles(&ctx,c.walkableClimb,*hf);rcFilterLedgeSpans(&ctx,c.walkableHeight,c.walkableClimb,*hf);rcFilterWalkableLowHeightSpans(&ctx,c.walkableHeight,*hf);
 auto chf=rcAllocCompactHeightfield();check(rcBuildCompactHeightfield(&ctx,c.walkableHeight,c.walkableClimb,*hf,*chf),"compact");rcFreeHeightField(hf);
 check(rcErodeWalkableArea(&ctx,c.walkableRadius,*chf),"erode");check(rcBuildDistanceField(&ctx,*chf),"distance");check(rcBuildRegions(&ctx,*chf,0,c.minRegionArea,c.mergeRegionArea),"regions");
 auto contours=rcAllocContourSet();check(rcBuildContours(&ctx,*chf,c.maxSimplificationError,c.maxEdgeLen,*contours),"contours");
 auto mesh=rcAllocPolyMesh();check(rcBuildPolyMesh(&ctx,*contours,6,*mesh),"poly mesh");
 auto detail=rcAllocPolyMeshDetail();check(rcBuildPolyMeshDetail(&ctx,*mesh,*chf,c.detailSampleDist,c.detailSampleMaxError,*detail),"detail");
 for(int i=0;i<mesh->npolys;++i){mesh->areas[i]=0;mesh->flags[i]=1;}
 dtNavMeshCreateParams p{};p.verts=mesh->verts;p.vertCount=mesh->nverts;p.polys=mesh->polys;p.polyAreas=mesh->areas;p.polyFlags=mesh->flags;p.polyCount=mesh->npolys;p.nvp=mesh->nvp;
 p.detailMeshes=detail->meshes;p.detailVerts=detail->verts;p.detailVertsCount=detail->nverts;p.detailTris=detail->tris;p.detailTriCount=detail->ntris;
 p.walkableHeight=1.8f;p.walkableRadius=.35f;p.walkableClimb=.2f;p.cs=c.cs;p.ch=c.ch;p.buildBvTree=true;rcVcopy(p.bmin,mesh->bmin);rcVcopy(p.bmax,mesh->bmax);
 unsigned char* data=nullptr;int size=0;check(dtCreateNavMeshData(&p,&data,&size),"Detour data");
 auto nav=dtAllocNavMesh();check(dtStatusSucceed(nav->init(data,size,DT_TILE_FREE_DATA)),"Detour init");auto q=dtAllocNavMeshQuery();check(dtStatusSucceed(q->init(nav,8192)),"query init");
 float spawn[]={0,.1f,25.f/39};float ext[]={.65f,.4f,.65f};dtQueryFilter filter;dtPolyRef start=0;float nearstart[3];q->findNearestPoly(spawn,ext,&filter,&start,nearstart);check(start!=0,"spawn nearest");
 struct Target{const char*name;float x,y;};Target targets[]={
 {"EntranceHall",710,865},{"LongHall",820,682},{"Living",392,570},{"Study",270,415},{"WestPassage",448,380},
 {"Dining",617,390},{"Kitchen",830,433},{"NorthHall",735,303},{"Bedroom",420,225},{"BedroomCloset",585,235},
 {"Bathroom",735,203},{"Laundry",930,205},{"BackEntrance",1130,162},{"Storage",1260,293},{"EastPassage",1112,419},
 {"BreakerRoom",1220,455},{"Toilet",1210,605},{"ToiletCloset",1340,635},{"RearExterior",1260,170}};
 bool all=true;std::cout<<"Recast grid "<<c.width<<" x "<<c.height<<"; polygons "<<mesh->npolys<<"; detail triangles "<<detail->ntris<<"\n";
 for(auto a:targets){float end[]={(a.x-710)/39,.1f,(920-a.y)/39};dtPolyRef ref=0;float nearest[3];q->findNearestPoly(end,ext,&filter,&ref,nearest);dtPolyRef path[4096];int n=0;
  bool ok=ref&&dtStatusSucceed(q->findPath(start,ref,nearstart,nearest,&filter,path,&n,4096))&&n>0&&path[n-1]==ref;
  std::cout<<a.name<<": "<<(ok?"PASS":"FAIL")<<" (path polygons "<<n<<")\n";all&=ok;}
 dtFreeNavMeshQuery(q);dtFreeNavMesh(nav);rcFreePolyMeshDetail(detail);rcFreePolyMesh(mesh);rcFreeContourSet(contours);rcFreeCompactHeightfield(chf);
 std::cout<<"ALL_TARGETS_REACHABLE="<<(all?"true":"false")<<"\n";return all?0:2;
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
