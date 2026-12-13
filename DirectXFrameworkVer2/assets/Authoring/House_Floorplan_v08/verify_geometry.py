"""床・壁の閉じた構造、開口とプレイヤー相当の通行余地を確認する。"""
import bpy
import bmesh
import json
import math
from pathlib import Path
from collections import deque
from mathutils import Vector
from mathutils.bvhtree import BVHTree

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
manifest=json.loads((OUT/'manifest_v08.json').read_text(encoding='utf8'))
report={'meshes':{},'doors':{},'route_check':{}}
house=bpy.data.objects['GEO_House_Floorplan_008']
for name in ('GEO_House_Floorplan_008','GEO_Roof_Floorplan_008','COL_House_Floorplan_008'):
    obj=bpy.data.objects[name]
    bm=bmesh.new();bm.from_mesh(obj.data)
    nonmanifold=sum(not e.is_manifold for e in bm.edges)
    degenerate=sum(f.calc_area()<1e-9 for f in bm.faces)
    canonical=[tuple(sorted(tuple(round(c,6) for c in v.co) for v in f.verts)) for f in bm.faces]
    duplicates=len(canonical)-len(set(canonical))
    report['meshes'][name]={'nonmanifold_edges':nonmanifold,'degenerate_faces':degenerate,'duplicate_faces':duplicates}
    assert nonmanifold==degenerate==duplicates==0,(name,report['meshes'][name])
    bm.free()
tree=BVHTree.FromPolygons([v.co for v in house.data.vertices],[p.vertices[:] for p in house.data.polygons])
def world(x,y,z):
    origin=manifest['coordinate_conversion']['origin_plan_m']
    return Vector((x-origin[0],origin[1]-y,z))
for door in manifest['doors']:
    lo,hi,f=door['a'],door['b'],door['fixed']
    good=[]
    for i in range(134):
        value=lo+.005+i*.01
        if value>=hi:
            continue
        clear=True
        for z in (.1,1.0,2.0):
            p=world(value,f-.3,z) if door['axis']=='H' else world(f-.3,value,z)
            direction=Vector((0,-1,0)) if door['axis']=='H' else Vector((1,0,0))
            if tree.ray_cast(p,direction,.6)[0] is not None:
                clear=False
        if clear:
            good.append(value)
    width=len(good)*.01
    assert width>=1.2,(door['name'],width)
    report['doors'][door['name']]={'clear_width_m':round(width,2),'tested_height_m':2.0,'result':'PASS'}

# Recastベイクそのものではなく、半径32cm・高さ2m相当の連結性を床上のサンプルで確認する。
step=.12
walk=set()
for i in range(156):
    for j in range(121):
        x=i*step;y=j*step
        p=world(x,y,.05)
        hit=tree.ray_cast(p,Vector((0,0,-1)),.1)[0]
        if hit is None:
            continue
        if tree.find_nearest(world(x,y,1),.32)[0] is not None:
            continue
        if tree.ray_cast(p,Vector((0,0,1)),1.95)[0] is not None:
            continue
        walk.add((i,j))
def nearest(x,y):
    return min(walk,key=lambda p:(p[0]*step-x)**2+(p[1]*step-y)**2)
start=nearest(manifest['coordinate_conversion']['origin_plan_m'][0],manifest['coordinate_conversion']['origin_plan_m'][1]-.2)
seen={start};queue=deque([start])
while queue:
    i,j=queue.popleft()
    for p in ((i+1,j),(i-1,j),(i,j+1),(i,j-1)):
        if p in walk and p not in seen:
            seen.add(p);queue.append(p)
for name,point in {'West':(2,7),'North':(9,1.5),'Central':(10,6.7),'Southeast':(10,11),'RightHall':(17.5,12)}.items():
    assert nearest(*point) in seen,name
    report['route_check'][name]='reachable from entrance'
report['route_check']['agent_radius_m']=.32
report['route_check']['agent_height_m']=2.0
report['route_check']['note']='Grid clearance test only; actual Recast bake not performed'
(OUT/'geometry_validation_v08.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps(report,indent=2))

