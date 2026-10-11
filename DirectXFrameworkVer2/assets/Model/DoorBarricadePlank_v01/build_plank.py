"""既存ドアの画像と縮尺を共有する、取り外し用の封鎖板を作成する。"""
import bpy
import bmesh
import json
import math
import shutil
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
SOURCE = OUT.parent / 'HouseDoor_v01'
S = json.loads((SOURCE / 'door_manifest_v01.json').read_text(encoding='utf8'))['scale_baked']
assert not (OUT / 'door_barricade_plank_v01.blend').exists()
(OUT / 'textures').mkdir(exist_ok=True)
shutil.copy2(SOURCE / 'textures/T_HouseDoor_v01.png', OUT / 'textures/T_Plank_WornWood_001.png')
scene = bpy.data.scenes.new('DoorBarricadePlank_v01')
bpy.context.window.scene = scene
scene.unit_settings.system = 'METRIC'
geo = bpy.data.collections.new('GEO_Plank')
col = bpy.data.collections.new('COL_Plank')
preview = bpy.data.collections.new('PREVIEW_Only')
for collection in (geo, col, preview):
    scene.collection.children.link(collection)

image = bpy.data.images.load(str(OUT / 'textures/T_Plank_WornWood_001.png'), check_existing=False)
material = bpy.data.materials.new('MAT_Plank_WornWood_001')
material.use_nodes = True
shader = material.node_tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value = .96
shader.inputs['Specular IOR Level'].default_value = .05
texture = material.node_tree.nodes.new('ShaderNodeTexImage')
texture.image = image
texture.interpolation = 'Closest'
material.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])

# 長手方向の稜線だけを面取りし、輪郭の摩耗を少ない頂点で表す。
section = [(-.011, -.095), (.011, -.095), (.014, -.092), (.014, .092),
           (.011, .095), (-.011, .095), (-.014, .092), (-.014, -.092)]
vertices = []
for end in (-1, 1):
    for y, z in section:
        x = end * .775 + (.045 if end < 0 else -.075) * z
        vertices.append((x * S, y * S, z * S))
faces = [tuple(reversed(range(8))), tuple(range(8, 16))]
faces.extend((i, (i + 1) % 8, (i + 1) % 8 + 8, i + 8) for i in range(8))
mesh = bpy.data.meshes.new('Plank_BevelledTimber')
mesh.from_pydata(vertices, [], faces)
mesh.update()
board = bpy.data.objects.new('GEO_DoorBarricadePlank_001', mesh)
geo.objects.link(board)
mesh.materials.append(material)
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
uv = mesh.uv_layers.new(name='UVMap')
for polygon in mesh.polygons:
    for index in polygon.loop_indices:
        co = mesh.vertices[mesh.loops[index].vertex_index].co / S
        # アトラスの無地木材領域を横向きに割り当て、板の長さに沿って木目を通す。
        u = .706 + (co.z + .095) / .19 * .255
        v = .55 + (co.x + .79) / 1.58 * .43
        if abs(polygon.normal.z) > .8:
            u = .73 + (co.y + .014) / .028 * .12
        if abs(polygon.normal.x) > .8:
            v = .60 + (co.y + .014) / .028 * .075
        uv.data[index].uv = (u, v)

parts = [board]
for n, (x, z) in enumerate([(-.698, -.047), (-.682, .049), (.690, -.048), (.706, .045)], 1):
    bpy.ops.mesh.primitive_cylinder_add(vertices=6, radius=.009 * S, depth=.0035 * S,
        end_fill_type='NGON', location=(x * S, -.015 * S, z * S), rotation=(math.pi / 2, 0, n * .17))
    nail = bpy.context.object
    nail.name = 'NailHead_' + str(n)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    for collection in list(nail.users_collection):
        collection.objects.unlink(nail)
    geo.objects.link(nail)
    nail.data.materials.append(material)
    nail_uv = nail.data.uv_layers.active
    for polygon in nail.data.polygons:
        for index in polygon.loop_indices:
            co = nail.data.vertices[nail.data.loops[index].vertex_index].co / S
            nail_uv.data[index].uv = (.84 + co.x * 3, .28 + co.z * 3)
    parts.append(nail)
bpy.ops.object.select_all(action='DESELECT')
for part in parts:
    part.select_set(True)
bpy.context.view_layer.objects.active = board
bpy.ops.object.join()
board['design_dimensions_m'] = [1.56, .031, .19]
board['stage_scale_baked'] = S
board['front_axis'] = '-Y (Blender), -Z (DirectX)'
board['purpose'] = 'バールで取り外すドア封鎖板。板と釘頭を一体で移動する。'
board['pry_point_local'] = [-.73 * S, .014 * S, 0]
board['nail_geometry'] = '釘頭4個。ドア内部の軸は省略。'
board['pivot'] = '板中央'

bpy.ops.mesh.primitive_cube_add(size=1)
collider = bpy.context.object
collider.name = 'COL_DoorBarricadePlank_001'
collider.dimensions = (1.565 * S, .034 * S, .19 * S)
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
for collection in list(collider.users_collection):
    collection.objects.unlink(collider)
col.objects.link(collider)
collider.display_type = 'WIRE'
collider.hide_render = True

def export_object(obj):
    """UV・法線境界で増える頂点を抑えるため、多角形を保ってFBXへ出力する。"""
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT / (obj.name + '.fbx')), use_selection=True,
        object_types={'MESH'}, axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', use_triangles=False, path_mode='RELATIVE',
        embed_textures=False, bake_anim=False, add_leaf_bones=False)

for obj in (board, collider):
    export_object(obj)
collider.hide_set(True)
stats = {}
for obj in (board, collider):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    stats[obj.name] = {'vertices':len(bm.verts), 'triangles':sum(len(f.verts)-2 for f in bm.faces),
        'non_manifold_edges':sum(not e.is_manifold for e in bm.edges), 'dimensions':list(obj.dimensions)}
    assert stats[obj.name]['non_manifold_edges'] == 0
    bm.free()
assert len(board.data.vertices) <= 200

def aim(obj, target):
    """照明とカメラを同じ注視点へ向けて、薄い板の表面と厚みを見せる。"""
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat('-Z', 'Y').to_euler()

world = bpy.data.worlds.new('PlankPreviewWorld')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (.055, .064, .078, 1)
world.node_tree.nodes['Background'].inputs[1].default_value = .6
scene.world = world
camera = bpy.data.objects.new('PREVIEW_Camera', bpy.data.cameras.new('PlankCamera'))
preview.objects.link(camera)
camera.location = (1.6, -7.8, 3.7)
aim(camera, (0, 0, 0))
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 5.55
scene.camera = camera
for name, position, energy, size in [('Key', (-2, -4, 6), 650, 5), ('Fill', (3, -2, 1), 180, 4), ('Rim', (0, 3, 4), 450, 3)]:
    data = bpy.data.lights.new(name, 'AREA')
    data.energy = energy
    data.size = size
    light = bpy.data.objects.new('PREVIEW_' + name, data)
    preview.objects.link(light)
    light.location = position
    aim(light, (0, 0, 0))
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_x = 1400
scene.render.resolution_y = 580
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = str(OUT / 'preview_plank_v01.png')
scene.view_settings.view_transform = 'AgX'
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.type = 'MATERIAL'
        space.overlay.show_overlays = False
        space.region_3d.view_location = (0, 0, 0)
        space.region_3d.view_distance = 6
        space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
bpy.ops.object.select_all(action='DESELECT')
board.select_set(True)
bpy.context.view_layer.objects.active = board
image.pack()
image.filepath = '//textures/T_Plank_WornWood_001.png'
(OUT / 'plank_manifest_v01.json').write_text(json.dumps({'scale_baked':S, 'stats':stats,
    'texture_source':'HouseDoor_v01/textures/T_HouseDoor_v01.png',
    'pry_point_blender':list(board['pry_point_local']),
    'design_placement_center_from_door_hinge':[.64735, -.0355, 1.25],
    'preview_only_door_gap_design_m':.004}, ensure_ascii=False, indent=2), encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'door_barricade_plank_v01.blend'))
print(json.dumps(stats))
