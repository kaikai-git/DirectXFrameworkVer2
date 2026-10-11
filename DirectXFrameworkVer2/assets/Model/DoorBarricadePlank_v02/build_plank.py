"""切欠き・端割れのある輪郭と傷んだ専用画像で、封鎖板を作成する。"""
import bpy
import bmesh
import json
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
SOURCE = OUT.parent / 'HouseDoor_v01'
S = json.loads((SOURCE / 'door_manifest_v01.json').read_text(encoding='utf8'))['scale_baked']
assert not (OUT / 'door_barricade_plank_v02.blend').exists()
scene = bpy.data.scenes.new('DoorBarricadePlank_v02')
bpy.context.window.scene = scene
scene.unit_settings.system = 'METRIC'
geo = bpy.data.collections.new('GEO_Plank_v02')
col = bpy.data.collections.new('COL_Plank_v02')
preview = bpy.data.collections.new('PREVIEW_Plank_v02')
for collection in (geo, col, preview):
    scene.collection.children.link(collection)
image = bpy.data.images.load(str(OUT / 'textures/T_Plank_Damaged_002.png'), check_existing=False)
material = bpy.data.materials.new('MAT_Plank_Damaged_002')
material.use_nodes = True
shader = material.node_tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value = .98
shader.inputs['Specular IOR Level'].default_value = .035
texture = material.node_tree.nodes.new('ShaderNodeTexImage')
texture.image = image
texture.interpolation = 'Closest'
material.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])

# 長辺の切欠きと両端から伸びる割れを実形状にし、横から見ても傷みを残す。
# 輪郭22点と簡略化した鍛造釘頭4個に頂点を配分し、読み込み後も200頂点以内に収める。
outline = [(-.78,-.077),(-.64,-.09),(-.28,-.093),(-.23,-.065),(-.19,-.096),
    (.31,-.088),(.62,-.095),(.76,-.08),(.785,-.026),(.59,-.018),(.77,-.003),
    (.746,.081),(.57,.09),(.15,.087),(.11,.061),(.055,.093),(-.37,.089),
    (-.70,.081),(-.775,.058),(-.76,.018),(-.58,.010),(-.78,-.007)]
count = len(outline)
verts = [(x*S,y*S,z*S) for y in (-.014,.014) for x,z in outline]
faces = [tuple(range(count)), tuple(reversed(range(count,count*2)))]
kinds = ['front','back']
for i in range(count):
    j = (i+1) % count
    faces.append((i,j,j+count,i+count))
    kinds.append('edge')
for x,z in [(-.687,-.046),(-.682,.048),(.688,-.053),(.695,.044)]:
    first = len(verts)
    # 頭を平たい四角錐にし、打撃で潰れた不均一な面を少ない頂点で表現する。
    verts.extend(((x+dx)*S,y*S,(z+dz)*S) for dx,y,dz in
        [(-.009,-.013,-.008),(.008,-.013,-.009),(.009,-.013,.008),(-.008,-.013,.009),(.002,-.020,-.001)])
    faces.append(tuple(first+i for i in (3,2,1,0)))
    kinds.append('iron')
    for i in range(4):
        faces.append((first+i,first+(i+1)%4,first+4))
        kinds.append('iron')
mesh = bpy.data.meshes.new('Plank_SplitOutline_002')
mesh.from_pydata(verts,[],faces)
mesh.update()
board = bpy.data.objects.new('GEO_DoorBarricadePlank_002',mesh)
geo.objects.link(board)
mesh.materials.append(material)
uv = mesh.uv_layers.new(name='UVMap')
for polygon,kind in zip(mesh.polygons,kinds):
    for index in polygon.loop_indices:
        co = mesh.vertices[mesh.loops[index].vertex_index].co / S
        u = .01 + (co.x+.79)/1.58*.98
        h = (co.z+.10)/.20
        if kind == 'front':
            v = .727 + h*.260
        elif kind == 'back':
            u = 1-u
            v = .447 + h*.264
        elif kind == 'edge':
            v = .235 + (co.y+.014)/.028*.185
        else:
            u = .42 + co.x*.16 + co.z*2
            v = .06 + h*.11
        uv.data[index].uv = (u,v)
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
assert all(e.is_manifold for e in bm.edges)
bm.to_mesh(mesh)
bm.free()
board['stage_scale_baked'] = S
board['front_axis'] = '-Y (Blender), -Z (DirectX)'
board['pivot'] = '板中央'
board['purpose'] = 'バールで取り外す傷んだ封鎖板。釘頭と板を一体で移動する。'
board['pry_point_local'] = [-.73*S,.014*S,-.055*S]
board['nail_geometry'] = '釘頭4個。内部の軸は省略。'
bpy.ops.mesh.primitive_cube_add(size=1)
collider = bpy.context.object
collider.name = 'COL_DoorBarricadePlank_002'
collider.dimensions = (1.565*S,.035*S,.192*S)
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
for collection in list(collider.users_collection):
    collection.objects.unlink(collider)
col.objects.link(collider)
collider.hide_render = True
collider.display_type = 'WIRE'

def export_object(obj):
    """UV境界以外の頂点増加を避け、エンジン側で三角形化するFBXを出力する。"""
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,
        object_types={'MESH'},axis_forward='-Z',axis_up='Y',apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',use_triangles=False,path_mode='RELATIVE',
        embed_textures=False,bake_anim=False,add_leaf_bones=False)

stats = {}
for obj in (board,collider):
    export_object(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    stats[obj.name] = {'vertices':len(bm.verts),'triangles':sum(len(f.verts)-2 for f in bm.faces),
        'non_manifold_edges':sum(not e.is_manifold for e in bm.edges),
        'degenerate_faces':sum(f.calc_area()<1e-12 for f in bm.faces),'dimensions':list(obj.dimensions)}
    assert stats[obj.name]['non_manifold_edges'] == 0
    assert stats[obj.name]['degenerate_faces'] == 0
    bm.free()
collider.hide_set(True)
assert len(board.data.vertices)<=200

def aim(obj,target):
    """欠けた輪郭と板の厚みを確認できる方向へカメラと照明を向ける。"""
    obj.rotation_euler = (Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()

previous = bpy.data.scenes['DoorBarricadePlank_v01']
scene.world = previous.world
camera = bpy.data.objects.new('PREVIEW_PlankCamera_v02',previous.camera.data.copy())
preview.objects.link(camera)
camera.location = previous.camera.location
camera.rotation_euler = previous.camera.rotation_euler
scene.camera = camera
for obj in previous.objects:
    if obj.type == 'LIGHT':
        light = obj.copy()
        light.data = obj.data.copy()
        preview.objects.link(light)
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_x = 1400
scene.render.resolution_y = 580
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = str(OUT/'preview_plank_v02.png')
scene.view_settings.view_transform = 'AgX'
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.type = 'MATERIAL'
        space.overlay.show_overlays = False
        space.region_3d.view_location = (0,0,0)
        space.region_3d.view_distance = 6
        space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
bpy.ops.object.select_all(action='DESELECT')
board.select_set(True)
bpy.context.view_layer.objects.active = board
image.pack()
image.filepath = '//textures/T_Plank_Damaged_002.png'
(OUT/'plank_manifest_v02.json').write_text(json.dumps({'scale_baked':S,'stats':stats,
    'pry_point_blender':list(board['pry_point_local']),
    'texture':'textures/T_Plank_Damaged_002.png'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'door_barricade_plank_v02.blend'))
print(json.dumps(stats))
