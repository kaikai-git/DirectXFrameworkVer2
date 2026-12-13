"""本体を変更せず、5か所の開口にドアを置いた確認用ファイルを保存する。"""
import bpy
import json
import math
from pathlib import Path
from mathutils import Matrix,Vector
from mathutils.bvhtree import BVHTree

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
data=json.loads((OUT/'door_manifest_v01.json').read_text(encoding='utf-8'))
stage=json.loads((OUT.parent/'House_Floorplan_v08/manifest_v08.json').read_text(encoding='utf-8'))
body=bpy.data.objects['GEO_House_Floorplan_008']
assert not bpy.data.collections.get('06_DOORS_v01')
doors=bpy.data.collections.new('06_DOORS_v01');bpy.context.scene.collection.children.link(doors)
cols=bpy.data.collections.new('07_DOOR_COLLISION_v01');bpy.context.scene.collection.children.link(cols)
cols.hide_render=True
names=['GEO_HouseDoor_Standard_001','GEO_HouseDoor_NorthRoom_001','COL_HouseDoor_Standard_001','COL_HouseDoor_NorthRoom_001']
with bpy.data.libraries.load(str(AUTHORING/'house_door_v01.blend'),link=False) as (src,dst):
    dst.objects=names
templates={obj.name:obj for obj in dst.objects}
for img in bpy.data.images:
    if img.name.startswith('T_HouseDoor_v01'):
        img.filepath=str(OUT/'textures/T_HouseDoor_v01.png')
S=data['scale_baked'];ox,oy=stage['coordinate_conversion']['origin_plan_m']
report={}
body_tree=BVHTree.FromPolygons([body.matrix_world@v.co for v in body.data.vertices],[p.vertices[:] for p in body.data.polygons])
for d,p in zip(stage['doors'],data['placements']):
    a=d['a']
    if d['name']=='NorthRoom':
        a=stage['footprint_rects'][2][0]+stage['wall_thickness']/2
    hinge=Vector((a+.02-ox,oy-d['fixed'],0)) if d['axis']=='H' else Vector((d['fixed']-ox,oy-a-.02,0))
    pivot=bpy.data.objects.new('GIMMICK_DoorHinge_'+d['name']+'_001',None);doors.objects.link(pivot)
    pivot.parent=body;pivot.matrix_parent_inverse=Matrix.Identity(4)
    pivot.matrix_basis=Matrix.Translation(hinge)@Matrix.Rotation(math.radians(p['rotation_blender_z_degrees']),4,'Z')@Matrix.Diagonal((1/S,1/S,1/S,1))
    for prefix,target in [('GEO',doors),('COL',cols)]:
        template=templates[prefix+'_HouseDoor_'+p['asset']+'_001']
        obj=template.copy();obj.data=template.data
        obj.name=prefix+'_Door_'+d['name']+'_001';target.objects.link(obj)
        obj.parent=pivot;obj.matrix_parent_inverse=Matrix.Identity(4);obj.matrix_basis=Matrix.Identity(4)
        obj.hide_set(False);obj.hide_render=prefix=='COL'
        if prefix=='COL':
            bpy.context.view_layer.update()
            tree=BVHTree.FromPolygons([obj.matrix_world@v.co for v in obj.data.vertices],[f.vertices[:] for f in obj.data.polygons])
            intersections=len(body_tree.overlap(tree))
            assert intersections==0,(d['name'],intersections)
            report[d['name']]={'closed_leaf_wall_intersections':intersections,'hinge_world':list(pivot.matrix_world.translation),
                'side_gap_world_m':.02*body.matrix_world.to_scale().x,'top_bottom_gap_world_m':.02*body.matrix_world.to_scale().z}
for obj in templates.values():
    bpy.data.objects.remove(obj,do_unlink=True)
cols.hide_viewport=True
bpy.context.view_layer.update()
entrance=bpy.data.objects['GEO_Door_Entrance_001']
center=entrance.matrix_world@Vector((data['stats']['GEO_HouseDoor_Standard_001']['dimensions_m'][0]/2,0,3.2))
eye=center+Vector((4,-12,2.5))
rotation=(center-eye).to_track_quat('-Z','Y')
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active;space.shading.type='MATERIAL';space.overlay.show_overlays=False
            space.region_3d.view_location=center;space.region_3d.view_rotation=rotation
            space.region_3d.view_distance=12;space.region_3d.view_perspective='PERSP'
cam=bpy.data.objects.new('PREVIEW_FittedDoor',bpy.data.cameras.new('PREVIEW_FittedDoor'))
bpy.data.collections['04_PREVIEW_Not_exported'].objects.link(cam)
cam.location=eye;cam.rotation_euler=rotation.to_euler();cam.data.lens=40
bpy.context.scene.camera=cam
bpy.ops.object.select_all(action='DESELECT');entrance.select_set(True);bpy.context.view_layer.objects.active=entrance
(OUT/'fit_validation_v01.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'house_v08_with_doors_v01.blend'))
print(json.dumps(report,indent=2))
