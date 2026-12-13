"""古いテレビ台を、UV・法線による分割後も200頂点以内で制作する。"""
import bpy
import bmesh
import json
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'TVStand'
S = 2.9806246757507324
assert bpy.app.background, '既存の編集内容を保護するためバックグラウンドで実行する。'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'TVStand_v02'
scene.unit_settings.system = 'METRIC'
asset = bpy.data.collections.new('TVStand_ASSET')
scene.collection.children.link(asset)
preview = bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(preview)
image = bpy.data.images.load(str(OUT/'textures/T_TVStand.png'))
mat = bpy.data.materials.new('MAT_TVStand_002')
mat.use_nodes = True
bsdf = mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Roughness'].default_value = 1.0
bsdf.inputs['Specular IOR Level'].default_value = .08
tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = image
tex.interpolation = 'Closest'
mat.node_tree.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
verts, faces, face_uv = [], [], []
pool = {}

def face(points, coords):
    """同じ位置の頂点を共有し、面ごとのUVはループへ保持する。"""
    ids = []
    for point in points:
        key = tuple(round(float(v), 7) for v in point)
        if key not in pool:
            pool[key] = len(verts)
            verts.append(tuple(v*S for v in key))
        ids.append(pool[key])
    faces.append(ids)
    face_uv.append(coords)

def timber_uv(start=.025, end=.975, low=.05, high=.43):
    return [(start,low),(end,low),(end,high),(start,high)]

# 前の二隅だけをわずかに欠き、輪郭の古さと書き出し頂点数を両立させる。
outline = [(-.507,-.285),(.507,-.285),(.525,-.267),(.525,.285),(-.525,.285),(-.525,-.267)]
top = [(x,y,.780) for x,y in outline]
bottom = [(x,y,.738) for x,y in outline]
face(top,[(.015+(x/1.05+.5)*.97,.515+(y/.57+.5)*.47) for x,y in outline])
face(list(reversed(bottom)),[(.02+(x/1.05+.5)*.96,.03+(y/.57+.5)*.42) for x,y in reversed(outline)])
for i in range(6):
    j = (i+1)%6
    face([bottom[i],bottom[j],top[j],top[i]],timber_uv(.02,.98,.20,.25))

# 四本脚はほぼ垂直とし、足元だけを少し細くして使い古した木製家具の形を残す。
for n,(x,y) in enumerate([(-.467,-.221),(.467,-.221),(.467,.221),(-.467,.221)]):
    low = [(x+dx*.028,y+dy*.029,0) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    high = [(x+dx*.034,y+dy*.034,.738) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    for i in range(4):
        j = (i+1)%4
        v = .025 + ((n*4+i)%6)*.064
        # 木目の横方向を脚の高さ方向へ割り当て、切り貼りしたような横木目を避ける。
        face([low[i],low[j],high[j],high[i]],[(.025,v),(.025,v+.038),(.975,v+.038),(.975,v)])
    face(list(reversed(low)),timber_uv(.15,.21,.18,.24))
    face(high,timber_uv(.15,.21,.18,.24))

# 幕板は中空の一周分として作成し、四つの箱の端面重複による頂点増加を防ぐ。
outer = [(-.478,-.232),(.478,-.232),(.478,.232),(-.478,.232)]
inner = [(-.449,-.203),(.449,-.203),(.449,.203),(-.449,.203)]
for i in range(4):
    j = (i+1)%4
    a,b,c,d = outer[i],outer[j],inner[j],inner[i]
    face([(*a,.598),(*b,.598),(*b,.738),(*a,.738)],timber_uv(.025,.975,.04+i*.013,.41+i*.013))
    face([(*c,.598),(*d,.598),(*d,.738),(*c,.738)],timber_uv(.035,.965,.045,.42))
    face([(*a,.738),(*b,.738),(*c,.738),(*d,.738)],timber_uv(.025,.975,.22,.25))
    face([(*d,.598),(*c,.598),(*b,.598),(*a,.598)],timber_uv(.025,.975,.22,.25))
mesh = bpy.data.meshes.new('TVStandMesh_002')
mesh.from_pydata(verts,[],faces)
mesh.materials.append(mat)
uv = mesh.uv_layers.new(name='UVMap')
for polygon,coords in zip(mesh.polygons,face_uv):
    for index,coord in zip(polygon.loop_indices,coords):
        uv.data[index].uv = coord
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
mesh.update()
geo = bpy.data.objects.new('GEO_TVStand_002',mesh)
asset.objects.link(geo)
geo['design_dimensions_m'] = [1.05,.57,.78]
geo['scale_baked'] = S
geo['description_ja'] = '汚れた古木のテレビ台。天板、四本脚、四方の幕板。'
assert len(mesh.loops) == 196, len(mesh.loops)

# 当たり判定は上部の箱と四本脚へ分け、足元の開口部をふさがない。
parts=[]
shapes=[((0,0,.689),(1.05,.57,.182))]
shapes += [((x,y,.299),(.068,.068,.598)) for x in (-.467,.467) for y in (-.221,.221)]
for center,size in shapes:
    bpy.ops.mesh.primitive_cube_add(size=1,location=tuple(v*S for v in center))
    part=bpy.context.object
    part.dimensions=tuple(v*S for v in size)
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    parts.append(part)
bpy.ops.object.select_all(action='DESELECT')
for part in parts:
    part.select_set(True)
bpy.context.view_layer.objects.active=parts[0]
bpy.ops.object.join()
col=bpy.context.object
col.name='COL_TVStand_002'
for collection in list(col.users_collection):
    collection.objects.unlink(col)
asset.objects.link(col)
scene.cursor.location=(0,0,0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.data.materials.append(mat)
col.hide_render=True
col.display_type='WIRE'
stats={}
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name.removesuffix('_002')+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)
    stats[obj.name]={'vertices':len(obj.data.vertices),'polygon_corners':len(obj.data.loops),
        'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),'dimensions_blender_xyz':list(obj.dimensions)}
col.hide_set(True)
bpy.ops.object.select_all(action='DESELECT')
geo.select_set(True)
bpy.context.view_layer.objects.active=geo

scene.world=bpy.data.worlds.new('TVStand_PreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.15,.17,.20,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.45
target=Vector((0,0,1.14))
camera=bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
preview.objects.link(camera)
camera.location=(3.8,-6.4,3.8)
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO'
camera.data.ortho_scale=4.65
scene.camera=camera
for label,pos,power,size in [('Key',(-3,-4,6),700,4),('Fill',(4,-1,4),420,3),('Rim',(1,4,5),550,3)]:
    light=bpy.data.lights.new('PREVIEW_'+label,'AREA')
    light.energy=power
    light.shape='DISK'
    light.size=size
    obj=bpy.data.objects.new(light.name,light)
    preview.objects.link(obj)
    obj.location=pos
    obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler()
floor_mesh=bpy.data.meshes.new('PreviewFloorMesh')
floor_mesh.from_pydata([(-200,-200,-.005),(200,-200,-.005),(200,200,-.005),(-200,200,-.005)],[],[(0,1,2,3)])
floor=bpy.data.objects.new('PREVIEW_Floor',floor_mesh)
preview.objects.link(floor)
floor_mat=bpy.data.materials.new('PREVIEW_FloorMaterial')
floor_mat.diffuse_color=(.055,.065,.068,1)
floor.data.materials.append(floor_mat)
floor.hide_set(True)
scene.render.engine='CYCLES'
scene.cycles.samples=40
scene.cycles.use_denoising=True
scene.render.resolution_x=1200
scene.render.resolution_y=1000
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.shading.studiolight_rotate_z=.5
            space.overlay.show_overlays=False
            space.region_3d.view_location=target
            space.region_3d.view_distance=5.9
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective='ORTHO'
scene.render.filepath=str(OUT/'preview_tv_stand.png')
image.pack()
image.filepath='//textures/T_TVStand_002.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'tv_stand_v02.blend'))
bpy.ops.render.render(write_still=True)
(OUT/'manifest.json').write_text(json.dumps({'scale_baked':S,'design_dimensions_m':[1.05,.57,.78],'stats':stats},indent=2),encoding='utf-8')
print('TV_STAND_COMPLETE',json.dumps(stats))

