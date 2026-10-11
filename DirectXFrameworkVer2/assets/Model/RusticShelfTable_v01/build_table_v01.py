"""参照画像を基に、棚付き木製テーブルと単純な別コリジョンを作る。"""
import bpy
import json
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
S = 2.9806246757507324
assert bpy.app.background, '既存の作業を保護するためバックグラウンドで実行する'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'RusticShelfTable_v01'
scene.unit_settings.system = 'METRIC'
texture = bpy.data.images.load(str(OUT / 'textures/T_RusticShelfTable_001.png'))
mat = bpy.data.materials.new('MAT_RusticShelfTable_001')
mat.use_nodes = True
mat.diffuse_color = (1, 1, 1, 1)
shader = mat.node_tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value = 0.88
shader.inputs['Specular IOR Level'].default_value = 0.16
tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = texture
tex.interpolation = 'Linear'
mat.node_tree.links.new(tex.outputs['Color'], shader.inputs['Base Color'])
verts, faces, face_uvs = [], [], []
pool = {}
# 上半分は天板、左下は横木、右下は脚用の縦木目。
regions = [(0.007, 0.993, 0.507, 0.993), (0.01, 0.49, 0.01, 0.49), (0.51, 0.99, 0.01, 0.49)]

def face(points, region=1, uv=None):
    indices = []
    for p in points:
        key = tuple(round(v, 7) for v in p)
        if key not in pool:
            pool[key] = len(verts)
            verts.append(tuple(v * S for v in key))
        indices.append(pool[key])
    faces.append(indices)
    u0, u1, v0, v1 = regions[region]
    coords = uv or [(0, 0), (1, 0), (1, 1), (0, 1)]
    face_uvs.append([(u0 + u * (u1 - u0), v0 + v * (v1 - v0)) for u, v in coords])

def box(center, size, sides, region=1, uv=None):
    x, y, z = center
    a, b, c = [v / 2 for v in size]
    points = [(x-a,y-b,z-c),(x+a,y-b,z-c),(x+a,y+b,z-c),(x-a,y+b,z-c),
              (x-a,y-b,z+c),(x+a,y-b,z+c),(x+a,y+b,z+c),(x-a,y+b,z+c)]
    lookup = {'front':(0,1,5,4), 'right':(1,2,6,5), 'back':(2,3,7,6),
              'left':(3,0,4,7), 'top':(4,5,6,7), 'bottom':(3,2,1,0)}
    for side in sides:
        face([points[i] for i in lookup[side]], region, uv)

# 天板は裏面も残し、縁の厚みを側面から確認できるようにする。
box((0,0,.725),(1.35,.85,.05),['top'],0)
box((0,0,.725),(1.35,.85,.05),['bottom'],1)
box((0,0,.725),(1.35,.85,.05),['front','right','back','left'],1,
    [(0,.30),(1,.30),(1,.39),(0,.39)])

# 接地面と天板に覆われる脚の端面だけを省く。脚は外側へ僅かに開いて重さを支える。
for x in (-.535,.535):
    for y in (-.31,.31):
        points = [(x+dx*.0425,y+dy*.0425,0) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        points += [(x*.98+dx*.05,y*.98+dy*.05,.70) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        for i in range(4):
            j = (i+1)%4
            u = .10 + .18*i
            face([points[i],points[j],points[j+4],points[i+4]],2,
                 [(u,0),(u+.16,0),(u+.16,1),(u,1)])

# 棚板の両端は横桟内部に入り、横桟の端は脚内部に収まるため端面を省ける。
for i, x in enumerate((-.446,-.223,0,.223,.446)):
    start = .055 + .15*i
    uv = [(0,start),(1,start),(1,start+.12),(0,start+.12)]
    box((x,0,.2075),(.188,.60,.025),['top','bottom'],1,
        [(0,start),(0,start+.12),(1,start+.12),(1,start)])
    box((x,0,.2075),(.188,.60,.025),['left','right'],1,uv)
for y in (-.30,.30):
    box((0,y,.1875),(1.07,.08,.065),['front','back','top','bottom'],1,
        [(0,.61),(1,.61),(1,.73),(0,.73)])

mesh = bpy.data.meshes.new('RusticShelfTableMesh_001')
mesh.from_pydata(verts, [], faces)
mesh.update()
mesh.materials.append(mat)
uv_layer = mesh.uv_layers.new(name='UVMap')
for poly, coords in zip(mesh.polygons, face_uvs):
    for loop, coord in zip(poly.loop_indices, coords):
        uv_layer.data[loop].uv = coord
assert len(mesh.vertices) <= 200
assert len(mesh.loops) <= 200, len(mesh.loops)
geo = bpy.data.objects.new('GEO_RusticShelfTable_001', mesh)
scene.collection.objects.link(geo)
geo['scale_baked'] = S
geo['design_dimensions_m'] = [1.35,.85,.75]

# 棚板の隙間は当たり判定に含めず、六つの箱で脚・棚・天板を表す。
parts = []
shapes = [((0,0,.725),(1.35,.85,.05)), ((0,0,.19),(1.15,.70,.09))]
for x in (-.535,.535):
    for y in (-.31,.31):
        shapes.append(((x,y,.35),(.105,.105,.70)))
for center, size in shapes:
    bpy.ops.mesh.primitive_cube_add(size=1, location=tuple(v*S for v in center))
    part = bpy.context.object
    part.dimensions = tuple(v*S for v in size)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    parts.append(part)
bpy.ops.object.select_all(action='DESELECT')
for part in parts:
    part.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
col = bpy.context.object
col.name = 'COL_RusticShelfTable_001'
scene.cursor.location = (0,0,0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.hide_render = True
col.display_type = 'WIRE'
bpy.context.view_layer.update()
stats = {}
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')), use_selection=True,
        object_types={'MESH'}, axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', use_triangles=False, path_mode='RELATIVE',
        embed_textures=False, bake_anim=False, add_leaf_bones=False)
    stats[obj.name] = {'vertices':len(obj.data.vertices), 'polygon_corners':len(obj.data.loops),
        'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),
        'dimensions_blender_xyz':list(obj.dimensions)}
col.hide_set(True)
bpy.ops.object.select_all(action='DESELECT')
geo.select_set(True)
bpy.context.view_layer.objects.active = geo
scene.world = bpy.data.worlds.new('PreviewWorld')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (.14,.16,.18,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = .45
target = Vector((0,0,.37*S))
camera = bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
scene.collection.objects.link(camera)
camera.location = (4.8,-6.8,4.6)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 5.8
scene.camera = camera
for label,pos,power,size in [('Key',(-3,-4,7),850,5),('Fill',(5,-1,4),550,4),('Rim',(1,4,6),700,3)]:
    light = bpy.data.lights.new('PREVIEW_'+label,'AREA')
    light.energy, light.size = power, size
    obj = bpy.data.objects.new(light.name,light)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (target-obj.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 1100, 950
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.shading.type = 'MATERIAL'
            space.overlay.show_overlays = False
            space.region_3d.view_location = target
            space.region_3d.view_distance = 7.8
            space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
texture.filepath = '//textures/T_RusticShelfTable_001.png'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'rustic_shelf_table_v01.blend'))
scene.render.filepath = str(OUT/'preview_rustic_shelf_table_v01.png')
bpy.ops.render.render(write_still=True)
(OUT/'table_manifest_v01.json').write_text(json.dumps({'scale_baked':S,
    'design_dimensions_m':[1.35,.85,.75], 'stats':stats},indent=2),encoding='utf-8')
print('TABLE_COMPLETE',json.dumps(stats))
