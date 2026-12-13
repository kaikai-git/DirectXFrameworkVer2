"""冷蔵庫とベッドをローポリのゲーム用メッシュとして作成する。"""
import bpy
import json
import math
import random
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
STAGE = OUT.parent / 'House_Floorplan_v08'
manifest = json.loads((STAGE / 'manifest_v08.json').read_text(encoding='utf-8'))
SCALE = manifest['building_matrix'][0][0]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'HouseFurniture_v01'
scene.unit_settings.system = 'METRIC'
random.seed(41)


def create_material(name, image_name, low_resolution_path):
    image = bpy.data.images.load(str(OUT / 'textures' / image_name), check_existing=False)
    # nearest filteringで使うため、ゲーム用の低解像度画像へ縮小して細かなノイズをまとめる。
    image.scale(192, 192)
    image.filepath_raw = str(OUT / 'textures' / low_resolution_path)
    image.file_format = 'PNG'
    image.save()
    image.filepath = str(OUT / 'textures' / low_resolution_path)
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = 0.94
    shader.inputs['Specular IOR Level'].default_value = 0.12
    texture = material.node_tree.nodes.new('ShaderNodeTexImage')
    texture.image = image
    texture.interpolation = 'Closest'
    material.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])
    return material


fridge_mat = create_material('MAT_BloodyFridge_001', 'T_BloodyFridge_v01.png', 'T_BloodyFridge_v01.png')
bed_mat = create_material('MAT_DirtyBed_001', 'T_DirtyBed_v01.png', 'T_DirtyBed_v01.png')


def set_box_uv(obj, region, bounds, design_size):
    uv_layer = obj.data.uv_layers.active or obj.data.uv_layers.new(name='UVMap')
    width, depth, height = design_size
    u0, u1, v0, v1 = bounds
    for polygon in obj.data.polygons:
        for loop_index in polygon.loop_indices:
            vertex = obj.data.vertices[obj.data.loops[loop_index].vertex_index].co
            if region in ('front_low', 'front_high') and polygon.normal.y < -0.9:
                u = (vertex.x / width + 0.5)
                v = (vertex.z / height + 0.5)
                uv_layer.data[loop_index].uv = (u0 + u * (u1 - u0), v0 + v * (v1 - v0))
            elif region == 'fabric' and polygon.normal.z > 0.9:
                u = vertex.x / width + 0.5
                v = vertex.y / depth + 0.5
                uv_layer.data[loop_index].uv = (u0 + u * (u1 - u0), v0 + v * (v1 - v0))
            else:
                axis_a = 0 if abs(polygon.normal.y) > 0.9 else 1
                axis_b = 2 if abs(polygon.normal.y) > 0.9 else 1
                u = (vertex[axis_a] / max(width, depth) + 0.5) % 1.0
                v = (vertex[axis_b] / height + 0.5) % 1.0
                uv_layer.data[loop_index].uv = (u0 + u * (u1 - u0), v0 + v * (v1 - v0))


def make_box(name, location, dimensions, material, region, bounds, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        modifier = obj.modifiers.new('Worn edges', 'BEVEL')
        modifier.width = bevel
        modifier.segments = 1
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    obj.data.materials.append(material)
    set_box_uv(obj, region, bounds, dimensions)
    return obj


def join_as_asset(objects, name, asset_kind):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    asset = bpy.context.object
    asset.name = name
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    for vertex in asset.data.vertices:
        vertex.co *= SCALE
    asset.data.update()
    asset['asset_role'] = asset_kind
    asset['stage_scale_baked'] = SCALE
    bpy.context.view_layer.update()
    return asset


def build_fridge():
    parts = []
    side_uv = (0.675, 0.995, 0.27, 0.985)
    metal_uv = (0.675, 0.995, 0.015, 0.235)
    front_low_uv = (0.008, 0.655, 0.012, 0.755)
    front_high_uv = (0.008, 0.655, 0.765, 0.99)
    parts.append(make_box('FridgeCabinet', (0.0, 0.0, 0.94), (0.84, 0.72, 1.86), fridge_mat, 'side', side_uv, 0.022))
    # 扉を上下で分け、テクスチャの境界線と実際の冷凍室の隙間をそろえる。
    parts.append(make_box('LowerDoor', (0.0, -0.377, 0.74), (0.81, 0.052, 1.42), fridge_mat, 'front_low', front_low_uv, 0.012))
    parts.append(make_box('FreezerDoor', (0.0, -0.377, 1.68), (0.81, 0.052, 0.42), fridge_mat, 'front_high', front_high_uv, 0.012))
    parts.append(make_box('DoorHandle', (0.16, -0.412, 1.62), (0.26, 0.034, 0.046), fridge_mat, 'metal', metal_uv, 0.01))
    parts.append(make_box('FreezerHandle', (0.16, -0.412, 1.42), (0.22, 0.034, 0.038), fridge_mat, 'metal', metal_uv, 0.008))
    for x in (-0.29, 0.29):
        for y in (-0.25, 0.25):
            parts.append(make_box('Foot', (x, y, 0.035), (0.12, 0.13, 0.07), fridge_mat, 'metal', metal_uv, 0.012))
    asset = join_as_asset(parts, 'GEO_BloodyFridge_001', '描画用')
    collider = make_box('COL_BloodyFridge_001', (0.0, 0.0, 0.975), (0.86, 0.76, 1.95), fridge_mat, 'side', side_uv)
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
    bpy.context.view_layer.objects.active = collider
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    for vertex in collider.data.vertices:
        vertex.co *= SCALE
    collider.data.update()
    collider.hide_render = True
    collider.hide_set(True)
    collider.display_type = 'WIRE'
    return asset, collider


def make_quilt(material):
    x_count, y_count = 5, 7
    width, length = 1.34, 1.66
    vertices, faces = [], []
    for y_index in range(y_count + 1):
        y = -0.91 + length * y_index / y_count
        for x_index in range(x_count + 1):
            x = -width * 0.5 + width * x_index / x_count
            broad_fold = 0.018 * math.sin(y_index * 1.4 + x_index * 0.8)
            edge_drop = 0.025 if x_index in (0, x_count) or y_index in (0, y_count) else 0.0
            vertices.append((x, y, 0.665 + broad_fold - edge_drop + random.uniform(-0.008, 0.008)))
    for y_index in range(y_count):
        for x_index in range(x_count):
            a = y_index * (x_count + 1) + x_index
            faces.append((a, a + 1, a + x_count + 2, a + x_count + 1))
    mesh = bpy.data.meshes.new('DirtyQuiltMesh')
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(material)
    obj = bpy.data.objects.new('Quilt', mesh)
    bpy.context.collection.objects.link(obj)
    uv_layer = mesh.uv_layers.new(name='UVMap')
    for polygon in mesh.polygons:
        for loop_index in polygon.loop_indices:
            vertex = mesh.vertices[mesh.loops[loop_index].vertex_index].co
            u = (vertex.x / width + 0.5)
            v = (vertex.y + 0.91) / length
            uv_layer.data[loop_index].uv = (0.008 + u * 0.647, 0.01 + v * 0.98)
    return obj


def build_bed():
    parts = []
    fabric_uv = (0.008, 0.655, 0.01, 0.99)
    wood_uv = (0.675, 0.995, 0.01, 0.99)
    parts.append(make_box('Mattress', (0.0, 0.0, 0.50), (1.42, 1.98, 0.25), bed_mat, 'fabric', fabric_uv, 0.035))
    parts.append(make_box('Headboard', (0.0, 1.01, 0.60), (1.58, 0.10, 0.84), bed_mat, 'wood', wood_uv, 0.045))
    parts.append(make_box('Footboard', (0.0, -1.01, 0.39), (1.54, 0.10, 0.42), bed_mat, 'wood', wood_uv, 0.025))
    for x in (-0.71, 0.71):
        parts.append(make_box('SideRail', (x, 0.0, 0.35), (0.12, 1.92, 0.24), bed_mat, 'wood', wood_uv, 0.018))
    for x in (-0.70, 0.70):
        for y in (-0.91, 0.91):
            parts.append(make_box('BedLeg', (x, y, 0.18), (0.15, 0.15, 0.36), bed_mat, 'wood', wood_uv, 0.015))
    parts.append(make_quilt(bed_mat))
    parts.append(make_box('Pillow', (0.0, 0.73, 0.69), (0.60, 0.38, 0.12), bed_mat, 'fabric', fabric_uv, 0.04))
    asset = join_as_asset(parts, 'GEO_DirtyBed_001', '描画用')
    collider = make_box('COL_DirtyBed_001', (0.0, 0.0, 0.43), (1.56, 2.10, 0.86), bed_mat, 'fabric', fabric_uv)
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
    bpy.context.view_layer.objects.active = collider
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    for vertex in collider.data.vertices:
        vertex.co *= SCALE
    collider.data.update()
    collider.hide_render = True
    collider.hide_set(True)
    collider.display_type = 'WIRE'
    return asset, collider


def export_asset(obj, filename):
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=str(OUT / filename), use_selection=True, object_types={'MESH'},
        axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', use_triangles=True,
        path_mode='RELATIVE', embed_textures=False, bake_anim=False, add_leaf_bones=False)


fridge, fridge_col = build_fridge()
bed, bed_col = build_bed()
bpy.context.view_layer.update()
stats = {}
for obj in (fridge, bed, fridge_col, bed_col):
    stats[obj.name] = {
        'vertices': len(obj.data.vertices),
        'triangles': sum(len(poly.vertices) - 2 for poly in obj.data.polygons),
        'dimensions': [round(value, 4) for value in obj.dimensions],
    }
for obj in (fridge, bed, fridge_col, bed_col):
    export_asset(obj, obj.name + '.fbx')

# 単体FBXの原点は維持したまま、Blender確認用シーンでは2点を並べて表示する。
fridge.location.x = -3.0
bed.location.x = 1.0
fridge_col.location.x = -3.0
bed_col.location.x = 1.0
fridge_col.hide_set(True)
bed_col.hide_set(True)
scene.world = bpy.data.worlds.new('FurniturePreviewWorld')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (0.018, 0.016, 0.014, 1.0)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = 0.32
target = Vector((0.0, 0.0, 2.2))
camera_data = bpy.data.cameras.new('PREVIEW_HouseFurniture')
camera = bpy.data.objects.new('PREVIEW_HouseFurniture', camera_data)
scene.collection.objects.link(camera)
camera.location = (8.0, -12.0, 8.0)
camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 10.0
scene.camera = camera
for name, location, energy, size in (
    ('KeyLight', (-3.0, -5.0, 9.0), 1350.0, 6.0),
    ('FillLight', (5.0, 3.0, 7.0), 900.0, 5.0),
):
    light_data = bpy.data.lights.new(name, 'AREA')
    light_data.energy = energy
    light_data.shape = 'DISK'
    light_data.size = size
    light = bpy.data.objects.new(name, light_data)
    scene.collection.objects.link(light)
    light.location = location
    light.rotation_euler = (target - light.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.engine = 'CYCLES'
scene.cycles.samples = 20
scene.cycles.use_denoising = True
scene.render.resolution_x = 1200
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            area.spaces.active.shading.type = 'MATERIAL'
            area.spaces.active.region_3d.view_location = target
            area.spaces.active.region_3d.view_distance = 11.5
            area.spaces.active.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
            area.spaces.active.region_3d.view_perspective = 'ORTHO'
scene.render.filepath = str(OUT / 'preview_house_furniture_v01.png')
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'house_furniture_v01.blend'))
bpy.ops.render.render(write_still=True)
(OUT / 'furniture_manifest_v01.json').write_text(json.dumps({
    'version': 'v01', 'stage_scale_baked': SCALE, 'stats': stats,
    'assets': {
        'refrigerator': {'render': 'GEO_BloodyFridge_001.fbx', 'collision': 'COL_BloodyFridge_001.fbx', 'texture': 'textures/T_BloodyFridge_v01.png'},
        'bed': {'render': 'GEO_DirtyBed_001.fbx', 'collision': 'COL_DirtyBed_001.fbx', 'texture': 'textures/T_DirtyBed_v01.png'},
    },
}, ensure_ascii=False, indent=2), encoding='utf-8')
print('HOUSE_FURNITURE_V01_COMPLETE', json.dumps(stats, ensure_ascii=False))
