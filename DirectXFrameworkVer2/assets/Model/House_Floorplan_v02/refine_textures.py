"""間取り・当たり判定を保ち、v02用の部屋別アトラスUVへ更新する。"""
import bpy
import bmesh
import math
import shutil
import json
import hashlib
from pathlib import Path
from mathutils import Vector

OUT=Path(__file__).resolve().parent
scene=bpy.context.scene
scene.name='House_Floorplan_v02'
body=bpy.data.collections['01_HOUSE_GEO_v01']
roof=bpy.data.collections['02_ROOF_GEO_v01_Toggle_visibility']
collision=bpy.data.collections['03_COLLISION_v01_Not_for_render']
preview=bpy.data.collections['04_PREVIEW_Not_exported']
house=bpy.data.objects['GEO_House_Floorplan_001']
collider=bpy.data.objects['COL_House_Floorplan_001']
roof_obj=bpy.data.objects['GEO_Roof_Floorplan_001']
atlas=bpy.data.images.load(str(OUT/'textures/House_InteriorAtlas_v02.png'),check_existing=True)

def signature(obj):
    payload=([tuple(v.co) for v in obj.data.vertices],[tuple(p.vertices) for p in obj.data.polygons])
    return hashlib.sha256(repr(payload).encode()).hexdigest()

collision_before=signature(collider)
roof_before=signature(roof_obj)
panels={'WoodFloor':(0,0),'StudyPaper':(1,0),'KitchenTile':(2,0),'UtilityPaint':(0,1),
        'BathTile':(1,1),'Plaster':(2,1),'BedroomPaper':(0,2),'Carpet':(1,2),'Exterior':(2,2)}
keys={}
for index,mat in enumerate(house.data.materials):
    key=mat.name.removeprefix('MAT_House_').removesuffix('_001')
    keys[index]=key
    if key in panels:
        for node in mat.node_tree.nodes:
            if node.type=='TEX_IMAGE':
                node.image=atlas;node.extension='EXTEND';node.interpolation='Linear'
        mat.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.86

# 屋根下面は旧UVを保つため、室内壁と共有していた材質を分けて天井用画像を維持する。
for index,mat in enumerate(roof_obj.data.materials):
    if mat.name=='MAT_House_Plaster_001':
        ceiling=mat.copy();ceiling.name='MAT_House_Ceiling_002'
        ceiling_image=bpy.data.images.load(str(OUT.parent/'House_Floorplan_v01/textures/House_Plaster_v01.png'),check_existing=False)
        for node in ceiling.node_tree.nodes:
            if node.type=='TEX_IMAGE':
                node.image=ceiling_image;node.extension='REPEAT'
        roof_obj.data.materials[index]=ceiling

# アトラス外の旧画像もv02フォルダへ複製し、単独で移動可能な納品物にする。
for mat in bpy.data.materials:
    if not mat.use_nodes:
        continue
    for node in mat.node_tree.nodes:
        if node.type=='TEX_IMAGE' and node.image and node.image!=atlas:
            old=Path(bpy.path.abspath(node.image.filepath))
            dest=OUT/'textures'/old.name.replace('_v01','_v02')
            if old.exists() and not dest.exists():
                shutil.copy2(old,dest)
            node.image.filepath=str(dest)

bm=bmesh.new();bm.from_mesh(house.data);bm.normal_update()
def period(key):
    return {'WoodFloor':1.6,'BathTile':1.6,'Carpet':3.2,'Exterior':3.2,'UtilityPaint':.9}.get(key,2.8)

def uses_axis(face,axis):
    if abs(face.normal.z)>.6:
        return axis in (0,1)
    return axis==(1 if abs(face.normal.x)>abs(face.normal.y) else 0)

def cut_faces(faces,axis,position):
    # 材質境界に接する辺も同時に分割し、アトラス用UVの継ぎ目でT字の穴を作らない。
    faces=[f for f in faces if min(v.co[axis] for v in f.verts)<position-1e-5
           and max(v.co[axis] for v in f.verts)>position+1e-5]
    if not faces:
        return
    edges={e for f in faces for e in f.edges}
    verts={v for e in edges for v in e.verts}
    co=[0.,0.,0.];co[axis]=position
    normal=[0.,0.,0.];normal[axis]=1.
    bmesh.ops.bisect_plane(bm,geom=faces+list(edges)+list(verts),plane_co=co,plane_no=normal,
                          dist=1e-6,clear_inner=False,clear_outer=False)

for axis in (0,1):
    for spacing in (.9,1.6,2.8,3.2):
        for n in range(-15,25):
            faces=[f for f in bm.faces if keys[f.material_index] in panels
                and keys[f.material_index]!='KitchenTile'
                and period(keys[f.material_index])==spacing and uses_axis(f,axis)]
            cut_faces(faces,axis,n*spacing)
    # キッチンは50cmのタイルごとにUVを切り、血痕の4mパッチだけを一度描く。
    origin=1.075 if axis==0 else 0.
    for n in range(-3,30):
        faces=[f for f in bm.faces if keys[f.material_index]=='KitchenTile']
        cut_faces(faces,axis,origin+n*.5)
cut_faces([f for f in bm.faces if keys[f.material_index]=='StudyPaper'],2,.95)
for position in (5.6,8.4):
    cut_faces([f for f in bm.faces if keys[f.material_index]=='UtilityPaint'],0,position)
bm.normal_update()
uv=bm.loops.layers.uv.verify()
inset=2./418.
for face in bm.faces:
    key=keys[face.material_index]
    if key not in panels:
        continue
    center=face.calc_center_median()
    horizontal=abs(face.normal.z)>.6
    axis=1 if abs(face.normal.x)>abs(face.normal.y) else 0
    spacing=period(key)
    tx=math.floor(center.x/spacing+1e-7)
    ty=math.floor(center.y/spacing+1e-7)
    tu=math.floor(center[axis]/spacing+1e-7)
    if key=='KitchenTile':
        ix=math.floor((center.x-1.075)/.5+1e-6)
        iy=math.floor(center.y/.5+1e-6)
        blood_patch=8<=ix<16 and 4<=iy<12
    for loop in face.loops:
        co=loop.vert.co
        if key=='KitchenTile':
            if blood_patch:
                u=(co.x-5.075)/4.;v=(co.y-2.)/4.
            else:
                # 血痕の無い上端のタイルを選び、汚れの大きな繰り返しを避ける。
                u=((ix+iy+1)%2+(co.x-(1.075+ix*.5))/.5)/8.
                v=(7+(co.y-iy*.5)/.5)/8.
        elif horizontal:
            u=co.x/spacing-tx;v=co.y/spacing-ty
        else:
            u=co[axis]/spacing-tu
            if key=='UtilityPaint':
                # 血の飛沫は中央室との境の一面だけに置き、他の壁では血の無い範囲を使う。
                if abs(face.normal.y)>.9 and abs(center.y-4.70)<.03 and 5.6<=center.x<8.4:
                    u=(co.x-5.6)/2.8
                else:
                    u=.03+u*.30
            if key=='StudyPaper':
                v=.48*co.z/.95 if co.z<=.95 else .48+.52*(co.z-.95)/1.9
            else:
                v=co.z/2.85
        u=max(0.,min(1.,u));v=max(0.,min(1.,v))
        column,row=panels[key]
        loop[uv].uv=((column+inset+u*(1-2*inset))/3.,(2-row+inset+v*(1-2*inset))/3.)
bm.to_mesh(house.data);bm.free();house.data.update()

# Colliderの形状は変更せず、不要な描画用材質分割だけを統合する。
trim=bpy.data.materials['MAT_House_Trim_001']
collider.data.materials.clear();collider.data.materials.append(trim)
for face in collider.data.polygons:
    face.material_index=0
assert collision_before==signature(collider)
assert roof_before==signature(roof_obj)

for collection in bpy.data.collections:
    collection.name=collection.name.replace('v01','v02')
for obj in bpy.data.objects:
    obj.name=obj.name.replace('_001','_002')
for mat in bpy.data.materials:
    mat.name=mat.name.replace('_001','_002')

def export(objects,filename):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False);obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/filename),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=True,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

collision.hide_viewport=False;roof.hide_viewport=False
export(list(body.objects),'house_floorplan_v02_BODY.fbx')
export([roof_obj],'house_floorplan_v02_ROOF.fbx')
export([collider],'house_floorplan_v02_COL.fbx')
collider.hide_set(True);collision.hide_render=True;collision.hide_viewport=True
roof.hide_render=True;roof.hide_viewport=True
preview.hide_viewport=True
scene.view_settings.exposure=.15
scene.render.resolution_x=1600;scene.render.resolution_y=1200
scene.cycles.samples=40

def make_camera(name,position,target,lens=22):
    cam=bpy.data.objects.new(name,bpy.data.cameras.new(name));preview.objects.link(cam)
    cam.location=(position[0]-5.245,13.35-position[1],position[2])
    goal=Vector((target[0]-5.245,13.35-target[1],target[2]))
    cam.rotation_euler=(goal-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=lens
    return cam
living_cam=make_camera('PREVIEW_LivingRoom',(3.65,10.90,1.65),(1.6,4.7,1.35),20)
kitchen_cam=make_camera('PREVIEW_Kitchen',(15.80,12.85,1.9),(11.3,10.4,.75),22)
overview=bpy.data.objects['PREVIEW_Cutaway']
scene.camera=overview
for image in bpy.data.images:
    if image.source=='FILE':
        absolute=bpy.path.abspath(image.filepath)
        image.filepath=bpy.path.relpath(absolute,start=str(OUT))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active;space.shading.type='MATERIAL'
            space.region_3d.view_location=Vector((4.005,6.65,0))
            space.region_3d.view_rotation=overview.rotation_euler.to_quaternion()
            space.region_3d.view_perspective='ORTHO';space.region_3d.view_distance=29
            space.overlay.show_extras=False;space.overlay.show_floor=False
            space.overlay.show_axis_x=False;space.overlay.show_axis_y=False
bpy.ops.object.select_all(action='DESELECT')
house.select_set(True);bpy.context.view_layer.objects.active=house
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'house_floorplan_v02.blend'))
report={'version':'v02','living_room':'West','kitchen':'Southeast L-shape','atlas_size':list(atlas.size),
    'atlas_grid':'3x3; direct diffuse texture and mesh UVs; no Blender-only mapping node required',
    'collision_geometry_unchanged':collision_before==signature(collider),'roof_geometry_unchanged':roof_before==signature(roof_obj),
    'blood_floor_patch_plan_m':{'x':[10.32,14.32],'y':[7.35,11.35]},
    'room_walls_and_doors_moved':False,
    'triangles':{group.name:sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in group.objects if o.type=='MESH')
                  for group in (body,roof,collision)}}
(OUT/'texture_revision_v02.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
for cam,name in [(overview,'cutaway'),(living_cam,'living'),(kitchen_cam,'kitchen')]:
    scene.camera=cam
    scene.render.filepath=str(OUT/('preview_'+name+'_v02.png'))
    bpy.ops.render.render(write_still=True)
print('REFINE_COMPLETE',json.dumps(report))
