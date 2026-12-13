"""既存ステージの開口に合う、蝶番原点のドアと単純なコライダーを作成する。"""
import bpy
import math
import json
from pathlib import Path
from mathutils import Vector, Matrix, Quaternion

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
STAGE=OUT.parent/'House_Floorplan_v08'
manifest=json.loads((STAGE/'manifest_v08.json').read_text(encoding='utf-8'))
S=manifest['building_matrix'][0][0]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.name='HouseDoor_v01'
scene.unit_settings.system='METRIC'
image=bpy.data.images.load(str(OUT/'textures/T_HouseDoor_v01.png'))
mat=bpy.data.materials.new('MAT_HouseDoor_WornWood_001');mat.use_nodes=True
shader=mat.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value=.96
shader.inputs['Specular IOR Level'].default_value=.05
tex=mat.node_tree.nodes.new('ShaderNodeTexImage');tex.image=image;tex.interpolation='Closest'
mat.node_tree.links.new(tex.outputs['Color'],shader.inputs['Base Color'])
metal=mat.copy();metal.name='MAT_HouseDoor_TarnishedBrass_001'
metal.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.86
pieces=[]

def atlas_uv(obj,kind,width):
    uv=obj.data.uv_layers.active or obj.data.uv_layers.new(name='UVMap')
    for p in obj.data.polygons:
        for li in p.loop_indices:
            co=obj.data.vertices[obj.data.loops[li].vertex_index].co
            world=obj.matrix_world@co
            if kind=='leaf' and abs(p.normal.y)>.9:
                u=world.x/width
                if p.normal.y>0:
                    u=1-u
                uv.data[li].uv=(.006+u*.653,.005+(world.z-.02)/2.16*.99)
            else:
                lo=.02 if kind=='metal' else .55
                span=.44 if kind=='metal' else .42
                axis=0 if abs(p.normal.z)>.8 else 2
                u=(co.x*2.3+co.y*3.1)%1
                v=(co[axis]*2.7+.5)%1
                uv.data[li].uv=(.70+u*.27,lo+v*span)

def box(name,center,size,kind,width,bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=center)
    o=bpy.context.object;o.name=name;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if bevel:
        mod=o.modifiers.new('Soft worn edge','BEVEL');mod.width=bevel;mod.segments=1
        bpy.ops.object.modifier_apply(modifier=mod.name)
    o.data.materials.append(metal if kind=='metal' else mat)
    atlas_uv(o,kind,width);pieces.append(o)
    return o

def cylinder(name,center,radius,depth,axis,width):
    bpy.ops.mesh.primitive_cylinder_add(vertices=8,radius=radius,depth=depth,location=center)
    o=bpy.context.object;o.name=name
    if axis=='Y':
        o.rotation_euler.x=math.pi/2
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    o.data.materials.append(metal);atlas_uv(o,'metal',width);pieces.append(o)

def build(label,width):
    pieces.clear()
    box('Leaf',(width/2,0,1.10),(width,.035,2.16),'leaf',width,.003)
    for sign in (-1,1):
        box('Escutcheon',(width-.13,sign*.021,1.07),(.060,.008,.20),'metal',width,.004)
        cylinder('Spindle',(width-.13,sign*.050,1.10),.015,.053,'Y',width)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8,ring_count=4,radius=.043,location=(width-.13,sign*.082,1.10))
        knob=bpy.context.object;knob.name='Knob';knob.scale=(1,.7,1)
        bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
        knob.data.materials.append(metal);atlas_uv(knob,'metal',width);pieces.append(knob)
    for z in (.36,1.82):
        cylinder('Hinge',(0.012,-.010,z),.010,.15,'Z',width)
        box('HingeLeaf',(.045,-.020,z),(.060,.007,.14),'metal',width)
    bpy.ops.object.select_all(action='DESELECT')
    for o in pieces:
        o.select_set(True)
    bpy.context.view_layer.objects.active=pieces[0]
    bpy.ops.object.join()
    door=bpy.context.object;door.name='GEO_HouseDoor_'+label+'_001'
    scene.cursor.location=(0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    for v in door.data.vertices:
        v.co*=S
    door.data.update()
    door['hinge_axis']='Blender Z / DirectX Y'
    door['stage_scale_baked']=S
    door['opening_clearance_each_side_design_m']=.02
    pieces.clear()
    col=box('COL_HouseDoor_'+label+'_001',(width*S/2,0,1.10*S),(width*S,.035*S,2.16*S),'edge',width*S)
    scene.cursor.location=(0,0,0);bpy.context.view_layer.objects.active=col
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    col.hide_render=True;col.display_type='WIRE'
    return door,col

standard_opening=manifest['doors'][0]['b']-manifest['doors'][0]['a']
north=next(d for d in manifest['doors'] if d['name']=='NorthRoom')
north_inner=manifest['footprint_rects'][2][0]+manifest['wall_thickness']/2
narrow_opening=north['b']-north_inner
standard,col_standard=build('Standard',standard_opening-.04)
narrow,col_narrow=build('NorthRoom',narrow_opening-.04)

def export(obj,name):
    bpy.ops.object.select_all(action='DESELECT');obj.hide_set(False);obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/name),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=True,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

for obj in (standard,narrow,col_standard,col_narrow):
    export(obj,obj.name+'.fbx')
stats={}
for obj in (standard,narrow,col_standard,col_narrow):
    stats[obj.name]={'vertices':len(obj.data.vertices),'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),
                     'dimensions_m':list(obj.dimensions)}
col_standard.hide_set(True);col_narrow.hide_set(True)
narrow.hide_set(True);narrow.hide_render=True
scene.world=bpy.data.worlds.new('DoorPreview');scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.55
cam=bpy.data.objects.new('PREVIEW_Door',bpy.data.cameras.new('PREVIEW_Door'));scene.collection.objects.link(cam)
cam.location=(7,-13,6.8);target=Vector((1.85,0,3.3))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=8.5
scene.camera=cam
for name,pos,power in [('Key',(-2,-6,10),1500),('Fill',(7,1,7),1100)]:
    data=bpy.data.lights.new(name,'AREA');data.energy=power;data.size=6
    o=bpy.data.objects.new(name,data);scene.collection.objects.link(o);o.location=pos
    o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.use_denoising=True
scene.render.resolution_x=900;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active;space.shading.type='MATERIAL';space.overlay.show_overlays=False
            space.region_3d.view_location=target;space.region_3d.view_distance=10
            space.region_3d.view_rotation=cam.rotation_euler.to_quaternion();space.region_3d.view_perspective='ORTHO'
image.filepath='//textures/T_HouseDoor_v01.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'house_door_v01.blend'))
scene.render.filepath=str(OUT/'preview_door_v01.png');bpy.ops.render.render(write_still=True)

placements=[]
for d in manifest['doors']:
    is_north=d['name']=='NorthRoom'
    a=north_inner if is_north else d['a']
    hinge=(a+.02,d['fixed'],0) if d['axis']=='H' else (d['fixed'],a+.02,0)
    local=Vector((hinge[0]-manifest['coordinate_conversion']['origin_plan_m'][0],manifest['coordinate_conversion']['origin_plan_m'][1]-hinge[1],0))
    p=Matrix(manifest['building_matrix'])@local
    placements.append({'opening':d['name'],'asset':'NorthRoom' if is_north else 'Standard',
        'hinge_blender_world':list(p),'rotation_blender_z_degrees':0 if d['axis']=='H' else -90,
        'hinge_directx_position':[p.x,p.z,p.y],'rotation_directx_y_degrees':0 if d['axis']=='H' else 90,
        'scale':[1,1,1],'opening_width_design_m':d['b']-a,'leaf_width_design_m':d['b']-a-.04,
        'side_gap_world_m':.02*S,'top_bottom_gap_world_m':.02*S})
(OUT/'door_manifest_v01.json').write_text(json.dumps({'stage':'House_Floorplan_v08','scale_baked':S,
    'stats':stats,'placements':placements,'texture':'textures/T_HouseDoor_v01.png'},ensure_ascii=False,indent=2),encoding='utf-8')
print('DOOR_BUILD_COMPLETE',json.dumps(stats))
