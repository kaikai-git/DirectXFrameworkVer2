"""丸い金属台座と裸電球を、既存家具の縮尺でゲーム用に作成する。"""
import bpy
import bmesh
import math
import json
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
S = json.loads((OUT.parent/'HouseDoor_v01/door_manifest_v01.json').read_text(encoding='utf8'))['scale_baked']
assert not (AUTHORING/'bare_bulb_ceiling_lamp_v01.blend').exists()
scene = bpy.data.scenes.new('BareBulbCeilingLamp_v01')
bpy.context.window.scene = scene
scene.unit_settings.system = 'METRIC'
geo = bpy.data.collections.new('GEO_BareBulbCeilingLamp_v01')
col = bpy.data.collections.new('COL_BareBulbCeilingLamp_v01')
preview = bpy.data.collections.new('PREVIEW_Lamp_Only')
for collection in (geo,col,preview):
    scene.collection.children.link(collection)
image = bpy.data.images.load(str(OUT/'textures/T_BareBulbCeilingLamp_001.png'),check_existing=False)

def make_material(name,roughness,specular):
    """粗い色のアトラスを共用し、金属と曇りガラスの反射を分ける。"""
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = roughness
    shader.inputs['Specular IOR Level'].default_value = specular
    texture = material.node_tree.nodes.new('ShaderNodeTexImage')
    texture.image = image
    texture.interpolation = 'Closest'
    material.node_tree.links.new(texture.outputs['Color'],shader.inputs['Base Color'])
    return material

metal = make_material('MAT_Lamp_TarnishedMetal_001',.94,.055)
glass = make_material('MAT_Lamp_FrostedBulb_001',.72,.18)
verts = []
faces = []
face_uvs = []

def add_frustum(segments,top_radius,bottom_radius,top_z,bottom_z,kind):
    """台座とソケットを一段の回転体で近似し、UV境界の頂点増加を抑える。"""
    offset = len(verts)
    for radius,z in ((top_radius,top_z),(bottom_radius,bottom_z)):
        for i in range(segments):
            # 台座の下向き面に正しい円形UVを置けるよう、取付面のXY平面で周囲を定義する。
            angle = 2*math.pi*i/segments + math.pi/8
            verts.append((radius*math.cos(angle)*S,radius*math.sin(angle)*S,z*S))
    for ring in (0,1):
        face = tuple(offset+ring*segments+i for i in range(segments))
        faces.append(face)
        coords = []
        for i in range(segments):
            angle = 2*math.pi*i/segments + math.pi/8
            if kind == 'plate':
                coords.append((.25+.234*math.cos(angle),.758+.224*math.sin(angle)))
            else:
                coords.append((.74+.17*math.cos(angle),.74+.17*math.sin(angle)))
        face_uvs.append(coords)
    for i in range(segments):
        j = (i+1)%segments
        faces.append((offset+i,offset+j,offset+segments+j,offset+segments+i))
        if kind == 'plate':
            u0,u1 = .53+i/segments*.43,.53+(i+1)/segments*.43
            face_uvs.append([(u0,.13),(u1,.13),(u1,.31),(u0,.31)])
        else:
            u0,u1 = .53+i/segments*.43,.53+(i+1)/segments*.43
            face_uvs.append([(u0,.95),(u1,.95),(u1,.54),(u0,.54)])

add_frustum(8,.071,.075,0,-.018,'plate')
add_frustum(6,.021,.019,-.014,-.052,'socket')

def make_mesh(name,vertices,polygons,uvs,material,smooth=False):
    """面ごとのUVを保持し、外向き法線と閉じた形状を検査する。"""
    mesh = bpy.data.meshes.new(name+'_Mesh')
    mesh.from_pydata(vertices,[],polygons)
    mesh.update()
    uv = mesh.uv_layers.new(name='UVMap')
    for polygon,coords in zip(mesh.polygons,uvs):
        polygon.use_smooth = smooth
        for index,coord in zip(polygon.loop_indices,coords):
            uv.data[index].uv = coord
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    assert all(e.is_manifold for e in bm.edges)
    assert all(f.calc_area()>1e-12 for f in bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name,mesh)
    geo.objects.link(obj)
    return obj

fixture = make_mesh('GEO_LampFixture_001',verts,faces,face_uvs,metal)

# 電球の首・膨らみ・先端を三つの輪と上下の極で定義し、丸みと頂点予算を両立する。
bulb_verts = []
bulb_faces = []
bulb_uvs = []
segments = 8
rings = [(.017,-.056),(.034,-.094),(.025,-.127)]
for radius,z in rings:
    for i in range(segments):
        angle = 2*math.pi*i/segments
        bulb_verts.append((radius*math.cos(angle)*S,radius*math.sin(angle)*S,z*S))
bulb_verts.extend([(0,0,-.052*S),(0,0,-.145*S)])
for ring in range(2):
    for i in range(segments):
        j = (i+1)%segments
        bulb_faces.append((ring*segments+i,ring*segments+j,(ring+1)*segments+j,(ring+1)*segments+i))
        u0,u1 = .025+i/segments*.45,.025+(i+1)/segments*.45
        v0,v1 = .435-ring*.17,.435-(ring+1)*.17
        bulb_uvs.append([(u0,v0),(u1,v0),(u1,v1),(u0,v1)])
for i in range(segments):
    j = (i+1)%segments
    u0,u1 = .025+i/segments*.45,.025+(i+1)/segments*.45
    bulb_faces.append((24,j,i))
    bulb_uvs.append([((u0+u1)/2,.46),(u1,.435),(u0,.435)])
    bulb_faces.append((25,16+i,16+j))
    bulb_uvs.append([((u0+u1)/2,.025),(u0,.095),(u1,.095)])
bulb = make_mesh('GEO_LampBulb_001',bulb_verts,bulb_faces,bulb_uvs,glass,smooth=True)
# 輪郭は低ポリのまま、ガラスの反射を丸くつなぐために各輪の傾きに対応する法線を明示する。
# FBXにもこの法線を渡し、読み込み側でスムーズ面の法線が欠落することを防ぐ。
bulb_normals = []
for ring in range(3):
    z = [.65,0,-.65][ring]
    radius = math.sqrt(1-z*z)
    for i in range(segments):
        angle = 2*math.pi*i/segments
        bulb_normals.append((radius*math.cos(angle),radius*math.sin(angle),z))
bulb_normals.extend([(0,0,1),(0,0,-1)])
bulb.data.normals_split_custom_set_from_vertices(bulb_normals)
bulb.data.update()
for obj in (fixture,bulb):
    obj['stage_scale_baked'] = S
    obj['mount_origin'] = '台座の天井側中央。Blender -Z / DirectX -Yへ電球が伸びる。'

bpy.ops.mesh.primitive_cube_add(size=1,location=(0,0,-.0725*S))
collider = bpy.context.object
collider.name = 'COL_BareBulbCeilingLamp_001'
collider.dimensions = (.15*S,.15*S,.145*S)
# 取付面を原点に統一するため、箱の中央位置を頂点へ焼き込み、表示用との位置ずれを防ぐ。
bpy.ops.object.transform_apply(location=True,rotation=False,scale=True)
for collection in list(collider.users_collection):
    collection.objects.unlink(collider)
col.objects.link(collider)
collider.hide_render = True
collider.display_type = 'WIRE'

def export_objects(objects,filename):
    """表示用全体と単純な当たり判定を、相対画像参照付きのFBXへ出力する。"""
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/filename),use_selection=True,
        object_types={'MESH'},axis_forward='-Z',axis_up='Y',apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',use_triangles=False,path_mode='RELATIVE',
        embed_textures=False,bake_anim=False,add_leaf_bones=False)

export_objects([fixture,bulb],'GEO_BareBulbCeilingLamp_001.fbx')
export_objects([collider],'COL_BareBulbCeilingLamp_001.fbx')
collider.hide_set(True)
stats = {obj.name:{'vertices':len(obj.data.vertices),'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons)}
    for obj in (fixture,bulb,collider)}
assert sum(len(obj.data.vertices) for obj in (fixture,bulb))<=200

def aim(obj,target):
    """天井面の下側から、台座と電球の接続を見せる方向へ向ける。"""
    obj.rotation_euler = (Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()

scene.world = bpy.data.worlds.new('LampPreviewWorld')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (.055,.065,.078,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = .55
camera = bpy.data.objects.new('PREVIEW_LampCamera',bpy.data.cameras.new('LampPreviewCamera'))
preview.objects.link(camera)
camera.location = (.57,-.91,-.77)
target = (0,0,-.21)
aim(camera,target)
camera.data.type = 'ORTHO'
camera.data.ortho_scale = .75
camera.data.clip_start = .001
scene.camera = camera
for name,position,power,size in [('Key',(-.6,-.8,-.5),28,.7),('Fill',(.7,-.3,-.1),12,.6),('Rim',(.2,.6,-.3),18,.5)]:
    data = bpy.data.lights.new(name,'AREA')
    data.energy = power
    data.size = size
    light = bpy.data.objects.new('PREVIEW_Lamp_'+name,data)
    preview.objects.link(light)
    light.location = position
    aim(light,target)
scene.render.engine = 'CYCLES'
scene.cycles.samples = 40
scene.cycles.use_denoising = True
scene.render.resolution_x = 1000
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = str(OUT/'preview_lamp_v01.png')
scene.view_settings.view_transform = 'AgX'
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.type = 'MATERIAL'
        space.overlay.show_overlays = False
        space.clip_start = .001
        space.region_3d.view_location = target
        space.region_3d.view_distance = .9
        space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
bpy.ops.object.select_all(action='DESELECT')
fixture.select_set(True)
bulb.select_set(True)
bpy.context.view_layer.objects.active = fixture
image.pack()
image.filepath = '//textures/T_BareBulbCeilingLamp_001.png'
(OUT/'lamp_manifest_v01.json').write_text(json.dumps({'stats':stats,'scale_baked':S,
    'design_dimensions_m':[.15,.15,.145],'bulb_diameter_design_m':.068,
    'mount_origin':'台座の天井側中央','emission_enabled':False,
    'texture':'textures/T_BareBulbCeilingLamp_001.png'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'bare_bulb_ceiling_lamp_v01.blend'),relative_remap=False)
print(json.dumps(stats))
