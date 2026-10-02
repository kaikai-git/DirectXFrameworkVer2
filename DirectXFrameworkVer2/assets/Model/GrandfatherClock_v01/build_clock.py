import bpy, bmesh, math, json
from pathlib import Path
from mathutils import Vector, Matrix

OUT=Path(__file__).resolve().parent
assert not (OUT/'grandfather_clock_v01.blend').exists() or Path(bpy.data.filepath)==OUT/'grandfather_clock_v01.blend'
assert not bpy.data.is_dirty
old_scenes=list(bpy.data.scenes)
scene=bpy.data.scenes.new('GrandfatherClock_v01')
bpy.context.window.scene=scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=1
collections={}
for name in ('GEO_Clock_v01','GIMMICK_Clock_v01','COL_Clock_v01','PREVIEW_Only'):
    col=bpy.data.collections.new(name)
    scene.collection.children.link(col)
    collections[name]=col
mat=bpy.data.materials.new('MAT_ClockAtlas_v01')
mat.use_nodes=True
bsdf=mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Roughness'].default_value=.68
bsdf.inputs['Metallic'].default_value=0
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=bpy.data.images.load(str(OUT/'clock_albedo_v01.png'))
mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
metal=mat.copy()
metal.name='MAT_ClockBrass_v01'
metal.node_tree.nodes.get('Principled BSDF').inputs['Metallic'].default_value=.55
metal.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.43
regions={'wood':(8,8,1016,1016),'dark':(1032,8,2040,504),'brass':(1032,520,2040,1016),'dial':(0,1024,1024,2048),'panel':(1024,1024,2048,2048)}
body=[]

def uv_point(region,u,v):
    x0,y0,x1,y1=regions[region]
    return ((x0+(x1-x0)*u)/2048,1-(y1-(y1-y0)*v)/2048)

def make_mesh(name,verts,faces,region='wood',collection='GEO_Clock_v01',uv_faces=None):
    mesh=bpy.data.meshes.new(name+'_Mesh')
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    collections[collection].objects.link(obj)
    mesh.materials.append(metal if region=='brass' else mat)
    uv=mesh.uv_layers.new(name='UVMap')
    extents=[max(v[a] for v in verts)-min(v[a] for v in verts) for a in range(3)]
    minima=[min(v[a] for v in verts) for a in range(3)]
    for p in mesh.polygons:
        normal=p.normal
        axes=(0,2) if abs(normal.y)>.4 else ((1,2) if abs(normal.x)>.4 else (0,1))
        for k,li in enumerate(p.loop_indices):
            v=verts[mesh.loops[li].vertex_index]
            coords=uv_faces[p.index][k] if uv_faces else tuple((v[a]-minima[a])/max(extents[a],.000001) for a in axes)
            uv.data[li].uv=uv_point(region,*coords)
    bm=bmesh.new();bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.to_mesh(mesh);bm.free()
    return obj

def box(name,center,dimensions,region='wood',group=body):
    cx,cy,cz=center;w,d,h=[x/2 for x in dimensions]
    verts=[(cx+x*w,cy+y*d,cz+z*h) for x,y,z in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
    obj=make_mesh(name,verts,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],region)
    if group is not None:
        group.append(obj)
    return obj

def molding(name,z0,z1,width,depth,topscale=1,region='wood'):
    w,d=width/2,depth/2;c=.035
    contour=[(-w+c,-d),(w-c,-d),(w,-d+c),(w,d-c),(w-c,d),(-w+c,d),(-w,d-c),(-w,-d+c)]
    verts=[(x*s,y*s,z) for z,s in [(z0,1),(z1,topscale)] for x,y in contour]
    faces=[tuple(reversed(range(8))),tuple(range(8,16))]+[(i,(i+1)%8,(i+1)%8+8,i+8) for i in range(8)]
    obj=make_mesh(name,verts,faces,region)
    if name=='Cabinet':
        for poly in obj.data.polygons:
            if poly.normal.y < -.99:
                for li in poly.loop_indices:
                    co=obj.data.vertices[obj.data.loops[li].vertex_index].co
                    obj.data.uv_layers.active.data[li].uv=uv_point('panel',(co.x+w-c)/(width-2*c),(co.z-z0)/(z1-z0))
    body.append(obj)

def cylinder(name,center,radius,height,n=8,region='brass',axis='Z',group=body):
    verts=[]
    for side in (-.5,.5):
        for i in range(n):
            a=i*math.tau/n
            v=(radius*math.cos(a),radius*math.sin(a),height*side)
            if axis=='Y':
                v=(v[0],v[2],v[1])
            verts.append(tuple(center[k]+v[k] for k in range(3)))
    faces=[tuple(reversed(range(n))),tuple(range(n,n*2))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    obj=make_mesh(name,verts,faces,region)
    if group is not None:
        group.append(obj)
    return obj

molding('PlinthFoot',.0,.075,.66,.42,.96)
molding('PlinthBead',.075,.135,.65,.4,.9)
molding('PedestalLip',.565,.635,.65,.40,.96)
molding('HoodLower',1.965,2.005,.65,.39,1.045)
molding('HoodCornice',2.005,2.067,.72,.43,.94)
molding('HoodTop',2.067,2.096,.68,.405,.91)
molding('Cabinet',.125,.57,.568,.326,1)
box('Back',(0,.145,1.30),(.55,.035,1.34),'dark')
for x in (-.275,.275):
    box('CaseSide',(x,.015,1.30),(.040,.30,1.34))
box('InteriorFloor',(0,0,.647),(.55,.30,.022),'dark')
box('InteriorRoof',(0,0,1.953),(.55,.30,.022),'dark')
for side in (-1,1):
    cylinder('OctagonalColumn',(side*.263,-.191,1.307),.027,1.25,8,'wood')
    for z in (.672,1.939):
        box('ColumnCollar',(side*.263,-.191,z),(.071,.065,.040))
box('DoorBottomRail',(0,-.165,.680),(.487,.050,.045))
box('DialDivider',(0,-.162,1.454),(.487,.045,.039))
box('DoorTopRail',(0,-.160,1.962),(.487,.045,.029))

cx,cy,cz=0,-.200,1.718
n=48
verts=[(cx+.204*math.sin(i*math.tau/n),cy,cz+.204*math.cos(i*math.tau/n)) for i in range(n)]
uv=[(.5+.5*math.sin(i*math.tau/n),.5+.5*math.cos(i*math.tau/n)) for i in range(n)]
body.append(make_mesh('RomanDial',verts,[tuple(range(n))],'dial',uv_faces=[uv]))
n=32
ring=[(.205,-.207),(.219,-.228),(.237,-.196)]
verts=[(r*math.sin(i*math.tau/n),y,cz+r*math.cos(i*math.tau/n)) for r,y in ring for i in range(n)]
faces=[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for j in range(2) for i in range(n)]
body.append(make_mesh('BrassBezel',verts,faces,'brass'))

for x in (-.096,.096):
    box('WeightCord',(x,-.032,1.208),(.005,.005,.436),'brass')
    cylinder('BrassWeight',(x,-.032,.947),.029,.22,8,'brass')

pendulum=[]
box('PendulumRod',(0,-.092,1.078),(.012,.012,.71),'brass',pendulum)
n=16
verts=[(0,-.132,.782)]+[(.095*math.sin(i*math.tau/n),-.123,.782+.095*math.cos(i*math.tau/n)) for i in range(n)]+[(.108*math.sin(i*math.tau/n),-.096,.782+.108*math.cos(i*math.tau/n)) for i in range(n)]
faces=[(0,1+i,1+(i+1)%n) for i in range(n)]+[(1+i,17+i,17+(i+1)%n,1+(i+1)%n) for i in range(n)]+[tuple(range(17,33))]
pendulum.append(make_mesh('PendulumBob',verts,faces,'brass'))

def extruded_shape(name,points,depth,region='dark',collection='GIMMICK_Clock_v01'):
    n=len(points)
    verts=[(x,y,z) for y in (-depth/2,depth/2) for x,z in points]
    faces=[tuple(reversed(range(n))),tuple(range(n,n*2))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    return make_mesh(name,verts,faces,region,collection)

crown=extruded_shape('CarvedCrest',[(-.22,0),(-.21,.05),(-.147,.035),(-.123,.065),(-.16,.096),(-.097,.10),(-.055,.135),(-.020,.132),(0,.174),(.020,.132),(.055,.135),(.097,.10),(.16,.096),(.123,.065),(.147,.035),(.21,.05),(.22,0)],.037,'wood','GEO_Clock_v01')
crown.location=(0,-.02,2.092)
body.append(crown)
for side in (-1,1):
    outer=[(side*(.175+.049*math.cos(math.radians(a))),.045+.049*math.sin(math.radians(a))) for a in (40,90,140,190,240,290)]
    inner=[(side*(.175+.024*math.cos(math.radians(a))),.045+.024*math.sin(math.radians(a))) for a in (290,240,190,140,90,40)]
    scroll=extruded_shape('CrestScroll',outer+inner,.032,'wood','GEO_Clock_v01')
    scroll.location=(0,-.075,2.093)
    body.append(scroll)
cylinder('CrestMedallion',(0,-.050,2.160),.037,.018,8,'brass','Y')

minute=extruded_shape('GIMMICK_ClockMinuteHand_001',[(0,-.035),(-.013,-.017),(-.007,.100),(-.020,.137),(0,.184),(.020,.137),(.007,.100),(.013,-.017)],.005)
hour=extruded_shape('GEO_ClockHourHand_001',[(0,-.028),(-.014,-.008),(-.007,.063),(-.023,.075),(-.022,.095),(0,.134),(.022,.095),(.023,.075),(.007,.063),(.014,-.008)],.006,'dark','GEO_Clock_v01')
hour.location=(0,-.237,cz)
hour.rotation_euler.y=math.radians(95)
socket=bpy.data.objects.new('GIMMICK_MinuteHandSocket_001',None)
collections['GIMMICK_Clock_v01'].objects.link(socket)
socket.location=(0,-.249,cz)
socket.empty_display_type='ARROWS'
socket.empty_display_size=.08
socket['purpose']='Attach collected minute hand here; local Y is the rotation axis.'
minute.parent=socket
minute.rotation_euler.y=math.radians(60)
minute['gimmick_role']='Collectible minute hand; hide or detach until installed.'
pin=cylinder('ClockSpindle',(0,-.260,cz),.013,.020,8,'brass','Y')

def join_objects(objects,name,origin=(0,0,0)):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join()
    result=bpy.context.object
    result.name=name
    scene.cursor.location=origin
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    return result

body_obj=join_objects(body,'GEO_GrandfatherClockBody_001')
pendulum_obj=join_objects(pendulum,'GIMMICK_ClockPendulum_001',(0,-.092,1.433))
for c in list(pendulum_obj.users_collection):
    c.objects.unlink(pendulum_obj)
collections['GIMMICK_Clock_v01'].objects.link(pendulum_obj)
pendulum_obj['gimmick_role']='Pendulum pivot at upper rod; local Y rotation.'

collider=box('COL_GrandfatherClockBody_001',(0,0,1.055),(.66,.42,2.11),'dark',None)
pickup=box('COL_ClockMinuteHand_001',(0,0,.073),(.046,.020,.224),'dark',None)
pickup.parent=socket
pickup.rotation_euler.y=math.radians(60)
for obj in (collider,pickup):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    collections['COL_Clock_v01'].objects.link(obj)
    obj.data.materials.clear()
collections['COL_Clock_v01'].hide_render=True
collections['COL_Clock_v01'].hide_viewport=True

counts={o.name:len(o.data.polygons) for o in (body_obj,hour,minute,pendulum_obj)}
print(json.dumps({'triangles':counts,'total':sum(counts.values())},indent=2))
assert 850<=sum(counts.values())<=1100

world=bpy.data.worlds.new('ClockPreviewWorld')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.12,.15,.18,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.35
scene.world=world
def aim(obj,target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
cam_data=bpy.data.cameras.new('PreviewCamera')
camera=bpy.data.objects.new('PREVIEW_Camera',cam_data)
collections['PREVIEW_Only'].objects.link(camera)
camera.location=(2.9,-6.5,2.65)
aim(camera,(0,0,1.14))
cam_data.type='ORTHO';cam_data.ortho_scale=2.65
scene.camera=camera
for name,pos,power,size,color in [('Key',(-2,-3,3.7),210,3,(1,.87,.69)),('Fill',(2,-2,2.8),130,2.5,(.7,.83,1)),('Rim',(0,1,3.5),250,2,(1,.80,.53))]:
    data=bpy.data.lights.new(name,'AREA');data.energy=power;data.shape='DISK';data.size=size;data.color=color
    light=bpy.data.objects.new('PREVIEW_'+name,data);collections['PREVIEW_Only'].objects.link(light)
    light.location=pos;aim(light,(0,0,1.1))
scene.render.engine='CYCLES';scene.cycles.samples=48
scene.render.resolution_x=900;scene.render.resolution_y=1300;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG';scene.render.film_transparent=True
scene.render.filepath=str(OUT/'clock_preview_v01.png')
scene.view_settings.view_transform='AgX'
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.shading.type='MATERIAL';space.overlay.show_overlays=False
        space.region_3d.view_perspective='ORTHO'
        space.region_3d.view_distance=3.4
        space.region_3d.view_location=(0,0,1.13)
        space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
        space.clip_start=.01
scene.cursor.location=(0,0,0)
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=body_obj
tex.image.filepath='//clock_albedo_v01.png'
bpy.data.orphans_purge(do_recursive=True)
old_save=bpy.context.preferences.filepaths.save_version
try:
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'grandfather_clock_v01.blend'),relative_remap=False)
finally:
    bpy.context.preferences.filepaths.save_version=old_save
tex.image.reload()
bpy.ops.render.render(write_still=True)
