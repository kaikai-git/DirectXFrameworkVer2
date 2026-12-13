"""v02の形状を保ち、レトロな粗い木目画像へ差し替えたv03を保存する。"""
import bpy
import json
from pathlib import Path

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'DoorBarricadePlank'
assert not (AUTHORING/'door_barricade_plank_v03.blend').exists()
source_board = bpy.data.objects['GEO_DoorBarricadePlank_002']
material = source_board.data.materials[0].copy()
material.name = 'MAT_Plank_Lofi_003'
image = bpy.data.images.load(str(OUT/'textures/T_Plank_Lofi.png'),check_existing=False)
for node in material.node_tree.nodes:
    if node.type == 'TEX_IMAGE':
        node.image = image
        node.interpolation = 'Closest'

def copy_scene(source_name, destination_name):
    """旧版のオブジェクトとメッシュを複製し、旧シーンの見た目を維持する。"""
    source = bpy.data.scenes[source_name]
    scene = bpy.data.scenes.new(destination_name)
    scene.world = source.world
    scene.unit_settings.system = 'METRIC'
    for obj in source.objects:
        copied = obj.copy()
        if obj.data:
            copied.data = obj.data.copy()
        scene.collection.objects.link(copied)
        if obj.data == source_board.data:
            copied.data.materials.clear()
            copied.data.materials.append(material)
        if obj.name == 'GEO_DoorBarricadePlank_002':
            copied.name = 'GEO_DoorBarricadePlank_003'
        elif obj.name == 'COL_DoorBarricadePlank_002':
            copied.name = 'COL_DoorBarricadePlank_003'
        if obj == source.camera:
            scene.camera = copied
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x = source.render.resolution_x
    scene.render.resolution_y = source.render.resolution_y
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.view_settings.view_transform = 'AgX'
    return scene

scene = copy_scene('DoorBarricadePlank_v02','DoorBarricadePlank_v03')
mounted = copy_scene('PREVIEW_PlankOnDoor_v02','PREVIEW_PlankOnDoor_v03')
bpy.context.window.scene = scene
board = bpy.data.objects['GEO_DoorBarricadePlank_003']
collider = bpy.data.objects['COL_DoorBarricadePlank_003']
assert [tuple(v.co) for v in board.data.vertices] == [tuple(v.co) for v in source_board.data.vertices]
assert [tuple(p.vertices) for p in board.data.polygons] == [tuple(p.vertices) for p in source_board.data.polygons]
for obj in (board,collider):
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name.removesuffix('_003')+'.fbx')),use_selection=True,
        object_types={'MESH'},axis_forward='-Z',axis_up='Y',apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',use_triangles=False,path_mode='RELATIVE',
        embed_textures=False,bake_anim=False,add_leaf_bones=False)
collider.hide_set(True)
stats = {obj.name:{'vertices':len(obj.data.vertices),
    'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),'dimensions':list(obj.dimensions)}
    for obj in (board,collider)}
(OUT/'plank_manifest.json').write_text(json.dumps({'stats':stats,
    'scale_baked':board['stage_scale_baked'],'geometry_matches_v02':True,
    'texture':'textures/T_Plank_Lofi.png'},ensure_ascii=False,indent=2),encoding='utf8')
for target,filename in [(scene,'preview_plank.png'),(mounted,'preview_on_door.png')]:
    bpy.context.window.scene = target
    target.render.filepath = str(OUT/filename)
    bpy.ops.render.render(write_still=True)
bpy.context.window.scene = scene
bpy.ops.object.select_all(action='DESELECT')
board.select_set(True)
bpy.context.view_layer.objects.active = board
image.pack()
image.filepath = '//textures/T_Plank_Lofi_003.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'door_barricade_plank_v03.blend'))
print(json.dumps(stats))
