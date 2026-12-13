"""壁面を原点とした、汚れた金属シェード付きのローポリ照明を制作する。"""
import bpy
import bmesh
import math
import json
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
S = 2.9806246757507324
assert bpy.app.background, '既存の編集内容を保護するため別プロセスで実行する。'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'WallBracketLamp_v01'
scene.unit_settings.system = 'METRIC'
asset = bpy.data.collections.new('WallBracketLamp_ASSET')
preview = bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
image = bpy.data.images.load(str(OUT/'textures/T_WallBracketLamp_001.png'))

def material(name,roughness,specular):
    """既存照明の画像を共用し、金属・琺瑯・ガラスの反射だけを分ける。"""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes['Principled BSDF']
    shader.inputs['Roughness'].default_value = roughness
    shader.inputs['Specular IOR Level'].default_value = specular
    node = mat.node_tree.nodes.new('ShaderNodeTexImage')
    node.image = image
    node.interpolation = 'Closest'
    mat.node_tree.links.new(node.outputs['Color'],shader.inputs['Base Color'])
    return mat

metal = material('MAT_WallLamp_GrimyMetal_001',.95,.06)
enamel = material('MAT_WallLamp_DirtyEnamel_001',.89,.1)
glass = material('MAT_WallLamp_FrostedBulb_001',.8,.14)
regions = {'metal':(.53,.97,.035,.45),'enamel':(.025,.475,.025,.46),'socket':(.53,.97,.54,.96)}
vertices, faces, uvs, materials = [], [], [], []

def face(indices,kind='metal',coords=None):
    """面ごとのUVをアトラス内へ収め、隣の素材がにじむ余白を避ける。"""
    faces.append(tuple(indices))
    rect = regions[kind]
    if coords is None:
        coords = [(0,0),(1,0),(1,1),(0,1)]
    uvs.append([(rect[0]+u*(rect[1]-rect[0]),rect[2]+v*(rect[3]-rect[2])) for u,v in coords])
    materials.append(1 if kind=='enamel' else 0)

# 壁側の裏面は設置時に見えないため省き、輪郭を担うシェードへ頂点予算を配分する。
vertices.extend([(-.037,-.018,-.085),(.037,-.018,-.085),(.037,-.018,.085),(-.037,-.018,.085),
                 (-.037,0,-.085),(.037,0,-.085),(.037,0,.085),(-.037,0,.085)])
for indices in [(0,1,2,3),(4,5,1,0),(5,6,2,1),(6,7,3,2),(7,4,0,3)]:
    face(indices)

# アームの各断面を曲線の接線へ直交させ、曲がり目でも太さを保った角パイプにする。
path = [Vector((0,-.012,.045)),Vector((0,-.17,.13)),Vector((0,-.22,.10))]
offset = len(vertices)
for i,center in enumerate(path):
    tangent = path[min(i+1,2)]-path[max(i-1,0)]
    tangent.normalize()
    # 接線と横軸の外積は断面のもう一方の軸を表す。単位化して断面寸法の縮みを防ぐ。
    transverse = tangent.cross(Vector((1,0,0))).normalized()
    for dx,dv in [(-1,-1),(1,-1),(1,1),(-1,1)]:
        vertices.append(tuple(center+Vector((dx*.010,0,0))+transverse*(dv*.010)))
for ring in range(2):
    for i in range(4):
        j = (i+1)%4
        face([offset+ring*4+i,offset+ring*4+j,offset+(ring+1)*4+j,offset+(ring+1)*4+i])
# アーム両端は台座・ソケットに隠れるので端面を省き、重なった面のちらつきも避ける。

offset = len(vertices)
for z in (.104,.037):
    for x,y in [(-.021,-.241),(.021,-.241),(.021,-.199),(-.021,-.199)]:
        vertices.append((x,y,z))
for i in range(4):
    j=(i+1)%4
    face([offset+i,offset+j,offset+4+j,offset+4+i],'socket')

# 薄いシェードの外側・内側・縁を別の面で表し、裏から見ても面が消えない形にする。
# 上端の穴はソケットに隠れる。閉じる面を足さず、表示用全体を200頂点へ収める。
offset = len(vertices)
# 内側の縁を外側より下へ置き、円錐面同士が交差して白い内面が外側へ飛び出すのを防ぐ。
rings = [(.036,.069),(.145,-.003),(.028,.064),(.141,-.005)]
for radius,z in rings:
    for i in range(6):
        angle = 2*math.pi*i/6 + math.pi/6
        vertices.append((radius*math.cos(angle),-.22+radius*math.sin(angle),z))
for i in range(6):
    j=(i+1)%6
    band=[(i/6,1),(j/6 if j else 1,1),(j/6 if j else 1,0),(i/6,0)]
    face([offset+i,offset+j,offset+6+j,offset+6+i],'metal',band)
    face([offset+12+j,offset+12+i,offset+18+i,offset+18+j],'enamel',[(1,1),(0,1),(0,0),(1,0)])
    face([offset+6+i,offset+6+j,offset+18+j,offset+18+i],'metal')

def create_mesh(name,points,polygons,coords,slots,material_slots,collection):
    """法線の向きと面積を検査し、面境界で分かれるUVを保持する。"""
    mesh = bpy.data.meshes.new(name+'_Mesh')
    mesh.from_pydata([tuple(v*S for v in p) for p in points],[],polygons)
    for mat in material_slots:
        mesh.materials.append(mat)
    uv = mesh.uv_layers.new(name='UVMap')
    for polygon,values,index in zip(mesh.polygons,coords,slots):
        polygon.material_index=index
        for loop,coord in zip(polygon.loop_indices,values):
            uv.data[loop].uv=coord
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    assert all(f.calc_area()>1e-12 for f in bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    collection.objects.link(obj)
    return obj

fixture=create_mesh('GEO_WallLampFixture_001',vertices,faces,uvs,materials,[metal,enamel],asset)
# 開放シェードの内側には中心へ向く法線が必要なので、再計算結果に依存せず向きを検査する。
for polygon in fixture.data.polygons:
    if polygon.material_index==1:
        center=polygon.center
        radial=Vector((center.x,center.y+.22*S,0))
        # 内面が外向きなら反転し、下から見た琺瑯が描画されるようにする。
        if polygon.normal.dot(radial)>0:
            polygon.flip()
fixture.data.update()

bulb_vertices=[]
for radius,z in [(.016,.040),(.032,-.039)]:
    for i in range(6):
        angle=2*math.pi*i/6
        bulb_vertices.append((radius*math.cos(angle),-.22+radius*math.sin(angle),z))
bulb_vertices.extend([(0,-.22,.046),(0,-.22,-.061)])
bulb_faces,bulb_uv=[],[]
for i in range(6):
    j=(i+1)%6
    u0,u1=.025+i/6*.45,.025+(i+1)/6*.45
    bulb_faces.extend([(i,j,6+j,6+i),(12,j,i),(13,6+i,6+j)])
    bulb_uv.extend([[(u0,.44),(u1,.44),(u1,.10),(u0,.10)],
                    [((u0+u1)/2,.46),(u1,.44),(u0,.44)],
                    [((u0+u1)/2,.025),(u0,.10),(u1,.10)]])
bulb=create_mesh('GEO_WallLampBulb_001',bulb_vertices,bulb_faces,bulb_uv,[0]*18,[glass],asset)
for polygon in bulb.data.polygons:
    polygon.use_smooth=True
# 小さな電球は法線をつないでガラス感を残し、輪郭そのものは六角形のままにする。
normals=[]
for z in (.65,-.25):
    radius=math.sqrt(1-z*z)
    for i in range(6):
        angle=2*math.pi*i/6
        normals.append((radius*math.cos(angle),radius*math.sin(angle),z))
normals.extend([(0,0,1),(0,0,-1)])
bulb.data.normals_split_custom_set_from_vertices(normals)
bulb.data.update()
assert len(fixture.data.loops)+len(bulb.data.loops)==200
for obj in (fixture,bulb):
    obj['scale_baked']=S
    obj['mount_origin_ja']='壁側台座中央。Blender -Yへ張り出し、電球は-Z向き。'

# 小型の固定照明は全体を覆う一つの箱で近似し、衝突用の面数を抑える。
all_points=vertices+bulb_vertices
low=[min(v[a] for v in all_points) for a in range(3)]
high=[max(v[a] for v in all_points) for a in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((low[a]+high[a])*.5*S for a in range(3)))
col=bpy.context.object
col.name='COL_WallBracketLamp_001'
col.dimensions=tuple((high[a]-low[a])*S for a in range(3))
bpy.ops.object.transform_apply(location=True,rotation=False,scale=True)
for collection in list(col.users_collection):
    collection.objects.unlink(col)
asset.objects.link(col)
col.hide_render=True
col.display_type='WIRE'

def export_objects(objects,filename):
    """取付原点と相対テクスチャ参照を保ってDirectX用FBXを書き出す。"""
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/filename),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

export_objects([fixture,bulb],'GEO_WallBracketLamp_001.fbx')
export_objects([col],'COL_WallBracketLamp_001.fbx')
col.hide_set(True)
stats={obj.name:{'vertices':len(obj.data.vertices),'polygon_corners':len(obj.data.loops),
    'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons)} for obj in (fixture,bulb,col)}
scene.world=bpy.data.worlds.new('WallLampPreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.085,.105,.12,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.55
target=Vector((0,-.48,.015))

def aim(obj):
    """シェードの下面と壁面の取付部が同時に見える方向へ向ける。"""
    obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler()

camera=bpy.data.objects.new('PREVIEW_WallLampCamera',bpy.data.cameras.new('PREVIEW_WallLampCamera'))
preview.objects.link(camera)
camera.location=(1.10,-2.1,-.47)
aim(camera)
camera.data.type='ORTHO'
camera.data.ortho_scale=1.40
camera.data.clip_start=.001
scene.camera=camera
for name,pos,energy,size in [('Key',(-1,-1.6,1.8),100,1.2),('Fill',(1,-1.2,-.2),40,.8),('Rim',(-.7,.3,1),65,1)]:
    light=bpy.data.lights.new('PREVIEW_'+name,'AREA')
    light.energy=energy
    light.size=size
    obj=bpy.data.objects.new(light.name,light)
    preview.objects.link(obj)
    obj.location=pos
    aim(obj)
wall_mesh=bpy.data.meshes.new('PREVIEW_WallMesh')
wall_mesh.from_pydata([(-5,.006,-5),(5,.006,-5),(5,.006,5),(-5,.006,5)],[],[(0,1,2,3)])
wall=bpy.data.objects.new('PREVIEW_Wall',wall_mesh)
preview.objects.link(wall)
wall_mat=bpy.data.materials.new('PREVIEW_WallMaterial')
wall_mat.diffuse_color=(.07,.083,.075,1)
wall.data.materials.append(wall_mat)
wall.hide_set(True)
scene.render.engine='CYCLES'
scene.cycles.samples=40
scene.cycles.use_denoising=True
scene.render.resolution_x=1100
scene.render.resolution_y=1100
scene.render.resolution_percentage=100
scene.render.filepath=str(OUT/'preview_wall_lamp_v01.png')
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.overlay.show_overlays=False
            space.clip_start=.001
            space.region_3d.view_location=target
            space.region_3d.view_distance=1.8
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective='ORTHO'
bpy.ops.object.select_all(action='DESELECT')
fixture.select_set(True)
bulb.select_set(True)
bpy.context.view_layer.objects.active=fixture
image.pack()
image.filepath='//textures/T_WallBracketLamp_001.png'
(OUT/'lamp_manifest_v01.json').write_text(json.dumps({'stats':stats,'scale_baked':S,
    'design_bounds_xyz_m':[low,high],'bulb_center_blender':[0,-.22*S,-.017*S],
    'mount_origin_ja':'壁側の台座中央。Blender -Y方向へ張り出す。','emission_enabled':False,
    'texture_source':'BareBulbCeilingLamp_v01'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'wall_bracket_lamp_v01.blend'))
bpy.ops.render.render(write_still=True)
print('WALL_LAMP_COMPLETE',json.dumps(stats))
