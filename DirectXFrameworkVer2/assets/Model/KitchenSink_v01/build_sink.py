"""既存家具と同じ縮尺で、収納台付きの古びたキッチンシンクを制作する。"""
import bpy
import bmesh
import json
import math
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
S = json.loads((OUT.parent / 'House_Floorplan_v08/manifest_v08.json').read_text(encoding='utf-8'))['building_matrix'][0][0]
# バックグラウンド専用。開いているユーザーのBlenderシーンには触れない。
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'KitchenSink_v01'
scene.unit_settings.system = 'METRIC'
image = bpy.data.images.load(str(OUT / 'textures/T_KitchenSink_001.png'))
regions = [(0.012, .485, .515, .988), (.515, .988, .515, .988),
           (.012, .485, .012, .485), (.515, .988, .012, .485)]
materials = []
for label, metallic in [('Paint', 0.0), ('Steel', .25)]:
    mat = bpy.data.materials.new('MAT_KitchenSink_' + label + '_001')
    mat.use_nodes = True
    shader = mat.node_tree.nodes['Principled BSDF']
    shader.inputs['Roughness'].default_value = .86 if metallic else .96
    shader.inputs['Metallic'].default_value = metallic
    tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
    tex.image = image
    tex.interpolation = 'Closest'
    mat.node_tree.links.new(tex.outputs['Color'], shader.inputs['Base Color'])
    materials.append(mat)
parts = []


def uv_project(obj, region=0, per_face=None):
    uv = obj.data.uv_layers.active or obj.data.uv_layers.new(name='UVMap')
    for face in obj.data.polygons:
        r = regions[per_face[face.index] if per_face is not None else region]
        dominant = max(range(3), key=lambda axis: abs(face.normal[axis]))
        axes = [axis for axis in range(3) if axis != dominant]
        points = [obj.data.vertices[obj.data.loops[i].vertex_index].co for i in face.loop_indices]
        lo = [min(p[axis] for p in points) for axis in axes]
        spans = [max(p[axis] for p in points) - lo[k] for k, axis in enumerate(axes)]
        # 面の投影先が退化する場合もUVを有限値に保つ。
        spans = [max(value, .00001) for value in spans]
        for li, point in zip(face.loop_indices, points):
            a, b = [(point[axis] - lo[k]) / spans[k] for k, axis in enumerate(axes)]
            uv.data[li].uv = (r[0] + a * (r[1] - r[0]), r[2] + b * (r[3] - r[2]))


def box(name, center, size, region=1, bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        mod = obj.modifiers.new('WornCorner', 'BEVEL')
        mod.width = bevel
        mod.segments = 1
        bpy.ops.object.modifier_apply(modifier=mod.name)
    obj.data.materials.append(materials[1 if region in (0, 3) else 0])
    uv_project(obj, region)
    parts.append(obj)
    return obj


def cylinder(name, center, radius, depth, region=0, sides=8):
    bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=depth, location=center)
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(materials[1])
    uv_project(obj, region)
    parts.append(obj)
    return obj


def octagon(cx, cy, hx, hy, cut, z):
    return [(cx-hx+cut, cy-hy, z), (cx+hx-cut, cy-hy, z),
            (cx+hx, cy-hy+cut, z), (cx+hx, cy+hy-cut, z),
            (cx+hx-cut, cy+hy, z), (cx-hx+cut, cy+hy, z),
            (cx-hx, cy+hy-cut, z), (cx-hx, cy-hy+cut, z)]


def basin():
    rings = [octagon(0, 0, .77, .34, .025, .90),
             octagon(-.32, -.015, .34, .235, .055, .90),
             octagon(-.32, -.015, .315, .21, .052, .887),
             octagon(-.32, -.015, .255, .155, .05, .675)]
    vertices = [p for ring in rings for p in ring]
    faces = []
    face_regions = []
    for level in range(3):
        for i in range(8):
            j = (i + 1) % 8
            faces.append((level*8+i, level*8+j, (level+1)*8+j, (level+1)*8+i))
            face_regions.append(0 if level < 2 else 3)
    faces.append(tuple(range(24, 32)))
    face_regions.append(3)
    mesh = bpy.data.meshes.new('CounterAndBasinMesh')
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new('CounterAndRecessedBasin', mesh)
    scene.collection.objects.link(obj)
    mesh.materials.append(materials[1])
    uv_project(obj, per_face=face_regions)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    # 天板と鉢の裏面を設け、下や横から見ても消えない厚みを持たせる。
    mod = obj.modifiers.new('SheetThickness', 'SOLIDIFY')
    mod.thickness = .012
    mod.offset = -1
    bpy.ops.object.modifier_apply(modifier=mod.name)
    parts.append(obj)


def faucet():
    points = [(-.32, .265, .915), (-.32, .265, 1.09),
              (-.32, .245, 1.17), (-.32, .20, 1.205),
              (-.32, .13, 1.205), (-.32, .075, 1.165),
              (-.32, .055, 1.115)]
    vertices = []
    for index, point in enumerate(points):
        direction = Vector(points[min(index+1, len(points)-1)]) - Vector(points[max(index-1, 0)])
        # 曲がりの接線に直交する断面を作り、管の太さが曲線部でも変わらないようにする。
        tangent = direction.normalized()
        x_axis = Vector((1, 0, 0))
        other = tangent.cross(x_axis).normalized()
        for side in range(8):
            angle = side * math.tau / 8
            vertices.append(Vector(point) + .019 * (math.cos(angle)*x_axis + math.sin(angle)*other))
    faces = []
    for index in range(len(points)-1):
        for side in range(8):
            nxt = (side+1) % 8
            faces.append((index*8+side, index*8+nxt, (index+1)*8+nxt, (index+1)*8+side))
    faces.append(tuple(reversed(range(8))))
    mesh = bpy.data.meshes.new('FaucetTubeMesh')
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new('FaucetTube', mesh)
    scene.collection.objects.link(obj)
    mesh.materials.append(materials[1])
    uv_project(obj, 0)
    parts.append(obj)
    cylinder('SpoutDarkInterior', points[-1], .0155, .0015, 2)


box('ToePlinth', (0, .015, .055), (1.38, .51, .11), 2)
box('CabinetBottom', (0, 0, .13), (1.45, .59, .045), 2)
box('CabinetBack', (0, .28, .49), (1.44, .035, .70))
for x in (-.713, .713):
    box('CabinetSide', (x, 0, .49), (.035, .60, .72), 1, .004)
for x in (-.351, .351):
    box('PaintedDoor', (x, -.309, .475), (.688, .033, .65), 1, .009)
    box('DoorPull', (x * .34, -.342, .69), (.12, .032, .021), 0, .004)
box('FrontTopRail', (0, -.298, .841), (1.43, .035, .044), 1)
basin()
box('Splashback', (0, .33, .97), (1.54, .025, .15), 0, .004)
for index in range(6):
    box('DrainingRib', (.12 + index*.10, -.018, .903), (.012, .46, .006), 0)
cylinder('FaucetFoot', (-.32, .265, .92), .039, .025)
faucet()
for x in (-.47, -.17):
    cylinder('ValveBase', (x, .262, .925), .03, .04)
    box('ValveLever', (x, .255, .951), (.083, .026, .019), 0, .003)
cylinder('DrainPlate', (-.32, -.015, .679), .041, .006, 0, 12)
for index in range(5):
    angle = index * math.tau / 5
    cylinder('DrainPerforation', (-.32+.022*math.cos(angle), -.015+.022*math.sin(angle), .6825), .007, .001, 2, 6)

bpy.ops.object.select_all(action='DESELECT')
for obj in parts:
    obj.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
geo = bpy.context.object
geo.name = 'GEO_KitchenSink_001'
scene.cursor.location = (0, 0, 0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
for vertex in geo.data.vertices:
    vertex.co *= S
geo.data.update()
geo['stage_scale_baked'] = S
geo['design_counter_height'] = .90
col = box('COL_KitchenSink_001', (0, 0, .45*S), (1.54*S, .68*S, .90*S), 0)
scene.cursor.location = (0, 0, 0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.hide_render = True
col.display_type = 'WIRE'
bpy.context.view_layer.update()
stats = {}
for obj in (geo, col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT / (obj.name+'.fbx')), use_selection=True,
        object_types={'MESH'}, axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', use_triangles=True, path_mode='RELATIVE',
        embed_textures=False, bake_anim=False, add_leaf_bones=False)
    stats[obj.name] = {'vertices':len(obj.data.vertices),
        'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),
        'dimensions_blender_xyz':list(obj.dimensions)}
col.hide_set(True)
scene.world = bpy.data.worlds.new('PreviewWorld')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (.11, .115, .12, 1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = .45
target = Vector((0, 0, 1.65))
camera = bpy.data.objects.new('PREVIEW_Camera', bpy.data.cameras.new('PREVIEW_Camera'))
scene.collection.objects.link(camera)
camera.location = (6, -9, 7.7)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 6.4
scene.camera = camera
for name, pos, power in [('Key',(-4,-5,8),1150),('Fill',(5,2,7),950)]:
    data = bpy.data.lights.new('PREVIEW_'+name, 'AREA')
    data.energy = power
    data.size = 5
    obj = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (target-obj.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine = 'CYCLES'
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.resolution_x = 1100
scene.render.resolution_y = 950
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.shading.type = 'MATERIAL'
            space.overlay.show_overlays = False
            space.region_3d.view_location = target
            space.region_3d.view_distance = 8
            space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version = 0
# 保存先が未設定の状態で相対画像パスが別ディレクトリへ再解釈されないよう絶対参照で保存する。
image.filepath = str(OUT / 'textures/T_KitchenSink_001.png')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'kitchen_sink_v01.blend'))
image.filepath = '//textures/T_KitchenSink_001.png'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'kitchen_sink_v01.blend'))
scene.render.filepath = str(OUT / 'preview_kitchen_sink_v01.png')
bpy.ops.render.render(write_still=True)
(OUT / 'sink_manifest_v01.json').write_text(json.dumps({'scale_baked':S,
    'design_dimensions':{'width':1.54,'depth':.68,'counter_height':.90,'height_with_faucet':1.225},
    'origin':'床面中央','front':'Blender -Y','stats':stats}, ensure_ascii=False, indent=2), encoding='utf-8')
print('SINK_COMPLETE', json.dumps(stats))
