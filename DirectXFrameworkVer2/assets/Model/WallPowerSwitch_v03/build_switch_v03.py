"""壁スイッチを、ゲームで回転できる独立した四角いボタン付きで制作する。"""
import bpy
import math
import json
from pathlib import Path
from mathutils import Vector

OUT=Path(__file__).resolve().parent
S=json.loads((OUT.parent/'AntiqueSideTable_v06/table_manifest_v06.json').read_text())['scale_baked']
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.name='WallPowerSwitch_v03'
scene.unit_settings.system='METRIC'
texture=bpy.data.images.load(str(OUT/'textures/T_WallPowerSwitch_003.png'))
mat=bpy.data.materials.new('MAT_WallPowerSwitch_003')
mat.use_nodes=True
shader=mat.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value=.8
shader.inputs['Specular IOR Level'].default_value=.2
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=texture
tex.interpolation='Closest'
mat.node_tree.links.new(tex.outputs['Color'],shader.inputs['Base Color'])
regions=[(.007,.493,.007,.993),(.51,.99,.51,.99),(.51,.99,.01,.49)]
vertices,faces,uvs=[],[],[]
pool={}

def face(points,region=1,coords=None):
    indices=[]
    for p in points:
        key=tuple(round(float(v),8) for v in p)
        if key not in pool:
            pool[key]=len(vertices)
            vertices.append(tuple(v*S for v in key))
        indices.append(pool[key])
    faces.append(indices)
    r=regions[region]
    coords=coords if coords is not None else [(0,0),(1,0),(1,1),(0,1)]
    assert len(coords)==len(points)
    uvs.append([(r[0]+u*(r[1]-r[0]),r[2]+v*(r[3]-r[2])) for u,v in coords])

def mesh_object(name):
    mesh=bpy.data.meshes.new(name+'_Mesh')
    mesh.from_pydata(vertices,[],faces)
    mesh.update()
    mesh.materials.append(mat)
    uv=mesh.uv_layers.new(name='UVMap')
    for p,coords in zip(mesh.polygons,uvs):
        for loop,coord in zip(p.loop_indices,coords):
            uv.data[loop].uv=coord
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    return obj

def connect(a,b,region=1):
    for i in range(len(a)):
        j=(i+1)%len(a)
        face([a[i],a[j],b[j],b[i]],region)

def rectangle(depth,hx,hz):
    return [(-hx,depth,-hz),(hx,depth,-hz),(hx,depth,hz),(-hx,depth,hz)]

# 四角い輪郭と狭い面取りに整理し、丸形の取付金具をなくす。
back=rectangle(0,.0525,.095)
shoulder=rectangle(-.010,.0525,.095)
front=rectangle(-.014,.051,.0935)
inner=rectangle(-.014,.029,.0475)
recess=rectangle(-.003,.029,.0475)
face(list(reversed(back)),2)
connect(back,shoulder,2)
for outer,inside in [(shoulder,front),(front,inner)]:
    for i in range(4):
        j=(i+1)%4
        points=[outer[i],outer[j],inside[j],inside[i]]
        # 一枚の画像をプレート全体へ投影し、分割面ごとにネジが重複するのを防ぐ。
        face(points,0,[(p[0]/.105+.5,p[2]/.19+.5) for p in points])
connect(inner,recess,2)
face(recess,2)
body=mesh_object('GEO_WallSwitchBody_003')

# くぼみの中を傾く平たいロッカーボタン。回転原点はボタンの厚み中央。
vertices,faces,uvs,pool=[],[],[],{}
button_back=rectangle(.005,.024,.041)
button_front=rectangle(-.005,.024,.041)
connect(button_back,button_front,2)
face(list(reversed(button_back)),2)
face(button_front,1)
rocker=mesh_object('GEO_WallSwitchRocker_003')
assert sum(len(o.data.loops) for o in (body,rocker))<=200

bpy.ops.mesh.primitive_cube_add(size=1,location=(0,-.016*S,0))
col=bpy.context.object
col.name='COL_WallPowerSwitch_003'
col.dimensions=(.105*S,.032*S,.19*S)
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
scene.cursor.location=(0,0,0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.data.materials.append(mat)
col.display_type='WIRE'
col.hide_render=True
stats={}
for obj in (body,rocker,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)
    stats[obj.name]={'vertices':len(obj.data.vertices),'polygon_corners':len(obj.data.loops),
        'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons)}
col.hide_set(True)

root=bpy.data.objects.new('GIMMICK_WallPowerSwitch_003',None)
scene.collection.objects.link(root)
body.parent=root
col.parent=root
socket=bpy.data.objects.new('GIMMICK_SwitchRockerPivot_003',None)
scene.collection.objects.link(socket)
socket.parent=root
socket.location=(0,-.018*S,0)
socket.empty_display_size=.025*S
rocker.parent=socket
rocker['rotation_axis']='Local X; OFF +10 degrees, ON -10 degrees'
root['power_logic']='Model only; connect switch state to room lights in game code'
root['scale_baked']=S
# 接続先のゲームではFBXにアニメーションを要求せず、子オブジェクトの回転で切り替える。
for frame,angle in [(1,10),(20,-10)]:
    rocker.rotation_euler.x=math.radians(angle)
    rocker.keyframe_insert(data_path='rotation_euler',frame=frame)
scene.frame_start=1
scene.frame_end=20
scene.timeline_markers.new('OFF',frame=1)
scene.timeline_markers.new('ON',frame=20)
scene.frame_set(1)
bpy.ops.object.select_all(action='DESELECT')
body.select_set(True)
rocker.select_set(True)
bpy.context.view_layer.objects.active=body

scene.world=bpy.data.worlds.new('PreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.12,.13,.14,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.5
target=Vector((0,-.035,0))
camera=bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
scene.collection.objects.link(camera)
camera.location=(.30,-1,.24)
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO'
camera.data.ortho_scale=.76
scene.camera=camera
for label,pos,power in [('Key',(-1,-2,3),140),('Fill',(2,-1,1),90)]:
    light=bpy.data.lights.new('PREVIEW_'+label,'AREA')
    light.energy=power
    light.size=2
    obj=bpy.data.objects.new(light.name,light)
    scene.collection.objects.link(obj)
    obj.location=pos
    obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine='CYCLES'
scene.cycles.samples=32
scene.cycles.use_denoising=True
scene.render.resolution_x=850
scene.render.resolution_y=1000
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.overlay.show_overlays=False
            space.region_3d.view_location=target
            space.region_3d.view_distance=1
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'wall_power_switch_v03.blend'))
texture.filepath='//textures/T_WallPowerSwitch_003.png'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'wall_power_switch_v03.blend'))
for frame,label in [(1,'off'),(20,'on')]:
    scene.frame_set(frame)
    scene.render.filepath=str(OUT/('preview_switch_'+label+'_v03.png'))
    bpy.ops.render.render(write_still=True)
scene.frame_set(1)
manifest={'scale_baked':S,'plate_design_m':[.105,.014,.19],
    'rocker_pivot_blender':list(socket.location),'rocker_pivot_engine_y_up':[0,0,-.018*S],
    'stats':stats,'display_total_vertices':sum(len(o.data.vertices) for o in (body,rocker)),
    'display_total_polygon_corners':sum(len(o.data.loops) for o in (body,rocker)),
    'rocker_rotation_x_degrees':{'OFF':10,'ON':-10}}
(OUT/'switch_manifest_v03.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print('SWITCH_COMPLETE',json.dumps(manifest))


