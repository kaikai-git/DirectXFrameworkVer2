from pathlib import Path
import bpy
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
out = AUTHORING.parent.parent / 'Mesh' / 'MansionPaintings'
previous = AUTHORING.parent / 'MansionPaintings_v03' / 'mansion_paintings_v03.blend'
bpy.ops.wm.open_mainfile(filepath=str(previous))
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'

# 肖像画の額と当たり判定は前版の寸法・UV・壁掛け用の原点を引き継ぐ。
for obj in list(scene.objects):
    if obj.name.startswith(('GEO_', 'COL_')) and 'PaintingPortrait' not in obj.name:
        bpy.data.objects.remove(obj, do_unlink=True)

image = bpy.data.images.load(str(out / 'textures' / 'T_PaintingPortrait.png'))
material = bpy.data.materials['MAT_PaintingPortrait_003']
material.name = 'MAT_PaintingPortrait_009'
next(node for node in material.node_tree.nodes if node.type == 'TEX_IMAGE').image = image

for prefix in ('GEO', 'COL'):
    obj = bpy.data.objects[prefix + '_PaintingPortrait_003']
    obj.name = obj.data.name = prefix + '_PaintingPortrait_009'
    obj.location = (0, 0, 0)
    obj.hide_set(False)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(out / (obj.name.removesuffix('_009') + '.fbx')), use_selection=True,
                             object_types={'MESH'}, axis_forward='-Z', axis_up='Y',
                             apply_scale_options='FBX_SCALE_UNITS', path_mode='RELATIVE',
                             bake_anim=False, add_leaf_bones=False)
    print(obj.name, len(obj.data.vertices), 'Blender vertices')
    obj.hide_set(prefix == 'COL')

image.pack()
image.filepath = '//textures/T_PaintingPortrait_009.png'
bpy.data.orphans_purge(do_recursive=True)
portrait = bpy.data.objects['GEO_PaintingPortrait_009']
bpy.context.view_layer.objects.active = portrait
portrait.select_set(True)
camera = scene.camera
camera.location = (0, -13, 0)
camera.rotation_euler = Vector((0, 1, 0)).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale = 3.4
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active.region_3d
            view.view_location = (0, 0, 0)
            view.view_distance = 5
            view.view_rotation = camera.rotation_euler.to_quaternion()
scene.render.resolution_x, scene.render.resolution_y = 600, 720
scene.render.filepath = '//preview_painting_portrait_v09.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'painting_portrait_v09.blend'), relative_remap=False)
bpy.ops.render.render(write_still=True)
