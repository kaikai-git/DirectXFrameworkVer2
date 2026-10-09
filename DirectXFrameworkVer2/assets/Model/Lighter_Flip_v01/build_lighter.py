import bpy, math, os
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
assert not (OUT/'lighter_flip_v01.blend').exists()
old_scenes = list(bpy.data.scenes)
scene = bpy.data.scenes.new('Lighter_Flip_v01')
bpy.context.window.scene = scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0
geo = bpy.data.collections.new('GEO_Lighter_v01')
col = bpy.data.collections.new('COL_LighterClosed_v01')
col_open = bpy.data.collections.new('COL_LighterOpen_v01')
preview = bpy.data.collections.new('PREVIEW_Only')
for collection in (geo,col,col_open,preview):
    scene.collection.children.link(collection)

mat = bpy.data.materials.new('MAT_Lighter_Image_v01')
mat.use_nodes = True
bsdf = mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Roughness'].default_value = .65
bsdf.inputs['Metallic'].default_value = .25
tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = bpy.data.images.load(str(OUT/'lighter_albedo_v01.png'))
tex.interpolation = 'Linear'
tex.extension = 'EXTEND'
mat.node_tree.nodes.active = tex
mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
REGIONS = {'front':(.025,.525,.475,.975),'back':(.525,.525,.975,.975),'metal':(.025,.025,.475,.475),'dark':(.525,.025,.725,.475),'wick':(.78,.025,.975,.225),'lid':(.78,.28,.975,.475)}

def move_collection(obj, collection):
    for previous in list(obj.users_collection):
        previous.objects.unlink(obj)
    collection.objects.link(obj)

def map_uv(obj, region, panel=False, flip=False):
    mesh = obj.data
    uv = mesh.uv_layers.get('UVMap') or mesh.uv_layers.new(name='UVMap')
    lo = [min(v.co[a] for v in mesh.vertices) for a in range(3)]
    hi = [max(v.co[a] for v in mesh.vertices) for a in range(3)]
    u0,v0,u1,v1 = REGIONS[region]
    for poly in mesh.polygons:
        normal = poly.normal
        axis = max(range(3),key=lambda a:abs(normal[a]))
        axes = (0,2) if panel else ((1,2) if axis==0 else (0,2) if axis==1 else (0,1))
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            a,b=axes
            u=(co[a]-lo[a])/max(hi[a]-lo[a],1e-9)
            v=(co[b]-lo[b])/max(hi[b]-lo[b],1e-9)
            if flip:
                u=1-u
            uv.data[li].uv=(u0+u*(u1-u0),v0+v*(v1-v0))
    mesh.materials.clear()
    mesh.materials.append(mat)

def box(name,location,dimensions,region='metal',bevel=0,panel=False,flip=False):
    bpy.ops.mesh.primitive_cube_add(size=1,location=location)
    obj=bpy.context.object
    obj.name=name
    obj.dimensions=dimensions
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if bevel:
        mod=obj.modifiers.new('LowPolyEdge','BEVEL')
        mod.width=bevel
        mod.segments=1
        bpy.ops.object.modifier_apply(modifier=mod.name)
    move_collection(obj,geo)
    map_uv(obj,region,panel,flip)
    return obj

def cylinder(name,location,radius,depth,region='metal',axis='Z',vertices=12):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=radius,depth=depth,location=location)
    obj=bpy.context.object
    obj.name=name
    if axis=='Y':
        obj.rotation_euler.x=math.pi/2
        bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    move_collection(obj,geo)
    map_uv(obj,region)
    return obj

body=box('GEO_LighterBody_001',(0,0,.018),(.038,.013,.036),bevel=.0014)
box('GEO_LighterFrontEnamel_001',(0,-.00652,.0175),(.033,.00035,.030),'front',.0006,True)
box('GEO_LighterBackEnamel_001',(0,.00652,.0175),(.033,.00035,.030),'back',.0006,True,True)
box('GEO_LighterInsert_001',(0,0,.036),(.033,.010,.0016),bevel=.0003)
box('GEO_LighterInsertRecess_001',(.003,0,.03685),(.023,.008,.0002),'dark')
cylinder('GEO_LighterHinge_001',(-.019,0,.036),.0016,.011,axis='Y')
for y in (-.004,0,.004):
    cylinder('GEO_LighterHingeBand_%03d'%(int((y+.004)*1000)+1),(-.019,y,.036),.00172,.0005,'dark','Y')

pivot=bpy.data.objects.new('GIMMICK_LighterLidPivot_001',None)
geo.objects.link(pivot)
pivot.location=(-.019,0,.036)
pivot.empty_display_size=.005
lid_parts=[]
for name,location,dimensions in [
    ('Top',(0,0,.0555),(.038,.013,.001)),
    ('Front',(0,-.006,.046),(.038,.001,.019)),
    ('Back',(0,.006,.046),(.038,.001,.019)),
    ('Left',(-.0185,0,.046),(.001,.011,.019)),
    ('Right',(.0185,0,.046),(.001,.011,.019))]:
    lid_parts.append(box('GEO_LighterLid'+name+'_001',location,dimensions,bevel=.0003))
lid_parts.append(box('GEO_LighterLidEnamelFront_001',(0,-.00662,.046),(.032,.00025,.014),'lid',.0004))
lid_parts.append(box('GEO_LighterLidEnamelBack_001',(0,.00662,.046),(.032,.00025,.014),'lid',.0004))
bpy.context.view_layer.update()
for obj in lid_parts:
    obj.parent=pivot
    obj.matrix_parent_inverse=pivot.matrix_world.inverted()
pivot.rotation_euler.y=math.radians(-108)
pivot['closed_angle_degrees']=0.0
pivot['open_angle_degrees']=-108.0

def perforated_plate(name,y):
    verts=[]
    faces=[]
    x0,x1=-.0005,.0155
    z0,z1=.037,.050
    cols,rows=4,2
    half_w=(x1-x0)/cols/2
    half_h=(z1-z0)/rows/2
    for row in range(rows):
        for column in range(cols):
            cx=x0+(column+.5)*(x1-x0)/cols
            cz=z0+(row+.5)*(z1-z0)/rows
            start=len(verts)
            for depth in (y-.00025,y+.00025):
                for inner in (False,True):
                    for k in range(8):
                        a=2*math.pi*k/8
                        ca,sa=math.cos(a),math.sin(a)
                        if inner:
                            dx,dz=.001*ca,.001*sa
                        else:
                            dx,dz=[(half_w,0),(half_w,half_h),(0,half_h),(-half_w,half_h),(-half_w,0),(-half_w,-half_h),(0,-half_h),(half_w,-half_h)][k]
                        verts.append((cx+dx,depth,cz+dz))
            for k in range(8):
                j=(k+1)%8
                faces.extend([(start+k,start+j,start+8+j,start+8+k),(start+16+k,start+24+k,start+24+j,start+16+j),(start+8+k,start+8+j,start+24+j,start+24+k)])
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    geo.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=.000001)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    map_uv(obj,'metal')
    return obj

perforated_plate('GEO_LighterWindguardFront_001',-.0044)
perforated_plate('GEO_LighterWindguardBack_001',.0044)
for x,name in ((-.0005,'Left'),(.0155,'Right')):
    box('GEO_LighterWindguard'+name+'_001',(x,0,.0435),(.0005,.0088,.013),bevel=.0001)
for y in (-.0038,.0038):
    box('GEO_LighterWheelSupport_%03d'%(1 if y<0 else 2),(-.0085,y,.039),(.0035,.0012,.006),bevel=.0005)
verts=[]
faces=[]
for y in (-.003,.003):
    for k in range(32):
        angle=2*math.pi*k/32
        radius=.0041 if k%2==0 else .00365
        verts.append((-.0085+radius*math.cos(angle),y,.042+radius*math.sin(angle)))
for k in range(32):
    j=(k+1)%32
    faces.append((k,j,32+j,32+k))
faces.extend([tuple(range(31,-1,-1)),tuple(range(32,64))])
mesh=bpy.data.meshes.new('LighterWheelMesh_001')
mesh.from_pydata(verts,[],[tuple(reversed(face)) for face in faces])
mesh.update()
wheel=bpy.data.objects.new('GEO_LighterSparkWheel_001',mesh)
geo.objects.link(wheel)
map_uv(wheel,'dark')
cylinder('GEO_LighterWheelAxle_001',(-.0085,0,.042),.0011,.009,'metal','Y')
cylinder('GEO_LighterWick_001',(.0075,0,.0395),.00085,.004,'wick',vertices=8)
cylinder('GEO_LighterWickChar_001',(.0075,0,.0416),.00088,.0007,'dark',vertices=8)
cylinder('GEO_LighterFuelScrew_001',(-.008,0,-.00005),.002,.0002,'dark',vertices=12)

collider=box('COL_LighterBody_001',(0,0,.028),(.038,.013,.056),'metal')
move_collection(collider,col)
collider.data.materials.clear()
col.hide_viewport=True
col.hide_render=True
for name,location,dimensions in [('COL_LighterOpenBody_001',(0,0,.025),(.038,.013,.050)),('COL_LighterOpenLid_001',(0,0,.046),(.038,.013,.020))]:
    obj=box(name,location,dimensions)
    obj.data.materials.clear()
    move_collection(obj,col_open)
    if 'Lid' in name:
        obj.parent=pivot
        from mathutils import Matrix
        obj.matrix_parent_inverse=Matrix.Translation(-pivot.location)
col_open.hide_viewport=True
col_open.hide_render=True
scene['closed_dimensions_m']=[.038,.013,.056]
scene['note']='閉じた状態は蓋ピボットのY回転0度。DX静的メッシュ用FBXは開閉を別ファイルで出力。'

world=bpy.data.worlds.new('PreviewWorld')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.17,.20,.24,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.3
scene.world=world
def point_at(obj,target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
camera_data=bpy.data.cameras.new('PreviewCamera')
camera=bpy.data.objects.new('PREVIEW_Camera',camera_data)
preview.objects.link(camera)
camera.location=(.075,-.14,.085)
point_at(camera,(-.008,0,.031))
camera_data.type='ORTHO'
camera_data.ortho_scale=.105
camera_data.clip_start=.001
camera_data.clip_end=10
scene.camera=camera
for name,position,power,size in [('Key',(.03,-.06,.12),1.7,.10),('Fill',(-.08,-.02,.055),.7,.08),('Rim',(.02,.065,.10),2,.08)]:
    data=bpy.data.lights.new(name,'AREA')
    data.energy=power*.12
    data.shape='DISK'
    data.size=size
    obj=bpy.data.objects.new('PREVIEW_'+name,data)
    preview.objects.link(obj)
    obj.location=position
    point_at(obj,(0,0,.03))
scene.render.engine='CYCLES'
scene.cycles.samples=32
scene.render.resolution_x=900
scene.render.resolution_y=1000
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.film_transparent=True
scene.render.filepath=str(OUT/'lighter_preview_v01.png')
scene.view_settings.view_transform='AgX'
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.clip_start=.0005
        space.clip_end=100
        space.region_3d.view_distance=.13
        space.region_3d.view_location=(-.009,0,.03)
        space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
        space.shading.type='MATERIAL'
        space.overlay.show_overlays=False
bpy.ops.object.select_all(action='DESELECT')
body.select_set(True)
bpy.context.view_layer.objects.active=body
tex.image.filepath='//lighter_albedo_v01.png'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'lighter_flip_v01.blend'),relative_remap=False)
print('GEO objects',len([o for o in geo.objects if o.type=='MESH']))
print('Triangles',sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in geo.objects if o.type=='MESH'))
