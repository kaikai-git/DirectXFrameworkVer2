"""v09から寝室と廊下の間の窓ガラスも取り除き、両方の窓へ磨りガラスの板を置けるようにする。

実行: blender --factory-startup -b ../House_Floorplan_v09/house_floorplan_v09.blend -P build_v10.py
"""
import bpy
import json
import shutil
from pathlib import Path

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parents[3] / 'tests/Fixtures/WindowGlass/Mesh'
REMOVED_OBJECT = 'GEO_Window_LivingHall_Glass_008'

# 比較用の家と画像はテスト専用のフォルダに出力し、ゲーム用のモデル一覧から外す。
(OUT / 'textures').mkdir(parents=True, exist_ok=True)
original_paths = []
for image in bpy.data.images:
    if image.source == 'FILE':
        name = Path(bpy.path.abspath(image.filepath)).name
        target = OUT / 'textures' / name.replace('_v03.png', '.png')
        shutil.copy2(AUTHORING / 'textures' / name, target)
        original_paths.append((image, image.filepath))
        image.filepath = str(target)

scene = bpy.context.scene
scene.name = 'House_Floorplan_v10'
body = bpy.data.collections['01_HOUSE_GEO_v08']
if REMOVED_OBJECT not in bpy.data.objects:
    raise RuntimeError('Glass object was not found: ' + REMOVED_OBJECT)
bpy.data.objects.remove(bpy.data.objects[REMOVED_OBJECT], do_unlink=True)

# 窓枠などの他の部品が変わらないよう、v01から同じ設定で書き出す。
objects = [obj for obj in body.objects if obj.type == 'MESH']
bpy.ops.object.select_all(action='DESELECT')
for obj in objects:
    obj.hide_set(False)
    obj.select_set(True)
bpy.context.view_layer.objects.active = objects[0]
bpy.ops.export_scene.fbx(filepath=str(OUT / 'house_floorplan_BODY_WithoutGlass.fbx'), use_selection=True, object_types={'MESH'},
    axis_forward='-Z', axis_up='Y', apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
    use_triangles=True, path_mode='RELATIVE', embed_textures=False, bake_anim=False, add_leaf_bones=False)

for image, path in original_paths:
    image.filepath = path
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'house_floorplan_v10.blend'))

report = {
    'version': 'v10',
    'source': 'House_Floorplan_v09/house_floorplan_v09.blend',
    'removed_object': REMOVED_OBJECT,
    'blender_objects': len(objects),
    'blender_vertices': sum(len(obj.data.vertices) for obj in objects),
    'blender_polygons': sum(len(obj.data.polygons) for obj in objects),
}
(AUTHORING / 'manifest_v10.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
print('BUILD_V10_COMPLETE', report)
