"""v04から壁・床の配置を広げ、家具と建具の実寸を保ったv05を作成する。"""
import bpy, json, math, re, ast, sys, shutil, hashlib
from pathlib import Path
from mathutils import Vector
import numpy as np

P = Path(__file__).resolve().parent
SRC = P.parent / 'Mansion_Horror_v04'
S = 1.18
sys.path.insert(0, str(SRC))
from surface_cleanup import cleanup

def save_json(name, value):
    (P / name).write_text(json.dumps(value, indent=2, ensure_ascii=False), encoding='utf8')

def xy(p):
    return [p[0]*S, p[1]*S, *p[2:]]

oldmeta = json.loads((SRC/'stage_manifest_v04.json').read_text(encoding='utf8'))
meta = json.loads(json.dumps(oldmeta).replace('_v04', '_v05'))
pairs = json.loads((SRC/'collider_pairs_v04.json').read_text(encoding='utf8'))
owners = {r['render']:r['colliders'][0] for r in pairs if r['colliders']}
save_json('source_hashes_v04.json', {f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in SRC.iterdir() if f.suffix in ('.blend','.obj','.json')})
for sub in ['textures','doors']:
    (P/sub).mkdir(exist_ok=True)
for f in (SRC/'textures').glob('*.png'):
    shutil.copy2(f, P/'textures'/f.name)
s = bpy.context.scene
for c in bpy.data.collections:
    c.hide_viewport=False
bpy.context.view_layer.update()
objects=list(s.objects)
world={o.name:o.matrix_world.copy() for o in objects}
bounds={}
for o in objects:
    vs=[world[o.name]@Vector(v) for v in o.bound_box] if o.type=='MESH' else [o.location.copy()]
    bounds[o.name]=([min(v[i] for v in vs) for i in range(3)], [max(v[i] for v in vs) for i in range(3)])
def center(name):
    a,b=bounds[name]
    return Vector([(a[i]+b[i])/2 for i in range(3)])

def architecture(name):
    return any(t in name for t in ['Floor','Wall_','Wainscot','Cornice','Window','Ceiling','Ground','Exterior_','ExteriorFascia','ExteriorWindow','Roof','Gable','Ridge','EaveClosure','Stair','Skirting','AtticDeck']) and 'Curtain' not in name and 'DoorFrame' not in name

# 可動扉と枠は同じ開口中心で移動し、ヒンジからの形状を変えない。
door_objects={}
apertures=[]
for d in oldmeta['doors']:
    c=Vector(d['center_blender'])
    door_objects[d['name']]=c
    door_objects[d['collider']]=c
    f2='F2Door_' in d['name']
    suffix=d['name'].split('F2Door_' if f2 else 'Door_',1)[1].removesuffix('_v04')
    prefix='GEO_F2DoorFrame_'+suffix if f2 else 'GEO_DoorFrame_'+suffix
    for o in objects:
        if o.name.startswith(prefix) and (f2 or o.name[len(prefix):].startswith(('_v04','_Part'))):
            door_objects[o.name]=c
    apertures.append((d['axis'],c,d['clear_width_m']/2))
vent_objects={}
for p in oldmeta['duct_entries']:
    c=Vector(p['center_blender'])
    suffix=p['name'].split('DuctEntry_',1)[1].removesuffix('_v04')
    for o in objects:
        if o.name.startswith('GEO_VentFrame_'+suffix) or o.name==p['name']:
            vent_objects[o.name]=c
    apertures.append((p['axis'],c,p['width']/2))

duct_maps={}
for d in oldmeta['ducts']:
    axes=[]
    for ax in [0,1]:
        knots={round(v[ax]+off,6):v[ax]*S+off for v in d['path_blender'] for off in [-.63,-.55,0,.55,.63]}
        keys=sorted(knots)
        axes.append((keys,[knots[k] for k in keys]))
    duct_maps[d['name']]=axes

def preserve_opening(value, c, half):
    # 開口の左右端は実寸を維持し、その外側で拡幅した壁へ連続的につなぐ。
    k=[c-half-.35,c-half,c+half,c+half+.35]
    q=[k[0]*S,c*S-half,c*S+half,k[3]*S]
    return float(np.interp(value,k,q)) if k[0]<=value<=k[-1] else value*S

def architectural_point(v):
    q=Vector(xy(v))
    for ax,c,half in apertures:
        t,n=(0,1) if ax=='H' else (1,0)
        if abs(v[n]-c[n])<.36 and c.z-.18<=v.z<=c.z+3.06 and abs(v[t]-c[t])<half+.351:
            q[t]=preserve_opening(v[t],c[t],half)
    # 点検口の縦横を変えず、はしごと蓋がずれないように床端を更新する。
    if 6.85<=v.z<=7.25 and 12.35<=v.x<=14.45 and 11.0<=v.y<=13.2:
        q.x=preserve_opening(v.x,13.4,.65)
        q.y=preserve_opening(v.y,12.1,.7)
    return q

# 元の対応表で一体の家具をまとめる。皿、本、ベッドの布も家具と同じ移動量。
owners['GEO_BathSink_v04']='COL_BathroomVanity_v04'
owners['COL_BathBase_v04']='COL_BathVolume_v04'
owners['GEO_BathBase_v04']='COL_BathVolume_v04'
for o in objects:
    if o.name.startswith('GEO_F2GuestBook_'):owners[o.name]='COL_F2_GuestDesk_v04'
    if o.name.startswith('GEO_F2MasterThrow'):owners[o.name]='COL_F2_MasterBed_Frame_v04'
    if o.name.startswith('GEO_Chimney'):owners[o.name]='COL_Chimney_v04'

changes=[]
for o in objects:
    name=o.name
    matrix=world[name]
    oldpoints=[matrix@v.co for v in o.data.vertices] if o.type=='MESH' else []
    duct=next((key for key in duct_maps if 'Duct_'+key+'_' in name),None)
    anchor=None
    if name in door_objects:
        anchor=door_objects[name];kind='door_rigid'
    elif name in vent_objects:
        anchor=vent_objects[name];kind='vent_rigid'
    elif 'AtticLadder' in name or 'AtticHatch' in name:
        anchor=Vector((13.4,12.1,0));kind='hatch_rigid'
    elif duct:
        kind='duct_fixed_section'
    elif architecture(name):
        kind='architecture'
    else:
        owner=owners.get(name)
        anchor=center(owner) if owner in bounds and not architecture(owner) else center(name)
        kind='furniture_rigid' if o.type=='MESH' else 'marker'
    newmatrix=matrix.copy()
    if anchor is not None:
        delta=Vector((anchor.x*(S-1),anchor.y*(S-1),0))
        newmatrix.translation=matrix.translation+delta
        newpoints=[v+delta for v in oldpoints]
    else:
        newmatrix.translation=Vector(xy(matrix.translation))
        if duct:
            maps=duct_maps[duct]
            newpoints=[Vector((float(np.interp(v.x,*maps[0])),float(np.interp(v.y,*maps[1])),v.z)) for v in oldpoints]
        else:
            newpoints=[architectural_point(v) for v in oldpoints]
    o.matrix_world=newmatrix
    if oldpoints:
        o.data=o.data.copy()
        inv=newmatrix.inverted()
        for vert,v in zip(o.data.vertices,newpoints):vert.co=inv@v
        o.data.update()
    for key in ['approach_blender_m','position_blender_m']:
        if key in o:o[key]=xy(list(o[key]))
    changes.append({'source':name,'object':name.replace('_v04','_v05'),'operation':kind,'before_dimensions':[bounds[name][1][i]-bounds[name][0][i] for i in range(3)],'vertices':len(oldpoints)})
bpy.context.view_layer.update()
for o in objects:
    old=o.name;o.name=old.replace('_v04','_v05');o['revision']='v05'
    for key in ['collision_owner','render_owner']:
        if key in o:o[key]=o[key].replace('_v04','_v05')
for c in bpy.data.collections:c.name=c.name.replace('_v04','_v05')
s.name='Mansion_Horror_v05'
for im in bpy.data.images:
    fn=im.filepath.replace('\\','/').rsplit('/',1)[-1]
    if (P/'textures'/fn).is_file():im.filepath=str(P/'textures'/fn)

checks=[]
for row in changes:
    o=bpy.data.objects[row['object']]
    if o.type!='MESH':continue
    vv=[o.matrix_world@Vector(v) for v in o.bound_box]
    dims=[max(v[i] for v in vv)-min(v[i] for v in vv) for i in range(3)]
    row['after_dimensions']=dims
    if row['operation'].endswith('_rigid'):
        error=max(abs(a-b) for a,b in zip(dims,row['before_dimensions']))
        checks.append(error)
        assert error<.00002,(o.name,error)
save_json('object_history_v05.json',changes)

for floor in ['rooms_world_1F','rooms_world_2F']:
    meta[floor]={k:[xy(v) for v in poly] for k,poly in oldmeta[floor].items()}
for d,old in zip(meta['doors'],oldmeta['doors']):
    d['center_blender']=xy(old['center_blender'])
    delta=Vector(d['center_blender'])-Vector(old['center_blender'])
    d['hinge_blender']=list(Vector(old['hinge_blender'])+delta)
    p=d['hinge_blender'];d['hinge_engine']=[p[0],p[2],p[1]]
for d,old in zip(meta['ducts'],oldmeta['ducts']):d['path_blender']=[xy(v) for v in old['path_blender']]
for d,old in zip(meta['duct_entries'],oldmeta['duct_entries']):d['center_blender']=xy(old['center_blender'])
for h in meta['hiding_places']:
    for key in ['position_blender','approach_blender','center_blender']:
        if key in h:h[key]=xy(h[key])
for p in meta['open_passages']:
    p['clear_width_m']*=S
    for key in ['center_blender','position_blender']:
        if key in p:p[key]=xy(p[key])
for p in meta['exterior_windows']:p['center']=xy(p['center'])
for key in ['bottom','top']:meta['attic_hatch'][key]=xy(meta['attic_hatch'][key])
for key in ['lower_tread','upper_tread','width']:meta['stairs'][key]*=S
meta['wall_thickness_m']*=S
meta.update(revision='v05',source_revision='v04',layout_expansion_from_v04=S,furniture_dimension_factor=1.0,door_dimension_factor=1.0,horizontal_layout_scale=oldmeta['horizontal_layout_scale']*S,metres_per_pixel=oldmeta['metres_per_pixel']*S)

dynamic=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GIMMICK_Door_','GIMMICK_F2Door_'))]
render=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GEO_','GIMMICK_')) and o not in dynamic]
print('TRANSFORMED',len(changes),'rigid',len(checks),'max error',max(checks),flush=True)
# リビング入口は元から廊下の曲がり角に接近しているため、開口へ出た壁端を実際に切り取る。
d=next(d for d in meta['doors'] if d['name']=='GIMMICK_Door_LivingHall_v05')
c=Vector(d['center_blender'])
bpy.ops.mesh.primitive_cube_add(size=1,location=(c.x,c.y,c.z+1.15))
cutter=bpy.context.object;cutter.name='TEMP_DoorClearance';cutter.dimensions=(.72,d['clear_width_m'],2.30)
bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
cut_objects=[]
for o in list(s.objects):
    if o.type!='MESH' or not any(t in o.name for t in ['Wall_','Wainscot_','Cornice_']):continue
    vv=[o.matrix_world@Vector(v) for v in o.bound_box]
    lo=Vector([min(v[i] for v in vv) for i in range(3)]);hi=Vector([max(v[i] for v in vv) for i in range(3)])
    if hi.x<c.x-.36 or lo.x>c.x+.36 or hi.y<c.y-d['clear_width_m']/2 or lo.y>c.y+d['clear_width_m']/2 or lo.z>=2.3 or hi.z<=0:continue
    bpy.context.view_layer.objects.active=o
    mod=o.modifiers.new('DoorCornerClearance','BOOLEAN');mod.operation='DIFFERENCE';mod.solver='EXACT';mod.object=cutter
    bpy.ops.object.modifier_apply(modifier=mod.name)
    cut_objects.append(o.name)
bpy.data.objects.remove(cutter,do_unlink=True)
save_json('door_corner_repair_v05.json',{'door':d['name'],'wall_meshes_cut':cut_objects,'method':'boolean subtraction of the actual doorway volume, including matching COL meshes'})
# v04では重複除去で床にダクト幅の切り欠きがある。床だけを拡幅すると切り欠きまで広がるため、
# 単純な床コリジョンから床面を復元し、新しいダクトの実際の輪郭で重複を再除去する。
floor_rebuilt=[]
for o in render:
    if 'Floor' not in o.name or 'Duct_' in o.name:continue
    col=bpy.data.objects.get(o.name.replace('GEO_','COL_',1))
    if col is None:continue
    materials=list(o.data.materials)
    upper=[f for f in o.data.polygons if f.normal.z>.9]
    material_index=max(upper,key=lambda f:f.area).material_index if upper else 0
    o.data=col.data.copy();o.matrix_world=col.matrix_world.copy()
    o.data.materials.clear()
    for m in materials:o.data.materials.append(m)
    for f in o.data.polygons:f.material_index=material_index
    floor_rebuilt.append(o.name)
save_json('floor_rebuild_v05.json',floor_rebuilt)
result=cleanup(render,True);save_json('surface_repairs_v05.json',result)
bpy.context.view_layer.update()
after=cleanup(render);save_json('surface_audit_v05.json',after)
print('SURFACE_AUDIT',after['same_facing_pairs'],flush=True)
collisions=[o for o in s.objects if o.type=='MESH' and o.name.startswith('COL_') and not any(c.name=='09_DoorCOL_v05' for c in o.users_collection)]
exterior=[o for o in render if any(c.name in ['Exterior_GEO_v05','Roof_GEO_v05'] for c in o.users_collection)]
interior=[o for o in render if o not in exterior]
mats={'Metal':bpy.data.materials.get('MAT_Metal_002')}
source=(P.parent/'Mansion_Horror_v03'/'build_v03.py').read_text(encoding='utf8').replace('_v03','_v05')
for n in ast.parse(source).body:
    if isinstance(n,ast.FunctionDef) and n.name=='export_obj':exec(compile(ast.Module(body=[n],type_ignores=[]),__file__,'exec'))
stats={}
for file,items in [('mansion_render_v05.obj',render+dynamic),('mansion_static_v05.obj',render),('mansion_interior_v05.obj',interior+dynamic),('mansion_exterior_v05.obj',exterior),('mansion_collision_v05.obj',collisions),('nav_input_v05.obj',collisions)]:
    stats[file]=export_obj(file,items)
for d in meta['doors']:
    export_obj(d['asset'],[bpy.data.objects[d['name']]],True)
    export_obj(d['collider_asset'],[bpy.data.objects[d['collider']]],True)
shutil.copy2(SRC/'mansion_v04.mtl',P/'mansion_v05.mtl')
meta['triangles']=stats
save_json('stage_manifest_v05.json',meta)
save_json('collider_pairs_v05.json',json.loads(json.dumps(pairs).replace('_v04','_v05')))
save_json('dimension_validation_v05.json',{'fixed_size_objects':len(checks),'maximum_dimension_error_m':max(checks),'floor_length_factor':S,'floor_area_factor':S*S,'door_count':len(dynamic),'duct_sections_unchanged':True,'stairs':meta['stairs']})
for mode in ['standing','crouching']:
    lines=[]
    for line in (SRC/('targets_'+mode+'_v04.txt')).read_text().splitlines():
        v=line.split()
        for i in ([1,3,5,7] if v[0]=='ROUTE' else [1,3]):v[i]=str(float(v[i])*S)
        lines.append(' '.join(v))
    (P/('targets_'+mode+'_v05.txt')).write_text('\n'.join(lines)+'\n')
for c in s.collection.children:
    if 'COL' in c.name or 'GUIDE' in c.name.upper():c.hide_viewport=True;c.hide_render=True
    elif 'Ceiling' in c.name:c.hide_viewport=False;c.hide_render=False
for o in s.objects:
    if o.name.startswith('COL_'):o.hide_render=True
camera=s.camera
camera.location=(49.56,-60.18,35)
camera.rotation_euler=(Vector((0,14.16,3))-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale=62
for screen in bpy.data.screens:
    for a in screen.areas:
        if a.type=='VIEW_3D':
            r=a.spaces.active.region_3d;r.view_location=(0,14.16,3);r.view_distance=65;r.view_rotation=camera.rotation_euler.to_quaternion();r.view_perspective='PERSP'
s.render.resolution_x=1280;s.render.resolution_y=900;s.cycles.samples=16
bpy.ops.wm.save_as_mainfile(filepath=str(P/'mansion_horror_v05.blend'))
print('SAVED_V05',stats,flush=True)
