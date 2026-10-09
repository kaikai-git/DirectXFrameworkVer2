"""固定引き出しの古い小机を作成する。別プロセスで旧モデルを保護する。"""
import bpy
import json
import math
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
S = json.loads((OUT.parent/'KitchenSink_v02/sink_manifest_v02.json').read_text())['scale_baked']
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'AntiqueSideTable_v01'
scene.unit_settings.system = 'METRIC'
texture = bpy.data.images.load(str(OUT/'textures/T_AntiqueSideTable_001.png'))
mat = bpy.data.materials.new('MAT_AntiqueSideTable_001')
mat.use_nodes = True
shader = mat.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value = .82
shader.inputs['Specular IOR Level'].default_value = .2
tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = texture
tex.interpolation = 'Closest'
mat.node_tree.links.new(tex.outputs['Color'], shader.inputs['Base Color'])
regions = [(.01,.49,.51,.99),(.51,.99,.51,.99),(.01,.49,.01,.49),(.51,.99,.01,.49)]
verts, faces, uvs = [], [], []
pool = {}

def face(points, region=2, coords=None):
    indices = []
    for p in points:
        key = tuple(round(float(v),7) for v in p)
        if key not in pool:
            pool[key] = len(verts)
            verts.append(tuple(v*S for v in key))
        indices.append(pool[key])
    faces.append(indices)
    r = regions[region]
    coords = coords if coords is not None else [(0,0),(1,0),(1,1),(0,1)]
    assert len(coords) == len(points)
    uvs.append([(r[0]+u*(r[1]-r[0]),r[2]+v*(r[3]-r[2])) for u,v in coords])

def box(center, size, sides, region=2):
    x,y,z = center
    a,b,c = [v/2 for v in size]
    p = [(x-a,y-b,z-c),(x+a,y-b,z-c),(x+a,y+b,z-c),(x-a,y+b,z-c),
         (x-a,y-b,z+c),(x+a,y-b,z+c),(x+a,y+b,z+c),(x-a,y+b,z+c)]
    fs = {'front':(0,1,5,4),'right':(1,2,6,5),'back':(2,3,7,6),'left':(3,0,4,7),'top':(4,5,6,7),'bottom':(3,2,1,0)}
    for side in sides:
        face([p[i] for i in fs[side]],1 if side=='front' and region==1 else region)

# 輪郭に頂点を割り当て、彫り込みや擦れはUVで表現する。
outline = [(-.38,-.23),(-.30,-.26),(.30,-.26),(.38,-.23),(.35,0),(.37,.22),(.30,.25),(-.30,.25),(-.37,.22),(-.35,0)]
upper = [(x,y,.8) for x,y in outline]
lower = [(x,y,.77) for x,y in outline]
face(upper,0,[(x/.76+.5,y/.52+.5) for x,y in outline])
face(list(reversed(lower)),2,[(x/.76+.5,y/.52+.5) for x,y in reversed(outline)])
for i in range(len(outline)):
    j = (i+1)%len(outline)
    face([lower[i],lower[j],upper[j],upper[i]],2,[(0,.45),(1,.45),(1,.52),(0,.52)])

# 接地面と本体内の面を省き、細身の脚を四本とも残す。
for x in (-.312,.312):
    for y in (-.193,.193):
        bottom = [(x+dx*.020,y+dy*.020,0) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        top = [(x+dx*.030,y+dy*.030,.77) for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        for i in range(4):
            j=(i+1)%4
            face([bottom[i],bottom[j],top[j],top[i]],2,[(.25,0),(.42,0),(.42,1),(.25,1)])

box((0,0,.6675),(.624,.426,.195),['front','right','back','left','bottom'],1)
# 背板の端面は脚と引き出し本体に隠れるため、前後二面に限定する。
face([(-.312,.183,.14),(.312,.183,.14),(.312,.183,.58),(-.312,.183,.58)],2)
face([(.312,.203,.14),(-.312,.203,.14),(-.312,.203,.58),(.312,.203,.58)],2)

# 三角断面の吊り取っ手は、横から見ても平面に見えない最小構成にする。
path=[Vector(p) for p in [(-.095,-.216,.687),(-.084,-.25,.635),(.084,-.25,.635),(.095,-.216,.687)]]
rings=[]
for i,p in enumerate(path):
    tangent=(path[min(i+1,3)]-path[max(i-1,0)]).normalized()
    a=Vector((0,1,0))
    a=(a-tangent*a.dot(tangent)).normalized()
    b=tangent.cross(a).normalized()
    rings.append([p+.007*(math.cos(k*math.tau/3)*a+math.sin(k*math.tau/3)*b) for k in range(3)])
for k in range(3):
    for i in range(3):
        j=(i+1)%3
        face([rings[k][i],rings[k][j],rings[k+1][j],rings[k+1][i]],3)
for x in (-.095,.095):
    face([(x-.017,-.215,.687),(x,-.215,.670),(x+.017,-.215,.687),(x,-.215,.704)],3)

mesh=bpy.data.meshes.new('AntiqueSideTableMesh_001')
mesh.from_pydata(verts,[],faces)
mesh.update()
mesh.materials.append(mat)
uv=mesh.uv_layers.new(name='UVMap')
for polygon,coords in zip(mesh.polygons,uvs):
    for loop,coord in zip(polygon.loop_indices,coords):
        uv.data[loop].uv=coord
assert len(mesh.loops)<=200, len(mesh.loops)
geo=bpy.data.objects.new('GEO_AntiqueSideTable_001',mesh)
scene.collection.objects.link(geo)
geo['scale_baked']=S
geo['drawer']='Closed; fixed geometry'
bpy.ops.mesh.primitive_cube_add(size=1,location=(0,0,.4*S))
col=bpy.context.object
col.name='COL_AntiqueSideTable_001'
col.dimensions=(.76*S,.52*S,.8*S)
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
scene.cursor.location=(0,0,0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.data.materials.append(mat)
col.hide_render=True
col.display_type='WIRE'
bpy.context.view_layer.update()
stats={}
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)
    stats[obj.name]={'vertices':len(obj.data.vertices),'polygon_corners':len(obj.data.loops),
        'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),'dimensions_blender_xyz':list(obj.dimensions)}
col.hide_set(True)
bpy.ops.object.select_all(action='DESELECT')
geo.select_set(True)
bpy.context.view_layer.objects.active=geo
scene.world=bpy.data.worlds.new('PreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.12,.13,.14,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.5
target=Vector((0,0,1.22))
camera=bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
scene.collection.objects.link(camera)
camera.location=(3.5,-6,4)
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO'
camera.data.ortho_scale=3.5
scene.camera=camera
for label,pos,power in [('Key',(-3,-4,6),600),('Fill',(4,1,5),450)]:
    light=bpy.data.lights.new('PREVIEW_'+label,'AREA')
    light.energy=power
    light.size=4
    obj=bpy.data.objects.new(light.name,light)
    scene.collection.objects.link(obj)
    obj.location=pos
    obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine='CYCLES'
scene.cycles.samples=32
scene.cycles.use_denoising=True
scene.render.resolution_x=1000
scene.render.resolution_y=1000
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.overlay.show_overlays=False
            space.region_3d.view_location=target
            space.region_3d.view_distance=4.5
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'antique_side_table_v01.blend'))
texture.filepath='//textures/T_AntiqueSideTable_001.png'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'antique_side_table_v01.blend'))
scene.render.filepath=str(OUT/'preview_antique_side_table_v01.png')
bpy.ops.render.render(write_still=True)
(OUT/'table_manifest_v01.json').write_text(json.dumps({'scale_baked':S,'design_dimensions_m':[.76,.52,.8],'stats':stats},indent=2),encoding='utf-8')
print('TABLE_COMPLETE',json.dumps(stats))
