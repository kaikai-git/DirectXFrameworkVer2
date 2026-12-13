import bpy, json
from pathlib import Path
from mathutils import Matrix

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'GrandfatherClock'
assert Path(bpy.data.filepath)==AUTHORING/'grandfather_clock_v04.blend'
scene=bpy.context.scene
body=bpy.data.objects['GEO_GrandfatherClockBody_004']
hour=bpy.data.objects['GEO_ClockHourHand_004']
minute=bpy.data.objects['GIMMICK_ClockMinuteHand_004']
pendulum=bpy.data.objects['GIMMICK_ClockPendulum_004']
socket=bpy.data.objects['GIMMICK_MinuteHandSocket_004']
collider=bpy.data.objects['COL_GrandfatherClockBody_004']
pickup=bpy.data.objects['COL_ClockMinuteHand_004']
col=bpy.data.collections['COL_Clock_v04']

def export(name,objects,local=False):
    bpy.ops.object.select_all(action='DESELECT')
    copies=[]
    original_paths = []
    try:
        for original in objects:
            obj=original
            if local:
                obj=original.copy()
                obj.data=original.data.copy()
                obj.parent=None
                obj.matrix_world=Matrix.Identity(4)
                scene.collection.objects.link(obj)
                copies.append(obj)
            obj.select_set(True)
        # FBX が制作フォルダの画像に依存しないよう、書き出し中だけゲーム用の画像を参照する。
        for image in bpy.data.images:
            if image.filepath.startswith("//"):
                texture = OUT / image.filepath[2:].replace("_v04.png", ".png")
                if texture.is_file():
                    original_paths.append((image, image.filepath))
                    image.filepath = str(texture.resolve())
        bpy.ops.export_scene.fbx(filepath=str(OUT/name),use_selection=True,use_visible=False,object_types={'MESH','EMPTY'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Z',axis_up='Y',use_mesh_modifiers=True,bake_anim=False,path_mode='RELATIVE',embed_textures=False)
    finally:
        for image, path in original_paths:
            image.filepath = path
        for obj in copies:
            mesh=obj.data
            bpy.data.objects.remove(obj,do_unlink=True)
            bpy.data.meshes.remove(mesh)
        bpy.ops.object.select_all(action='DESELECT')

export('clock_Assembled_GEO.fbx',[body,hour,minute,pendulum,socket])
export('clock_MissingMinuteHand_GEO.fbx',[body,hour,pendulum])
export('clock_Body_GEO.fbx',[body,hour])
export('clock_MinuteHand_GEO.fbx',[minute],local=True)
export('clock_Pendulum_GEO.fbx',[pendulum],local=True)
col.hide_viewport=False
bpy.context.view_layer.update()
try:
    export('clock_Body_COL.fbx',[collider])
    export('clock_MinuteHand_COL.fbx',[pickup],local=True)
finally:
    col.hide_viewport=True

counts={o.name:{'vertices':len(o.data.vertices),'triangles':len(o.data.polygons)} for o in (body,hour,minute,pendulum)}
report={'version':'v04','visual_triangles':sum(v['triangles'] for v in counts.values()),'objects':counts,'blender_coordinates':{'up':'Z','front':'-Y','unit':'meter','body_origin':[0,0,0],'minute_hand_socket':list(socket.location),'minute_hand_local_rotation_degrees':[0,60,0],'minute_hand_axis':'Y','pendulum_origin':list(pendulum.location),'pendulum_axis':'Y'},'assembly':'Use either Assembled_GEO alone, or Body_GEO + MinuteHand_GEO + Pendulum_GEO. Do not draw both arrangements at once.'}
(OUT/'assembly.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
bpy.context.view_layer.objects.active=body
old=bpy.context.preferences.filepaths.save_version
try:
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=bpy.data.filepath,relative_remap=False)
finally:
    bpy.context.preferences.filepaths.save_version=old
print(json.dumps(report,indent=2))
