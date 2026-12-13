import bpy,json,math,re,sys,ast,shutil,hashlib
import numpy as np
from pathlib import Path
from mathutils import Vector
from mathutils.geometry import tessellate_polygon
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
SRC=P.parent/'Mansion_Horror_v03'
sys.path.insert(0, str(AUTHORING))
from surface_cleanup import cleanup
P.joinpath('textures').mkdir(exist_ok=True);P.joinpath('doors').mkdir(exist_ok=True)
for f in (SRC/'textures').glob('*.png'):shutil.copy2(f,P/'textures'/f.name)
meta=json.loads((SRC/'stage_manifest_v03.json').read_text(encoding='utf8'))
meta=json.loads(json.dumps(meta).replace('_v03','_v04'))
source_files = [*SRC.glob('*.obj'), *(AUTHORING.parent/'Mansion_Horror_v03').glob('*.blend')]
(P/'source_hashes_v03.json').write_text(json.dumps({f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in source_files},indent=2))
s=bpy.context.scene;s.name='Mansion_Horror_v04';cols={};mats={}
for c in s.collection.children:c.hide_viewport=False;c.name=c.name.replace('_v03','_v04');cols[c.name]=c
for o in s.objects:
    o.name=o.name.replace('_v03','_v04');o['revision']='v04'
    for key in ['collision_owner','render_owner']:
        if key in o:o[key]=o[key].replace('_v03','_v04')
for m in bpy.data.materials:
    if m.name.startswith('MAT_'):mats[re.sub(r'_(002|v03)$','',m.name[4:])]=m
for im in bpy.data.images:
    name=im.filepath.replace('\\','/').rsplit('/',1)[-1]
    if (P/'textures'/name).is_file():im.filepath=str(P/'textures'/name)
bpy.context.view_layer.update()
G2=bpy.data.collections.new('Exterior_GEO_v04');s.collection.children.link(G2);EXT=G2
EXC=bpy.data.collections.new('Exterior_COL_v04');s.collection.children.link(EXC)
ROOF=bpy.data.collections.new('Roof_GEO_v04');s.collection.children.link(ROOF)
RC=bpy.data.collections.new('Roof_COL_v04');s.collection.children.link(RC)
# Reuse the proven metre-based mesh and OBJ helpers without re-running v03 construction.
source=(AUTHORING.parent/'Mansion_Horror_v03/build_v03.py').read_text(encoding='utf8').replace('_v03','_v04')
tree=ast.parse(source)
for n in tree.body:
    if isinstance(n,ast.FunctionDef) and n.name in ['pointin','uv','mesh','proxy','box','slab','export_obj']:exec(compile(ast.Module(body=[n],type_ignores=[]),str(AUTHORING/'build_v04.py'),'exec'))
F1=meta['rooms_world_1F'];F2=meta['rooms_world_2F']
upper=list(F2.values())+[[(-2.8,0),(4.8,0),(4.8,8),(-2.8,8)]]
inside=lambda p,polys:any(pointin(p,poly) for poly in polys)
rng=np.random.default_rng(40915);n=256;Y,X=np.mgrid[:n,:n]/n
for name,color,kind in [('ExteriorSiding',(.23,.265,.215),'siding'),('ExteriorPlaster',(.36,.32,.245),'plaster'),('FoundationBrick',(.22,.15,.115),'brick'),('RoofShingle',(.095,.13,.135),'roof')]:
    grain=rng.random((n,n));broad=(np.sin(X*18+np.sin(Y*9))*.13+np.cos(Y*33)*.07)
    rgb=np.array(color)[None,None,:]*(.83+grain[:,:,None]*.22+broad[:,:,None])
    if kind=='siding':
        line=np.mod(Y*10,1)<.055;rgb[line]*=.34;rgb[np.mod(X*2+np.floor(Y*10)%2*.5,1)<.018]*=.7
        peeling=(grain>.88)&(np.sin(X*28+Y*22)>.7);rgb[peeling]=(.40,.36,.28)
    elif kind=='brick':
        line=(np.mod(Y*8,1)<.09)|(np.mod(X*4+np.floor(Y*8)%2*.5,1)<.04);rgb[line]=(.24,.23,.19)
    elif kind=='roof':
        line=(np.mod(Y*12,1)<.075)|(np.mod(X*8+np.floor(Y*12)%2*.5,1)<.03);rgb[line]*=.34
        rgb[(grain>.7)&(np.sin(X*20-Y*9)>.6)]*=np.array([.8,1.15,.8])
    im=bpy.data.images.new('T_'+name+'_v04',width=n,height=n,alpha=False);pixels=np.ones((n,n,4),dtype=np.float32);pixels[:,:,:3]=np.clip(rgb,.008,.8);im.pixels.foreach_set(pixels.ravel());im.filepath_raw=str(P/'textures'/('T_'+name+'_v04.png'));im.file_format='PNG';im.save();im.pack()
    m=bpy.data.materials.new('MAT_'+name+'_v04');m.use_nodes=True;t=m.node_tree.nodes.new('ShaderNodeTexImage');t.image=im;t.interpolation='Linear';bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.94;m.node_tree.links.new(t.outputs['Color'],bs.inputs['Base Color']);mats[name]=m
# Assign siding to the existing outer faces; no coincident second wall shell is added.
outerfaces=[]
for o in list(s.objects):
    if o.type!='MESH' or not o.name.startswith('GEO_'):continue
    if not any(t in o.name for t in ['Wall','Wainscot','Cornice','StairLobbyBand','F2Floor','Floor_']):continue
    for f in o.data.polygons:
        normal=(o.matrix_world.to_3x3().inverted().transposed()@f.normal).normalized()
        if abs(normal.z)>.01:continue
        p=o.matrix_world@f.center;polys=list(F1.values()) if p.z<3.0 else upper
        outside=p+normal*.28;behind=p-normal*.28
        if not inside((outside.x,outside.y),polys) and inside((behind.x,behind.y),polys):
            material=mats['FoundationBrick' if p.z<.25 else 'ExteriorPlaster' if p.z<3.8 else 'ExteriorSiding']
            if material.name not in o.data.materials:o.data.materials.append(material)
            f.material_index=o.data.materials.find(material.name);outerfaces.append({'object':o.name,'face':f.index})
# Outline edges derived from the occupied room union, so cladding respects every room offset.
def grid_cells(polys,subtract_polys=()):
    xs=sorted(set(x for poly in list(polys)+list(subtract_polys) for x,y in poly));ys=sorted(set(y for poly in list(polys)+list(subtract_polys) for x,y in poly))
    for a,b in zip(xs,xs[1:]):
        for c,d in zip(ys,ys[1:]):
            mid=((a+b)/2,(c+d)/2)
            if inside(mid,polys) and not inside(mid,subtract_polys):yield a,b,c,d
def outline(polys):
    edges={}
    for a,b,c,d in grid_cells(polys):
        for p,q in [((a,c),(b,c)),((b,c),(b,d)),((b,d),(a,d)),((a,d),(a,c))]:
            key=tuple(sorted([p,q]));edges[key]=edges.get(key,0)+1
    return [key for key,n in edges.items() if n==1]
for level,polys,z in [('F1',list(F1.values()),2.95),('F2',upper,6.96)]:
    for i,(a,b) in enumerate(outline(polys)):
        box('GEO_ExteriorFascia_'+level+'_%03d'%i,((a[0]+b[0])/2,(a[1]+b[1])/2,z),(abs(a[0]-b[0])+.12,abs(a[1]-b[1])+.12,.16),'Trim',EXT)
# Exposed lower wings get a low-pitched roof below the upper-storey windows.
for i,(a,b,c,d) in enumerate(grid_cells(list(F1.values()),upper)):
    z=3.22
    slab('GEO_LowerWingRoof_%03d'%i,[(a,c),(b,c),(b,d),(a,d)],z,'RoofShingle',ROOF,RC,.12)
def gable(name,x0,x1,y0,y1,eave,ridge,along='X'):
    if along=='Y':
        # Build in swapped coordinates so the entry roof ridge runs perpendicular to the main roof.
        pts=[(x0,y0,eave),(x0,y1,eave),((x0+x1)/2,y0,ridge),((x0+x1)/2,y1,ridge),(x1,y0,eave),(x1,y1,eave)]
        fs=[(0,2,3,1),(2,4,5,3)]
    else:
        pts=[(x0,y0,eave),(x1,y0,eave),(x0,(y0+y1)/2,ridge),(x1,(y0+y1)/2,ridge),(x0,y1,eave),(x1,y1,eave)]
        fs=[(0,1,3,2),(2,3,5,4)]
    o=mesh('GEO_Roof_'+name+'_v04',pts,fs,'RoofShingle',ROOF);proxy(o,RC)
    # End triangles close the attic volume; both sides are represented by solid thin gable panels.
    for j,idx in enumerate([(0,2,4),(1,5,3)]):
        vv=[pts[k] for k in idx];axis=1 if along=='Y' else 0;thick=.12
        vs=vv+[tuple(v[i]+(thick if i==axis else 0) for i in range(3)) for v in vv]
        ob=mesh('GEO_Gable_'+name+'_'+str(j)+'_v04',vs,[(0,2,1),(3,4,5),(0,1,4,3),(1,2,5,4),(2,0,3,5)],'ExteriorSiding',ROOF);proxy(ob,RC)
    # Ridge cap is a separate narrow solid strip, away from the sloping faces except at its seam.
    box('GEO_Ridge_'+name,((x0+x1)/2,(y0+y1)/2,ridge+.055),(x1-x0,.14,.11) if along=='X' else (.14,y1-y0,.11),'Metal',ROOF)
gable('Main',-17.12,11.30,7.72,17.52,7.16,9.75)
gable('Entry',-3.10,5.10,-.30,8.60,7.16,9.05,'Y')
gable('AtticDormer',10.86,14.86,10.42,15.40,8.65,9.55,'Y')
slab('GEO_EastRoof',[(11,8),(18.30,8),(18.30,12.30),(14.9,12.30),(14.9,15.50),(11,15.50)],7.19,'RoofShingle',ROOF,RC,.12)
def roof_height(x,y):
    heights=[]
    if -17.12<=x<=11.30 and 7.72<=y<=17.52:heights.append(9.75-abs(y-12.62)*(9.75-7.16)/4.90)
    if -3.10<=x<=5.10 and -.30<=y<=8.60:heights.append(9.05-abs(x-1)*(9.05-7.16)/4.10)
    if 11<=x<=18.30 and 8<=y<=15.50:heights.append(7.19)
    return min(heights) if heights else 7.16
for level,polys,z in [('F1',list(F1.values()),3.0),('F2',upper,6.96)]:
    for i,(a,b) in enumerate(outline(polys)):
        # Close the attic/eave gap on the original exterior footprint, underneath the roof overhang.
        count=max(1,int(math.dist(a,b)/.45)+1)
        for j in range(count):
            p=(a[0]+(b[0]-a[0])*j/count,a[1]+(b[1]-a[1])*j/count);q=(a[0]+(b[0]-a[0])*(j+1)/count,a[1]+(b[1]-a[1])*(j+1)/count)
            top=3.22 if level=='F1' else min(roof_height(*p),roof_height(*q))
            box('GEO_EaveClosure_'+level+'_%03d_%02d'%(i,j),((p[0]+q[0])/2,(p[1]+q[1])/2,(z+top)/2),(abs(p[0]-q[0])+.02,abs(p[1]-q[1])+.02,max(.01,top-z)),'ExteriorPlaster' if level=='F1' else 'ExteriorSiding',EXT,EXC)
old=bpy.data.objects.get('GEO_AtticRoof_v04')
if old:bpy.data.objects.remove(old,do_unlink=True)
# Chimney and front porch sit clear of doors and circulation paths.
box('GEO_Chimney',(-18.492307,12.646154,3.7),(.85,.52,3.6),'FoundationBrick',EXT,EXC)
box('GEO_ChimneyCrown',(-18.492307,12.646154,5.55),(1.02,.70,.20),'Concrete',EXT)
box('GEO_ChimneyFlue',(-18.492307,12.646154,5.68),(.58,.38,.10),'Metal',EXT)
slab('GEO_PorchRoof',[(-2.5,-2.1),(2.5,-2.1),(2.5,-.16),(-2.5,-.16)],2.86,'RoofShingle',ROOF,RC,.16)
for x in [-2.2,2.2]:box('GEO_PorchPost_'+str(x),(x,-1.82,1.36),(.17,.17,2.72),'Furniture',EXT,EXC)
# External casings use the actual existing window meshes as their location source.
windows=[]
for o in list(s.objects):
    if not o.name.startswith(('GEO_Window','GEO_F2Window')) or 'Frame' in o.name:continue
    vv=[o.matrix_world@Vector(v) for v in o.bound_box];lo=[min(v[i] for v in vv) for i in range(3)];hi=[max(v[i] for v in vv) for i in range(3)]
    if hi[2]-lo[2]<.3:continue
    axis=0 if hi[0]-lo[0]<hi[1]-lo[1] else 1;center=Vector([(lo[i]+hi[i])/2 for i in range(3)]);polys=list(F1.values()) if center.z<3 else upper
    for sign in [-1,1]:
        q=center.copy();q[axis]+=sign*.4
        if inside((q.x,q.y),polys):continue
        fac=center.copy();fac[axis]+=sign*.21;wide=1-axis;w=hi[wide]-lo[wide];h=hi[2]-lo[2]
        for j in [-1,1]:
            p=list(fac);p[wide]+=j*(w/2+.045);d=[.13,.13,h+.18];d[axis]=.10
            box('GEO_ExteriorWindowJamb_'+str(len(windows))+'_'+str(j),p,d,'Trim',EXT)
        for j in [-1,1]:
            p=list(fac);p[2]+=j*(h/2+.045);d=[.13,.13,.09];d[wide]=w+.18;d[axis]=.16
            box('GEO_ExteriorWindowRail_'+str(len(windows))+'_'+str(j),p,d,'Trim',EXT)
        windows.append({'source':o.name,'center':list(center),'external_axis':axis,'external_sign':sign});break
bpy.context.view_layer.update()
dynamic=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GIMMICK_Door_','GIMMICK_F2Door_'))]
render=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GEO_','GIMMICK_')) and o not in dynamic]
result=cleanup(render,True);(P/'surface_repairs_v04.json').write_text(json.dumps(result,indent=2),encoding='utf8')
bpy.context.view_layer.update();after=cleanup(render);(P/'surface_audit_v04.json').write_text(json.dumps(after,indent=2),encoding='utf8');print('CLEANED',result['same_facing_pairs'],'remaining',after['same_facing_pairs'],flush=True)
collisions=[o for o in s.objects if o.type=='MESH' and o.name.startswith('COL_') and not any(c.name=='09_DoorCOL_v04' for c in o.users_collection)]
exterior=list(EXT.objects)+list(ROOF.objects);interior=[o for o in render if o not in exterior]
stats={}
for file,objects in [('mansion_render_v04.obj',render+dynamic),('mansion_static_v04.obj',render),('mansion_interior_v04.obj',interior+dynamic),('mansion_exterior_v04.obj',exterior),('mansion_collision_v04.obj',collisions),('nav_input_v04.obj',collisions)]:stats[file]=export_obj(file,objects)
for d in meta['doors']:
    export_obj(d['asset'],[bpy.data.objects[d['name']]],True);export_obj(d['collider_asset'],[bpy.data.objects[d['collider']]],True)
mtl=[]
for m in set(m for o in render+dynamic+collisions for m in o.data.materials if m):
    images=[nd.image for nd in m.node_tree.nodes if nd.type=='TEX_IMAGE' and nd.image] if m.use_nodes else []
    name=images[0].filepath.replace('\\','/').rsplit('/',1)[-1] if images else 'T_Trim_002.png'
    mtl+=['newmtl '+m.name,'Kd 1 1 1','Ka .05 .05 .05','Ks .02 .02 .02','Ns 4','illum 2','map_Kd textures/'+name,'']
(P/'mansion_v04.mtl').write_text('\n'.join(mtl),encoding='utf8')
meta.update({'revision':'v04','source_revision':'v03','triangles':stats,'exterior_windows':windows,'exterior_faces':outerfaces,'source_image':'../Mansion_Horror_v03/reference_v03.png','surface_repairs':'surface_repairs_v04.json','limitations':['Door/posture/ladder interaction requires engine logic.','Exterior roof replaces roofless v03 presentation.','All-in-one render already contains ceilings and roof; do not overlay separate interior/exterior or older revisions.']})
for file in ['collider_pairs','object_history']:
    (P/(file+'_v04.json')).write_text((SRC/(file+'_v03.json')).read_text(encoding='utf8').replace('_v03','_v04'),encoding='utf8')
existing={row['render']:row for row in json.loads((P/'collider_pairs_v04.json').read_text(encoding='utf8'))};pairs=[]
for o in render+dynamic:
    candidate=o.get('collision_owner',re.sub(r'^(GEO|GIMMICK)_','COL_',o.name))
    entry=existing.get(o.name,{'render':o.name,'colliders':[],'detail_without_dedicated_collision':True})
    if candidate in bpy.data.objects:entry={'render':o.name,'colliders':[candidate],'detail_without_dedicated_collision':False}
    pairs.append(entry)
(P/'collider_pairs_v04.json').write_text(json.dumps(pairs,indent=2),encoding='utf8')
(P/'stage_manifest_v04.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False),encoding='utf8')
for c in s.collection.children:
    if 'COL' in c.name:c.hide_viewport=True;c.hide_render=True
    elif 'Ceiling' in c.name:c.hide_viewport=False;c.hide_render=False
    elif 'GUIDE' in c.name.upper():c.hide_viewport=True;c.hide_render=True
for o in s.objects:
    if o.name.startswith('COL_'):o.hide_render=True
camera=s.camera;camera.location=(42,-51,32);camera.data.ortho_scale=52;camera.rotation_euler=(Vector((0,12,3))-camera.location).to_track_quat('-Z','Y').to_euler()
for screen in bpy.data.screens:
    for a in screen.areas:
        if a.type=='VIEW_3D':
            r=a.spaces.active.region_3d;r.view_location=(0,12,3);r.view_distance=55;r.view_rotation=camera.rotation_euler.to_quaternion();r.view_perspective='PERSP'
s.render.resolution_x=1440;s.render.resolution_y=1000;s.cycles.samples=24
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'mansion_horror_v04.blend'))
s.render.filepath=str(P/'preview_exterior_v04.png');bpy.ops.render.render(write_still=True)
print('SAVED_V04',stats,flush=True)
