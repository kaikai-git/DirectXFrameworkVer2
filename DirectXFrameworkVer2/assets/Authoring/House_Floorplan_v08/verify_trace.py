"""画像から測った壁の内面と、実際のメッシュをレイで照合する。"""
import bpy
import json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

AUTHORING = Path(__file__).resolve().parent
out = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
manifest=json.loads((out/'manifest_v08.json').read_text(encoding='utf-8'))
s=manifest['meters_per_pixel']
ox,oy=manifest['coordinate_conversion']['origin_plan_m']
house=bpy.data.objects['GEO_House_Floorplan_008']
collider=bpy.data.objects['COL_House_Floorplan_008']
tree=BVHTree.FromPolygons([v.co for v in house.data.vertices],[p.vertices[:] for p in house.data.polygons])
ctree=BVHTree.FromPolygons([v.co for v in collider.data.vertices],[p.vertices[:] for p in collider.data.polygons])

def pixel_point(x,y,z=1.5):
    return Vector(((x-6.5)*s-ox,oy-(y-6.5)*s,z))

checks=[('Bedroom west',1480,950,(-1,0,0),0,930),
        ('Bedroom east',1480,950,(1,0,0),0,2038.5),
        ('Bedroom north',1480,1100,(0,1,0),1,837.5),
        ('Bedroom south',1480,1100,(0,-1,0),1,1360.5),
        ('Upper hall north',1400,700,(0,1,0),1,527.5),
        ('Upper hall south',1400,700,(0,-1,0),1,818.5),
        ('Left hall west',750,950,(-1,0,0),0,604.5),
        ('Left hall east',750,950,(1,0,0),0,916),
        ('Right hall west',2500,950,(-1,0,0),0,2403.5),
        ('Right hall east',2500,950,(1,0,0),0,2688.5)]
report={'boundary_checks':{},'window_checks':{}}
for name,x,y,direction,axis,expected in checks:
    hit=tree.ray_cast(pixel_point(x,y),Vector(direction),30)[0]
    assert hit is not None,name
    actual=(hit.x+ox)/s+6.5 if axis==0 else (oy-hit.y)/s+6.5
    error=abs(actual-expected)
    assert error<3,(name,actual,expected)
    report['boundary_checks'][name]={'expected_source_pixel':expected,'mesh_pixel':actual,'error_pixels':error}
for w in manifest['windows']:
    mid=(w['a']+w['b'])/2
    if w['axis']=='H':
        origin=Vector((mid-ox,oy-w['fixed']+.3,1.5));direction=Vector((0,-1,0))
    else:
        origin=Vector((w['fixed']-ox-.3,oy-mid,1.5));direction=Vector((1,0,0))
    assert tree.ray_cast(origin,direction,.6)[0] is None,w['name']
    assert ctree.ray_cast(origin,direction,.6)[0] is not None,w['name']
    report['window_checks'][w['name']]='Visual opening present; collision blocks traversal'
(out/'trace_validation_v08.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
