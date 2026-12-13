import bpy, math
from pathlib import Path

AUTHORING = Path(__file__).resolve().parent
out = AUTHORING.parent.parent / 'Mesh' / 'Lighter_Flip'
scene=bpy.context.scene
pivot=bpy.data.objects['GIMMICK_LighterLidPivot_002']
original_angle=pivot.rotation_euler.y

def export_collection(collection_name,filename):
    collection=bpy.data.collections[collection_name]
    original_view,original_render=collection.hide_viewport,collection.hide_render
    original_paths = []
    try:
        collection.hide_viewport=False
        collection.hide_render=False
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action='DESELECT')
        for obj in collection.objects:
            obj.select_set(True)
        # FBX が制作フォルダの画像に依存しないよう、書き出し中だけゲーム用の画像を参照する。
        for image in bpy.data.images:
            if image.filepath.startswith("//"):
                texture = out / image.filepath[2:].replace("_v02.png", ".png")
                if texture.is_file():
                    original_paths.append((image, image.filepath))
                    image.filepath = str(texture.resolve())
        bpy.ops.export_scene.fbx(filepath=str(out/filename),use_selection=True,use_visible=False,object_types={'MESH','EMPTY'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Z',axis_up='Y',use_mesh_modifiers=True,bake_anim=False,path_mode='RELATIVE',embed_textures=False)
        print(filename,(out/filename).stat().st_size)
    finally:
        for image, path in original_paths:
            image.filepath = path
        bpy.ops.object.select_all(action='DESELECT')
        collection.hide_viewport=original_view
        collection.hide_render=original_render

try:
    pivot.rotation_euler.y=math.radians(-108)
    export_collection('GEO_Lighter_v02','lighter_open_GEO.fbx')
    export_collection('COL_LighterOpen_v02','lighter_open_COL.fbx')
    pivot.rotation_euler.y=0
    export_collection('GEO_Lighter_v02','lighter_closed_GEO.fbx')
    export_collection('COL_LighterClosed_v02','lighter_closed_COL.fbx')
finally:
    pivot.rotation_euler.y=original_angle
    bpy.context.view_layer.update()
