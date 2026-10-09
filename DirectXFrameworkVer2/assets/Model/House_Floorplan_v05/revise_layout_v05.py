"""寝室とキッチン側廊下の境界を動かし、表示と当たり判定を同時に更新する。"""
import bpy
import json
import shutil
from pathlib import Path
from mathutils import Vector

BASE = Path('D:/GitHub/DirectXFrameworkVer2/DirectXFrameworkVer2/assets/Model')
OUT = BASE / 'House_Floorplan_v05'
assert not OUT.exists(), '既存のv05は上書きしない'
assert bpy.data.objects.get('GEO_House_Floorplan_004')
OUT.mkdir()
(OUT / 'textures').mkdir()
body = bpy.data.objects['GEO_House_Floorplan_004']
collider = bpy.data.objects['COL_House_Floorplan_004']
roof = bpy.data.objects['GEO_Roof_Floorplan_004']
body_matrix = body.matrix_world.copy()

# 壁の表裏と開口の両端を同量動かし、壁厚とドアの幅は維持する。
anchors = [(3.21, 0.0), (4.77, .35), (4.95, .35),
           (6.40, .35), (7.97, .35), (8.47, .70),
           (8.65, .70), (13.26, 0.0)]

def displacement(x, y):
    if y <= anchors[0][0] or y >= anchors[-1][0]:
        return 0.0
    if x <= 4.19 or x >= 18.41:
        return 0.0
    # 廊下の床を連続させながら、居間と外壁の位置を固定する。
    weight = min(1.0, (x - 4.19) / (6.23 - 4.19), (18.41 - x) / (18.41 - 16.55))
    for (a, da), (b, db) in zip(anchors, anchors[1:]):
        if a <= y <= b:
            return weight * (da + (db - da) * (y - a) / (b - a))
    return 0.0

def move_coordinate(co):
    point = co.copy()
    point.y -= displacement(co.x + 5.245, 13.35 - co.y)
    return point

changed = {}
for obj in (body, collider):
    count = 0
    for vertex in obj.data.vertices:
        target = move_coordinate(vertex.co)
        if (target - vertex.co).length > 1e-6:
            count += 1
        vertex.co = target
    obj.data.update()
    changed[obj.name] = count

frames = [o for o in bpy.data.objects if o.name.startswith('GEO_Frame_')]
sockets = [o for o in bpy.data.objects if o.name.startswith('GIMMICK_DoorSocket_')]
for obj in frames + sockets:
    assert obj.parent == body
    obj.location = move_coordinate(obj.location)

for obj in bpy.data.objects:
    if obj.name.endswith('_004'):
        obj.name = obj.name[:-4] + '_005'
for collection in bpy.data.collections:
    collection.name = collection.name.replace('v04', 'v05')
bpy.context.scene.name = 'House_Floorplan_v05'

for img in bpy.data.images:
    if img.source == 'FILE' and img.filepath:
        source = Path(bpy.path.abspath(img.filepath))
        if source.is_file():
            target = OUT / 'textures' / source.name
            shutil.copy2(source, target)
            img.filepath = str(target)

roof_collection = bpy.data.collections['02_ROOF_GEO_v05_Toggle_visibility']
collision_collection = bpy.data.collections['03_COLLISION_v05_Not_for_render']
roof_collection.hide_viewport = False
collision_collection.hide_viewport = False
bpy.context.view_layer.update()

for objects, suffix in [([body] + frames, 'BODY'), ([roof], 'ROOF'), ([collider], 'COL')]:
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT / ('house_floorplan_v05_' + suffix + '.fbx')),
        use_selection=True, object_types={'MESH'}, axis_forward='-Z', axis_up='Y',
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', use_triangles=True,
        path_mode='RELATIVE', embed_textures=False, bake_anim=False, add_leaf_bones=False)
bpy.ops.object.select_all(action='DESELECT')
collision_collection.hide_viewport = True
collider.hide_set(True)

manifest = json.loads((BASE / 'House_Floorplan_v03/manifest_v03.json').read_text(encoding='utf-8'))
manifest['version'] = 'v05'
for door in manifest['doors']:
    if door['name'] == 'CentralRoom':
        door['a'] += .35
        door['b'] += .35
    if door['name'] == 'SoutheastRoom':
        door['fixed'] += .35
manifest['collision_geometry_unchanged'] = False
manifest['layout_revision'] = {
    'drawing_coordinates_m': {'bedroom_top': 5.21, 'bedroom_bottom': 9.26},
    'bedroom_clear_depth_before_after': [3.52, 3.87],
    'north_corridor_clear_width_before_after': [1.56, 1.91],
    'building_world_matrix_preserved': [list(row) for row in body_matrix],
    'note': 'Dimensions above are in original design coordinates, before the existing object transform.',
    'exterior_roof_living_room_unchanged': True,
    'modified_vertex_counts': changed,
}
(OUT / 'manifest_v05.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
for img in bpy.data.images:
    if img.source == 'FILE' and img.filepath:
        img.filepath = bpy.path.relpath(img.filepath, start=str(OUT))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            area.spaces.active.region_3d.view_rotation = bpy.data.objects['PREVIEW_Cutaway'].rotation_euler.to_quaternion()
            area.spaces.active.region_3d.view_location = body_matrix @ Vector((4.005, 6.65, 0))
            area.spaces.active.region_3d.view_distance = 23 * body.scale.x
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'house_floorplan_v05_with_roof.blend'), copy=True)
roof_collection.hide_viewport = True
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'house_floorplan_v05.blend'))
shutil.copy2(__file__, OUT / 'revise_layout_v05.py')
print(json.dumps(manifest['layout_revision'], ensure_ascii=False, indent=2))
