import bpy, math
from pathlib import Path

out=Path(bpy.data.filepath).parent
scene=bpy.context.scene
pivot=bpy.data.objects['GIMMICK_LighterLidPivot_001']
original_angle=pivot.rotation_euler.y

def export_collection(collection_name,filename):
    collection=bpy.data.collections[collection_name]
    original_view,original_render=collection.hide_viewport,collection.hide_render
    try:
        collection.hide_viewport=False
        collection.hide_render=False
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action='DESELECT')
        for obj in collection.objects:
            obj.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(out/filename),use_selection=True,use_visible=False,object_types={'MESH','EMPTY'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Z',axis_up='Y',use_mesh_modifiers=True,bake_anim=False,path_mode='RELATIVE',embed_textures=False)
        print(filename,(out/filename).stat().st_size)
    finally:
        bpy.ops.object.select_all(action='DESELECT')
        collection.hide_viewport=original_view
        collection.hide_render=original_render

try:
    pivot.rotation_euler.y=math.radians(-108)
    export_collection('GEO_Lighter_v01','lighter_open_v01_GEO.fbx')
    export_collection('COL_LighterOpen_v01','lighter_open_v01_COL.fbx')
    pivot.rotation_euler.y=0
    export_collection('GEO_Lighter_v01','lighter_closed_v01_GEO.fbx')
    export_collection('COL_LighterClosed_v01','lighter_closed_v01_COL.fbx')
finally:
    pivot.rotation_euler.y=original_angle
    bpy.context.view_layer.update()
