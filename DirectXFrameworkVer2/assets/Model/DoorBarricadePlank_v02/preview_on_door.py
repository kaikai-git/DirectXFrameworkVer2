"""書き出し対象と分けたシーンで、既存ドアとの質感・寸法を確認する。"""
import bpy
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
asset_scene = bpy.data.scenes['DoorBarricadePlank_v02']
assert 'PREVIEW_PlankOnDoor_v02' not in bpy.data.scenes
scene = bpy.data.scenes.new('PREVIEW_PlankOnDoor_v02')
bpy.context.window.scene = scene
source = OUT.parent / 'HouseDoor_v01/house_door_v01.blend'
with bpy.data.libraries.load(str(source), link=False) as (available, selected):
    selected.objects = ['GEO_HouseDoor_Standard_001']
door = selected.objects[0]
scene.collection.objects.link(door)
door.hide_set(False)
door.hide_render = False
board = bpy.data.objects['GEO_DoorBarricadePlank_002'].copy()
board.name = 'PREVIEW_MountedPlank'
scene.collection.objects.link(board)
scale = board['stage_scale_baked']
# 4mmの隙間を確保し、バールの薄い先端を差し込む側を示す。
board.location = (.64735 * scale, -.0355 * scale, 1.25 * scale)
camera = bpy.data.objects.new('PREVIEW_DoorCamera', bpy.data.cameras.new('MountedPlankCamera'))
scene.collection.objects.link(camera)
target = Vector((.64735 * scale, 0, 1.10 * scale))
camera.location = target + Vector((3, -11, 3))
camera.rotation_euler = (target-camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 7.8
scene.camera = camera
scene.world = asset_scene.world
for name, position, power in [('Key', (-1, -5, 9), 1100), ('Fill', (6, -2, 5), 500)]:
    data = bpy.data.lights.new('Mounted_' + name, 'AREA')
    data.energy = power
    data.size = 5
    light = bpy.data.objects.new('PREVIEW_Mounted_' + name, data)
    scene.collection.objects.link(light)
    light.location = position
    light.rotation_euler = (target-light.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_x = 900
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = str(OUT / 'preview_on_door_v02.png')
scene.view_settings.view_transform = 'AgX'
for mat in door.data.materials:
    for node in mat.node_tree.nodes:
        if node.type == 'TEX_IMAGE' and node.image:
            node.image.filepath = str(OUT.parent / 'HouseDoor_v01/textures/T_HouseDoor_v01.png')
            node.image.pack()
bpy.ops.render.render(write_still=True)
bpy.context.window.scene = asset_scene
previous_save_version = bpy.context.preferences.filepaths.save_version
try:
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'door_barricade_plank_v02.blend'))
finally:
    bpy.context.preferences.filepaths.save_version = previous_save_version

