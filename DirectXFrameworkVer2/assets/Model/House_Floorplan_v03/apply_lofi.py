"""v02の形状とUVを変えず、描き直したローファイ材質へ切り替える。"""
import bpy
import json
import shutil
import hashlib
from pathlib import Path
from mathutils import Vector

OUT=Path(__file__).resolve().parent
scene=bpy.context.scene
body=bpy.data.collections['01_HOUSE_GEO_v02']
roof=bpy.data.collections['02_ROOF_GEO_v02_Toggle_visibility']
collision=bpy.data.collections['03_COLLISION_v02_Not_for_render']
preview=bpy.data.collections['04_PREVIEW_Not_exported']
house=bpy.data.objects['GEO_House_Floorplan_002']
roof_object=bpy.data.objects['GEO_Roof_Floorplan_002']
collider=bpy.data.objects['COL_House_Floorplan_002']

def signature(obj):
    mesh=obj.data
    data=([tuple(v.co) for v in mesh.vertices],[tuple(p.vertices) for p in mesh.polygons],
          [tuple(l.uv) for l in mesh.uv_layers.active.data])
    return hashlib.sha256(repr(data).encode()).hexdigest()

meshes=[o for c in (body,roof,collision) for o in c.objects if o.type=='MESH']
before={o:signature(o) for o in meshes}
atlas=bpy.data.images.load(str(OUT/'textures/House_InteriorAtlas_v03.png'),check_existing=True)
used_images={}
for mat in bpy.data.materials:
    if not mat.use_nodes:
        continue
    shader=mat.node_tree.nodes.get('Principled BSDF')
    if shader:
        # 細かな反射で写実寄りに戻らないよう、古いゲームらしい拡散主体の材質にする。
        shader.inputs['Roughness'].default_value=1.0
        shader.inputs['Metallic'].default_value=0.0
        if 'Specular IOR Level' in shader.inputs:
            shader.inputs['Specular IOR Level'].default_value=0.0
    for node in mat.node_tree.nodes:
        if node.type!='TEX_IMAGE' or not node.image:
            continue
        image=node.image
        if 'InteriorAtlas' in image.name:
            node.image=atlas
            node.interpolation='Closest'
        else:
            source=Path(bpy.path.abspath(image.filepath))
            dest=OUT/'textures'/source.name.replace('_v02','_v03')
            if source.resolve()!=dest.resolve() and not dest.exists():
                shutil.copy2(source,dest)
            image.filepath=str(dest)
            node.interpolation='Closest'
        used_images[node.image.name]=node.image

scene.name='House_Floorplan_v03'
for collection in bpy.data.collections:
    collection.name=collection.name.replace('v02','v03')
for obj in bpy.data.objects:
    obj.name=obj.name.replace('_002','_003')
for mat in bpy.data.materials:
    mat.name=mat.name.replace('_002','_003')
assert all(signature(obj)==value for obj,value in before.items())

def export(objects,filename):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False);obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/filename),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=True,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

roof.hide_viewport=False;collision.hide_viewport=False
export(list(body.objects),'house_floorplan_v03_BODY.fbx')
export([roof_object],'house_floorplan_v03_ROOF.fbx')
export([collider],'house_floorplan_v03_COL.fbx')
collision.hide_viewport=True;collider.hide_set(True)
roof.hide_viewport=True;roof.hide_render=True
preview.hide_viewport=True
for image in used_images.values():
    image.filepath=bpy.path.relpath(bpy.path.abspath(image.filepath),start=str(OUT))
overview=bpy.data.objects['PREVIEW_Cutaway']
scene.camera=overview
scene.render.resolution_x=1280;scene.render.resolution_y=960
scene.cycles.samples=24
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.region_3d.view_location=Vector((4.005,6.65,0))
            space.region_3d.view_rotation=overview.rotation_euler.to_quaternion()
            space.region_3d.view_perspective='ORTHO'
            space.region_3d.view_distance=23
            space.overlay.show_extras=False
bpy.ops.object.select_all(action='DESELECT')
house.select_set(True);bpy.context.view_layer.objects.active=house
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'house_floorplan_v03.blend'))
report={'version':'v03','geometry_and_uv_unchanged':True,'mesh_count':len(meshes),
        'atlas_pixel_size':list(atlas.size),'style':'coarse raster details, reduced palette, matte diffuse',
        'note':'Atlas was repainted by built-in imagegen; no image downsampling or Python image editing',
        'triangles':{c.name:sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in c.objects if o.type=='MESH')
                     for c in (body,roof,collision)}}
(OUT/'texture_revision_v03.json').write_text(json.dumps(report,indent=2),encoding='utf8')
for camera,name in [(overview,'cutaway'),(bpy.data.objects['PREVIEW_LivingRoom'],'living'),
                    (bpy.data.objects['PREVIEW_Kitchen'],'kitchen')]:
    scene.camera=camera
    scene.render.filepath=str(OUT/('preview_'+name+'_v03.png'))
    bpy.ops.render.render(write_still=True)
print('LOFI_COMPLETE',json.dumps(report))
