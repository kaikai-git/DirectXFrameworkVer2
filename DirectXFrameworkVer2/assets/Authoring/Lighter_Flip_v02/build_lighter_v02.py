import bpy, math, shutil
from pathlib import Path
from mathutils import Matrix, Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
assert bpy.data.filepath.lower().endswith('lighter_flip_v01.blend')
assert not (AUTHORING/'lighter_flip_v02.blend').exists()
OUT.mkdir(parents=True,exist_ok=True)
shutil.copy2(OUT.parent/'Lighter_Flip_v01/lighter_albedo_v01.png',OUT/'lighter_albedo_v02.png')
scene=bpy.context.scene
scene.name='Lighter_Flip_v02'
geo=bpy.data.collections['GEO_Lighter_v01']
geo.name='GEO_Lighter_v02'
pivot=bpy.data.objects['GIMMICK_LighterLidPivot_001']
pivot.name='GIMMICK_LighterLidPivot_002'
pivot.rotation_euler.y=0
for obj in list(geo.objects):
    if obj.type=='MESH':
        bpy.data.objects.remove(obj,do_unlink=True)
for collection in list(scene.collection.children):
    if collection.name.startswith('COL_'):
        collection.name=collection.name.replace('v01','v02')
        for obj in collection.objects:
            obj.name=obj.name.replace('_001','_002')
mat=bpy.data.materials.new('MAT_Lighter_Image_v02')
mat.use_nodes=True
bsdf=mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Metallic'].default_value=.25
bsdf.inputs['Roughness'].default_value=.65
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=bpy.data.images.load(str(OUT/'lighter_albedo_v02.png'))
tex.interpolation='Linear'
tex.extension='EXTEND'
mat.node_tree.nodes.active=tex
mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
REGIONS={'front':(.025,.525,.475,.975),'back':(.525,.525,.975,.975),'metal':(.025,.025,.475,.475),'dark':(.525,.025,.725,.475),'wick':(.78,.025,.975,.225),'lid':(.78,.28,.975,.475)}

def mesh_object(name,verts,faces,regions=None,parent=None):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    geo.objects.link(obj)
    mesh.materials.append(mat)
    uv=mesh.uv_layers.new(name='UVMap')
    for poly in mesh.polygons:
        region=regions[poly.index] if regions else 'metal'
        if isinstance(region,tuple):
            region,flip=region
        else:
            flip=False
        axis=max(range(3),key=lambda a:abs(poly.normal[a]))
        a,b=(1,2) if axis==0 else (0,2) if axis==1 else (0,1)
        coords=[mesh.vertices[i].co for i in poly.vertices]
        lo_a=min(c[a] for c in coords);hi_a=max(c[a] for c in coords)
        lo_b=min(c[b] for c in coords);hi_b=max(c[b] for c in coords)
        u0,v0,u1,v1=REGIONS[region]
        for li in poly.loop_indices:
            co=mesh.vertices[mesh.loops[li].vertex_index].co
            u=(co[a]-lo_a)/max(hi_a-lo_a,1e-9)
            v=(co[b]-lo_b)/max(hi_b-lo_b,1e-9)
            if flip:
                u=1-u
            uv.data[li].uv=(u0+u*(u1-u0),v0+v*(v1-v0))
    if parent:
        obj.parent=parent
        obj.matrix_parent_inverse=Matrix.Translation(-parent.location)
    return obj

def outline(w,d,r):
    return [(-w/2+r,-d/2),(w/2-r,-d/2),(w/2,-d/2+r),(w/2,d/2-r),(w/2-r,d/2),(-w/2+r,d/2),(-w/2,d/2-r),(-w/2,-d/2+r)]

points=outline(.038,.013,.0014)
verts=[(x,y,z) for z in (0,.036) for x,y in points]
faces=[(k,(k+1)%8,(k+1)%8+8,k+8) for k in range(8)]+[tuple(range(7,-1,-1)),tuple(range(8,16))]
regions=['front','metal','metal','metal',('back',True),'metal','metal','metal','metal','metal']
mesh_object('GEO_LighterBody_002',verts,faces,regions)

outer=outline(.038,.013,.0010)
inner=outline(.036,.011,.0005)
verts=[(x,y,z) for points,z in ((outer,.0365),(outer,.056),(inner,.0365),(inner,.055)) for x,y in points]
faces=[];regions=[]
for k in range(8):
    j=(k+1)%8
    faces.append((k,j,j+8,k+8));regions.append('lid' if k in (0,4) else 'metal')
for k in range(8):
    j=(k+1)%8
    faces.append((k+16,k+24,j+24,j+16));regions.append('metal')
faces.extend([tuple(range(8,16)),tuple(range(31,23,-1))]);regions.extend(['metal','dark'])
for k in range(8):
    j=(k+1)%8
    faces.append((k,k+16,j+16,j));regions.append('metal')
mesh_object('GEO_LighterLid_002',verts,faces,regions,pivot)

def cylinder(name,center,radius,length,sides,axis='Y',region='metal',teeth=False,cap_region=None):
    verts=[]
    for end in (-length/2,length/2):
        for k in range(sides):
            angle=2*math.pi*k/sides
            r=radius*(.86 if teeth and k%2 else 1)
            co=(r*math.cos(angle),end,r*math.sin(angle)) if axis=='Y' else (r*math.cos(angle),r*math.sin(angle),end)
            verts.append(tuple(co[a]+center[a] for a in range(3)))
    faces=[(k,(k+1)%sides,(k+1)%sides+sides,k+sides) for k in range(sides)]
    faces.extend([tuple(range(sides-1,-1,-1)),tuple(range(sides,2*sides))])
    if axis=='Y':
        faces=[tuple(reversed(face)) for face in faces]
    return mesh_object(name,verts,faces,[region]*sides+[cap_region or region]*2)

cylinder('GEO_LighterHinge_002',(-.019,0,.036),.0016,.011,8)
cylinder('GEO_LighterSparkWheel_002',(-.0085,0,.042),.0041,.006,16,region='dark',teeth=True)

plates=[
    [(-.0005,-.0044,.037),(.0155,-.0044,.037),(.0155,-.0044,.050),(-.0005,-.0044,.050)],
    [(-.0005,-.0040,.050),(.0151,-.0040,.050),(.0151,-.0040,.037),(-.0005,-.0040,.037)],
    [(-.0005,.0044,.050),(.0155,.0044,.050),(.0155,.0044,.037),(-.0005,.0044,.037)],
    [(-.0005,.0040,.037),(.0151,.0040,.037),(.0151,.0040,.050),(-.0005,.0040,.050)],
    [(.0155,-.0044,.037),(.0155,.0044,.037),(.0155,.0044,.050),(.0155,-.0044,.050)],
    [(.0151,-.004,.050),(.0151,.004,.050),(.0151,.004,.037),(.0151,-.004,.037)]]
verts=[co for plate in plates for co in plate]
faces=[tuple(range(i*4,i*4+4)) for i in range(6)]
guard=mesh_object('GEO_LighterWindguard_002',verts,faces)
for poly in guard.data.polygons:
    for li,co in zip(poly.loop_indices,[(.025,.025),(.475,.025),(.475,.475),(.025,.475)]):
        guard.data.uv_layers.active.data[li].uv=co

verts=[];faces=[]
for back in (False,True):
    y=.00449 if back else -.00449
    for row in range(2):
        for column in range(3):
            x=.0022+column*.0052
            z=.041+row*.0054
            r=.0010
            start=len(verts)
            verts.extend([(x-r,y,z),(x,y,z-r),(x+r,y,z),(x,y,z+r)])
            face=(start,start+1,start+2,start+3)
            faces.append(tuple(reversed(face)) if back else face)
mesh_object('GEO_LighterVentMarks_002',verts,faces,['dark']*len(faces))

def box(name,center,dimensions):
    x,y,z=[d/2 for d in dimensions]
    verts=[(sx*x+center[0],sy*y+center[1],sz*z+center[2]) for sx,sy,sz in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
    faces=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    return mesh_object(name,verts,faces)
box('GEO_LighterInsert_002',(0,0,.036),(.033,.010,.0016))
box('GEO_LighterWheelSupportLeft_002',(-.0085,-.0038,.039),(.0035,.0012,.006))
box('GEO_LighterWheelSupportRight_002',(-.0085,.0038,.039),(.0035,.0012,.006))
cylinder('GEO_LighterWick_002',(.0075,0,.0395),.00085,.004,6,'Z','wick',cap_region='dark')
verts=[];faces=[]
for end in (-1,1):
    start=len(verts)
    for k in range(6):
        angle=2*math.pi*k/6
        verts.append((-.0085+.0011*math.cos(angle),end*.00455,.042+.0011*math.sin(angle)))
    face=tuple(range(start,start+6))
    faces.append(face if end<0 else tuple(reversed(face)))
mesh_object('GEO_LighterWheelAxleEnds_002',verts,faces)

pivot.rotation_euler.y=math.radians(-108)
bpy.context.view_layer.update()
scene['note']='DX側の表示用頂点数を約500に削減。風防の穴は表面の暗い面で表現。'
scene.render.filepath=str(OUT/'lighter_preview_v02.png')
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.shading.type='MATERIAL'
        space.overlay.show_overlays=False
        space.region_3d.view_location=Vector((-.010,0,.034))
        space.region_3d.view_distance=.12
tex.image.filepath='//lighter_albedo_v02.png'
bpy.data.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'lighter_flip_v02.blend'),relative_remap=False)
meshes=[o for o in geo.objects if o.type=='MESH']
print('Blender vertices',sum(len(o.data.vertices) for o in meshes))
print('Mesh loops',sum(len(o.data.loops) for o in meshes))
print('Triangles',sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in meshes))
