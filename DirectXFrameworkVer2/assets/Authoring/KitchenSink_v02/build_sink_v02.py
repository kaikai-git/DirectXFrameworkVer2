"""シンクを200頂点以下へ作り直す。既存v01は上書きしない。"""
import bpy
import json
import math
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
S = json.loads((OUT.parent/'KitchenSink_v01/sink_manifest_v01.json').read_text(encoding='utf-8'))['scale_baked']
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'KitchenSink_v02'
scene.unit_settings.system = 'METRIC'
texture = bpy.data.images.load(str(OUT/'textures/T_KitchenSink_002.png'))
material = bpy.data.materials.new('MAT_KitchenSink_002')
material.use_nodes = True
shader = material.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value = .9
shader.inputs['Specular IOR Level'].default_value = .15
node = material.node_tree.nodes.new('ShaderNodeTexImage')
node.image = texture
node.interpolation = 'Closest'
material.node_tree.links.new(node.outputs['Color'], shader.inputs['Base Color'])
regions = [(.012,.485,.515,.988),(.515,.988,.515,.988),(.012,.485,.012,.485),(.515,.988,.012,.485)]
vertices, faces, uv_faces, smoothing = [], [], [], []
pool = {}


def face(points, region=0, smooth=False, normalized_uv=None):
    indices = []
    for point in points:
        key = tuple(round(float(value), 7) for value in point)
        if key not in pool:
            pool[key] = len(vertices)
            vertices.append(tuple(value*S for value in key))
        indices.append(pool[key])
    faces.append(indices)
    smoothing.append(smooth)
    r = regions[region]
    uv = normalized_uv or [(0,0),(1,0),(1,1),(0,1)]
    uv_faces.append([(r[0]+u*(r[1]-r[0]),r[2]+v*(r[3]-r[2])) for u,v in uv])


def box(center, size, region, sides):
    x,y,z = center
    a,b,c = [value/2 for value in size]
    p = [(x-a,y-b,z-c),(x+a,y-b,z-c),(x+a,y+b,z-c),(x-a,y+b,z-c),
         (x-a,y-b,z+c),(x+a,y-b,z+c),(x+a,y+b,z+c),(x-a,y+b,z+c)]
    fs = {'front':(0,1,5,4),'right':(1,2,6,5),'back':(2,3,7,6),
          'left':(3,0,4,7),'top':(4,5,6,7),'bottom':(3,2,1,0)}
    for side in sides:
        face([p[i] for i in fs[side]],region)


def rectangle(cx,cy,hx,hy,z):
    return [(cx-hx,cy-hy,z),(cx+hx,cy-hy,z),(cx+hx,cy+hy,z),(cx-hx,cy+hy,z)]


# 閉じた収納内や床下の面を省き、外側のシルエットと扉の隙間へ頂点を配分する。
box((0,0,.5),(1.46,.62,.78),1,['left','right','back'])
for left,right in [(-.73,-.005),(.005,.73)]:
    face([(left,-.327,.11),(right,-.327,.11),(right,-.327,.89),(left,-.327,.89)],1)
box((0,.015,.055),(1.38,.51,.11),2,['front','right','back','left'])
outer = rectangle(0,0,.77,.34,.90)
inner = rectangle(-.32,-.015,.315,.21,.90)
bottom = rectangle(-.32,-.015,.255,.155,.675)
lower_edge = rectangle(0,0,.77,.34,.872)
for i in range(4):
    j = (i+1)%4
    face([outer[i],outer[j],inner[j],inner[i]],0)
    face([inner[i],inner[j],bottom[j],bottom[i]],3)
    face([outer[j],outer[i],lower_edge[i],lower_edge[j]],0)
face(bottom,3)
box((0,.33,.97),(1.54,.025,.15),0,['front','right','back','left','top'])
for x in (-.11934,.11934):
    box((x,-.343,.69),(.12,.032,.021),0,['front','left','right','top','bottom'])

# 四角断面と4つの中心点で、低頂点数でも蛇口の曲がった輪郭を残す。
path = [Vector(p) for p in [(-.32,.265,.914),(-.32,.265,1.205),(-.32,.055,1.205),(-.32,.055,1.115)]]
rings = []
for i,point in enumerate(path):
    tangent = (path[min(i+1,3)]-path[max(i-1,0)]).normalized()
    x_axis = Vector((1,0,0))
    # 接線に直交する方向を使い、曲がり部分でも管断面の幅を維持する。
    cross_axis = tangent.cross(x_axis).normalized()
    rings.append([point+.024*(math.cos(j*math.tau/4)*x_axis+math.sin(j*math.tau/4)*cross_axis) for j in range(4)])
for level in range(3):
    for i in range(4):
        j=(i+1)%4
        face([rings[level][i],rings[level][j],rings[level+1][j],rings[level+1][i]],0,True,
             [(i/4,level/3),((i+1)/4,level/3),((i+1)/4,(level+1)/3),(i/4,(level+1)/3)])
face(rectangle(-.32,-.015,.035,.035,.676),2)
mesh = bpy.data.meshes.new('KitchenSinkLowVertexMesh')
mesh.from_pydata(vertices,[],faces)
mesh.update()
mesh.materials.append(material)
uv = mesh.uv_layers.new(name='UVMap')
for polygon,coords,smooth in zip(mesh.polygons,uv_faces,smoothing):
    polygon.use_smooth = smooth
    for loop,coord in zip(polygon.loop_indices,coords):
        uv.data[loop].uv = coord
geo = bpy.data.objects.new('GEO_KitchenSink_002',mesh)
scene.collection.objects.link(geo)
geo['stage_scale_baked'] = S
assert len(mesh.vertices)<=200

bpy.ops.mesh.primitive_cube_add(size=1,location=(0,0,.45*S))
col = bpy.context.object
col.name = 'COL_KitchenSink_002'
col.dimensions = (1.54*S,.68*S,.90*S)
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
scene.cursor.location=(0,0,0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
col.data.materials.append(material)
col.hide_render=True
col.display_type='WIRE'
bpy.context.view_layer.update()
stats = {}
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    # Assimp側で三角形化する。四角面を維持して不要なFBX頂点分割を抑える。
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)
    stats[obj.name]={'vertices':len(obj.data.vertices),'triangles':sum(len(p.vertices)-2 for p in obj.data.polygons),
                     'dimensions_blender_xyz':list(obj.dimensions)}
col.hide_set(True)
bpy.ops.object.select_all(action='DESELECT')
geo.select_set(True)
bpy.context.view_layer.objects.active=geo
scene.world=bpy.data.worlds.new('PreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.11,.115,.12,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.45
target=Vector((0,0,1.65))
camera=bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
scene.collection.objects.link(camera)
camera.location=(6,-9,7.7)
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO'
camera.data.ortho_scale=6.4
scene.camera=camera
for label,pos,power in [('Key',(-4,-5,8),1150),('Fill',(5,2,7),950)]:
    light=bpy.data.lights.new('PREVIEW_'+label,'AREA')
    light.energy=power
    light.size=5
    obj=bpy.data.objects.new(light.name,light)
    scene.collection.objects.link(obj)
    obj.location=pos
    obj.rotation_euler=(target-obj.location).to_track_quat('-Z','Y').to_euler()
scene.render.engine='CYCLES'
scene.cycles.samples=24
scene.cycles.use_denoising=True
scene.render.resolution_x=1100
scene.render.resolution_y=950
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.overlay.show_overlays=False
            space.region_3d.view_location=target
            space.region_3d.view_distance=8
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'kitchen_sink_v02.blend'))
texture.filepath='//textures/T_KitchenSink_002.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'kitchen_sink_v02.blend'))
scene.render.filepath=str(OUT/'preview_kitchen_sink_v02.png')
bpy.ops.render.render(write_still=True)
(OUT/'sink_manifest_v02.json').write_text(json.dumps({'scale_baked':S,'stats':stats},indent=2),encoding='utf-8')
print('SINK_V02_COMPLETE',json.dumps(stats))
