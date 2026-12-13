import bpy, bmesh, math
from pathlib import Path
from mathutils import Vector, Quaternion

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
assert not (AUTHORING/'crowbar_v01.blend').exists()
old_scenes=list(bpy.data.scenes)
scene=bpy.data.scenes.new('Crowbar_v01')
bpy.context.window.scene=scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=1
geo=bpy.data.collections.new('GEO_Crowbar_v01')
col=bpy.data.collections.new('COL_Crowbar_v01')
preview=bpy.data.collections.new('PREVIEW_Only')
for c in (geo,col,preview):
    scene.collection.children.link(c)
mat=bpy.data.materials.new('MAT_Crowbar_Image_v01')
mat.use_nodes=True
bsdf=mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Metallic'].default_value=.35
bsdf.inputs['Roughness'].default_value=.65
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=bpy.data.images.load(str(OUT/'crowbar_albedo_v01.png'))
tex.extension='EXTEND'
tex.interpolation='Linear'
mat.node_tree.nodes.active=tex
mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])

path=[(Vector((.018,0,0)),.019,.0012),(Vector((.008,0,.030)),.016,.0045),(Vector((0,0,.065)),.012,.012),(Vector((0,0,.530)),.012,.012),(Vector((0,0,.575)),.012,.012)]
for angle in (20,40,60,80,100,120,140,160,175):
    a=math.radians(angle)
    flatten=max(0,(angle-100)/75)
    path.append((Vector((-.047+.047*math.cos(a),0,.575+.047*math.sin(a))),.012+.007*flatten,.012-.0082*flatten))
end_angle=math.radians(175)
tip_tangent=Vector((-math.sin(end_angle),0,math.cos(end_angle)))
tip_normal=Vector((tip_tangent.z,0,-tip_tangent.x))
tip_base=path[-1][0]
tip_length=.036
path.append((tip_base+tip_tangent*tip_length,.023,.0012))
verts=[];faces=[];face_uv=[]
for i,(center,width,thickness) in enumerate(path):
    if i==0:
        tangent=(path[1][0]-center).normalized()
    elif i>=len(path)-2:
        tangent=tip_tangent
    else:
        tangent=(path[i+1][0]-path[i-1][0]).normalized()
    normal=Vector((tangent.z,0,-tangent.x))
    for k in range(8):
        a=2*math.pi*k/8
        co=center+Vector((0,width*math.cos(a),0))+normal*thickness*math.sin(a)
        verts.append(tuple(co))
for i in range(len(path)-1):
    paint=i==2 or i==3
    u0,u1=(.02,.48) if paint else (.54,.96)
    for k in range(8):
        j=(k+1)%8
        faces.append((i*8+k,(i+1)*8+k,(i+1)*8+j,i*8+j))
        if paint:
            va=.04+(path[i][0].z-.065)/(.575-.065)*.92
            vb=.04+(path[i+1][0].z-.065)/(.575-.065)*.92
        else:
            va=.03+i/(len(path)-1)*.94
            vb=.03+(i+1)/(len(path)-1)*.94
        face_uv.append([(u0+(u1-u0)*k/8,va),(u0+(u1-u0)*k/8,vb),(u0+(u1-u0)*(k+1)/8,vb),(u0+(u1-u0)*(k+1)/8,va)])
faces.extend([tuple(range(8)),tuple(range(len(verts)-1,len(verts)-9,-1))])
for face in faces[-2:]:
    face_uv.append([(.75+.18*math.cos(2*math.pi*k/8),.5+.4*math.sin(2*math.pi*k/8)) for k in range(8)])
mesh=bpy.data.meshes.new('CrowbarSweep_001')
mesh.from_pydata(verts,[],faces)
mesh.update()
obj=bpy.data.objects.new('GEO_Crowbar_001',mesh)
geo.objects.link(obj)
mesh.materials.append(mat)
uv=mesh.uv_layers.new(name='UVMap')
for p,coords in zip(mesh.polygons,face_uv):
    for li,co in zip(p.loop_indices,coords):
        uv.data[li].uv=co
bm=bmesh.new();bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bm.to_mesh(mesh);bm.free()

cutter_verts=[]
notch=[(-.0038,tip_length+.015),(.0038,tip_length+.015),(0,tip_length-.018)]
for thickness in (-.03,.03):
    for width,length in notch:
        cutter_verts.append(tuple(tip_base+tip_tangent*length+Vector((0,width,0))+tip_normal*thickness))
cutter_mesh=bpy.data.meshes.new('TemporaryNotch')
cutter_mesh.from_pydata(cutter_verts,[],[(2,1,0),(3,4,5),(0,1,4,3),(1,2,5,4),(2,0,3,5)])
cutter_mesh.materials.append(mat)
cutter_uv=cutter_mesh.uv_layers.new(name='UVMap')
for p in cutter_mesh.polygons:
    for k,li in enumerate(p.loop_indices):
        cutter_uv.data[li].uv=(.60+.05*(k%2),.50+.1*(k//2))
bm=bmesh.new();bm.from_mesh(cutter_mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bm.to_mesh(cutter_mesh);bm.free()
cutter=bpy.data.objects.new('TemporaryNotch',cutter_mesh)
geo.objects.link(cutter)
bpy.ops.object.select_all(action='DESELECT')
obj.select_set(True)
bpy.context.view_layer.objects.active=obj
modifier=obj.modifiers.new('ClawSlot','BOOLEAN')
modifier.operation='DIFFERENCE'
modifier.solver='EXACT'
modifier.object=cutter
bpy.ops.object.modifier_apply(modifier=modifier.name)
bpy.data.objects.remove(cutter,do_unlink=True)
tri=obj.modifiers.new('GameTriangles','TRIANGULATE')
bpy.ops.object.modifier_apply(modifier=tri.name)
obj['model_version']='v01'
obj['collider_collection']='COL_Crowbar_v01'
assert len(obj.data.polygons)<=800
print('GEO vertices',len(obj.data.vertices),'triangles',len(obj.data.polygons))

def collider_box(name,a,b,width,depth):
    a,b=Vector(a),Vector(b)
    center=(a+b)/2
    bpy.ops.mesh.primitive_cube_add(size=1,location=center)
    box=bpy.context.object
    box.name=name
    box.dimensions=(width,depth,(b-a).length)
    box.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler()
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for collection in list(box.users_collection):
        collection.objects.unlink(box)
    col.objects.link(box)
    box['render_object']='GEO_Crowbar_001'
collider_box('COL_CrowbarShaft_001',(0,0,.05),(0,0,.575),.024,.024)
collider_box('COL_CrowbarFlatEnd_001',(.018,0,0),(0,0,.066),.013,.038)
collider_box('COL_CrowbarCrown_001',(-.004,0,.583),(-.081,0,.596),.040,.026)
collider_box('COL_CrowbarClaw_001',(-.090,0,.59),tuple(path[-1][0]),.012,.046)
col.hide_render=True
col.hide_viewport=True

world=bpy.data.worlds.new('PreviewWorld')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.17,.20,.24,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.35
scene.world=world
def point_at(obj,target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
camera_data=bpy.data.cameras.new('PreviewCamera')
camera=bpy.data.objects.new('PREVIEW_Camera',camera_data)
preview.objects.link(camera)
camera.location=(1.45,-1.45,1.10)
point_at(camera,(-.035,0,.315))
camera.rotation_euler=(camera.rotation_euler.to_quaternion()@Quaternion((0,0,1),math.radians(-17))).to_euler()
camera_data.type='ORTHO'
camera_data.ortho_scale=.77
camera_data.clip_start=.001
scene.camera=camera
for name,position,power,size in [('Key',(.6,-.8,1.1),22,.8),('Fill',(-.5,-.3,.7),8,.7),('Rim',(-.4,.7,.8),28,.7)]:
    data=bpy.data.lights.new(name,'AREA');data.energy=power;data.shape='DISK';data.size=size
    light=bpy.data.objects.new('PREVIEW_'+name,data);preview.objects.link(light)
    light.location=position;point_at(light,(-.02,0,.32))
scene.render.engine='CYCLES'
scene.cycles.samples=32
scene.render.resolution_x=800
scene.render.resolution_y=1100
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.film_transparent=True
scene.render.filepath=str(OUT/'crowbar_preview_v01.png')
scene.view_settings.view_transform='AgX'
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.clip_start=.001
        space.clip_end=100
        space.region_3d.view_perspective='ORTHO'
        space.region_3d.view_distance=.9
        space.region_3d.view_location=(-.035,0,.315)
        space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
        space.shading.type='MATERIAL'
        space.overlay.show_overlays=False
bpy.ops.object.select_all(action='DESELECT')
tex.image.filepath='//crowbar_albedo_v01.png'
bpy.data.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'crowbar_v01.blend'),relative_remap=False)
tex.image.reload()
