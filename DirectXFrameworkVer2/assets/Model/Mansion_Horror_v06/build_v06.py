"""平屋化、外部通路の削除、家具の再組立てと専用アトラス割当。"""
import bpy,json,math,re,ast,sys,shutil,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.geometry import tessellate_polygon
import numpy as np
P=Path(__file__).resolve().parent;SRC=P.parent/'Mansion_Horror_v05'
sys.path.insert(0,str(P.parent/'Mansion_Horror_v04'))
from surface_cleanup import cleanup
def js(name,data):(P/name).write_text(json.dumps(data,indent=2,ensure_ascii=False),encoding='utf8')
for sub in ['textures','doors']:(P/sub).mkdir(exist_ok=True)
for f in (SRC/'textures').glob('*.png'):shutil.copy2(f,P/'textures'/f.name)
shutil.copy2(P/'FurnitureAtlas_v06.png',P/'textures/FurnitureAtlas_v06.png')
js('source_hashes_v05.json',{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in SRC.iterdir() if f.suffix in ['.blend','.obj','.json']})
meta=json.loads((SRC/'stage_manifest_v05.json').read_text(encoding='utf8'))
pairs=json.loads((SRC/'collider_pairs_v05.json').read_text(encoding='utf8'))
owners={v['render']:v['colliders'][0] for v in pairs if v['colliders']}
s=bpy.context.scene
for c in bpy.data.collections:c.hide_viewport=False
for o in s.objects:o.hide_set(False)
bpy.context.view_layer.update()
def bounds(o):
    vv=[o.matrix_world@Vector(v) for v in o.bound_box]
    return np.min(vv,axis=0),np.max(vv,axis=0)
inventory={o.name:(bounds(o) if o.type=='MESH' else (np.array(o.location),np.array(o.location))) for o in s.objects}
removed=[]
def discard(o,why):
    removed.append({'name':o.name,'reason':why});bpy.data.objects.remove(o,do_unlink=True)
for o in list(s.objects):
    groups=[c.name for c in o.users_collection]
    upper=any(c.startswith(('F2_','Stair_','Attic_','Roof_')) for c in groups)
    upper|=any(t in o.name for t in ['F2Door','F2Window','_F2_','AtticHatch','AtticLadder','VentFrame_Closet2F','VentFrame_Guest2F','VentFrame_Store2F','VentFrame_Attic2F'])
    upper|=o.get('floor_z',0)>3 or '2F' in o.name
    if upper:discard(o,'remove_second_floor_stairs_attic_and_upper_ducts');continue
    if o.name.startswith(('GEO_Exterior_','COL_Exterior_')) or 'Ground' in o.name:
        discard(o,'remove_outdoor_paths_and_ground');continue
    if any(t in o.name for t in ['EaveClosure','ExteriorFascia','PorchPost','Ceiling_']):
        discard(o,'replace_roof_edge_and_ceiling_for_single_storey');continue
    if 'ExteriorWindow' in o.name and inventory[o.name][0][2]>3.1:
        discard(o,'remove_upper_window_casing');continue
    if o.name.startswith(('PREVIEW_F2','VIEW_Plan2F','LABEL_F2','GUIDE_F2')):
        discard(o,'remove_upper_presentation');continue
# アプリ起動時のデフォルトCube等がステージへ混入しないよう、既定コレクションも除外。
for o in list(s.objects):
    if any(c.name=='Collection' for c in o.users_collection):discard(o,'remove_default_scene_objects')
for c in list(bpy.data.collections):
    if len(c.objects)==0 and c.name!='Collection':bpy.data.collections.remove(c)

def collection(name):
    c=bpy.data.collections.new(name);s.collection.children.link(c);return c
FG=collection('Furniture_GEO_v06');FC=collection('Furniture_COL_v06')
RG=collection('Roof_GEO_v06');RC=collection('Roof_COL_v06')
CG=collection('Ceiling_GEO_v06');CC=collection('Ceiling_COL_v06')
mats={}
for m in bpy.data.materials:
    if m.name.startswith('MAT_'):mats[re.sub(r'_(002|v03|v04)$','',m.name[4:])]=m
G2=RG
src=(P.parent/'Mansion_Horror_v03/build_v03.py').read_text(encoding='utf8').replace('_v03','_v06')
for node in ast.parse(src).body:
    if isinstance(node,ast.FunctionDef) and node.name in ['pointin','uv','mesh','proxy','box','slab','export_obj']:
        exec(compile(ast.Module(body=[node],type_ignores=[]),__file__,'exec'))

# 家具の既存配置・占有寸法を引き継ぎ、脚や背板の相対位置を作り直す。
architecture=['Floor','Wall','Window','Door','Duct','Roof','Stair','Eave','Attic','Ceiling','Exterior','Gable','Porch','Chimney']
colliders=[o for o in s.objects if o.type=='MESH' and o.name.startswith('COL_') and not any(t in o.name for t in architecture)]
colliders=[o for o in colliders if 'BathBase' not in o.name]
roots={o.name:o for o in colliders}
owners['GEO_BathBase_v05']='COL_BathVolume_v05'
owners['GEO_BathSink_v05']='COL_BathroomVanity_v05'
replace_objects=[]
for o in list(s.objects):
    if o.type!='MESH':continue
    if o.name in roots or o.name=='COL_BathBase_v05':replace_objects.append(o);continue
    if owners.get(o.name) in roots and not any(t in o.name for t in ['Rug','Runner','Lamp','DampPatch','Curtain','Portrait']):replace_objects.append(o)
old_chair_angles={}
for o in replace_objects:
    if '_Back_' in o.name:old_chair_angles[owners.get(o.name)]=round(o.rotation_euler.z/(math.pi/2))*(math.pi/2)
specs=[]
for name,o in roots.items():
    lo,hi=inventory[name];c=(lo+hi)/2;dim=hi-lo;family=name[4:].removesuffix('_v05')
    kind='cabinet'
    if family in ['LivingCoffeeTable','StudyDesk','DiningTable','KitchenIsland']:kind='table'
    elif name in old_chair_angles:kind='chair'
    elif family.startswith('Sofa'):kind='sofa'
    elif family=='BedFrame':kind='bed'
    elif family=='BathVolume':kind='bath'
    elif family in ['Washer','Dryer']:kind='appliance'
    elif 'WC' in family:kind='toilet'
    elif family=='ToiletSink':kind='sink'
    elif family=='Piano':kind='piano'
    elif family=='Clock':kind='clock'
    elif family=='Breaker':kind='breaker'
    elif family=='Fireplace':kind='fireplace'
    elif any(t in family for t in ['Books','Bookcase','Shelves','Shelf']):kind='shelf'
    specs.append({'old_collider':name,'family':family,'kind':kind,'center':c.tolist(),'dimensions':dim.tolist(),'base':max(0,float(lo[2]))})
for o in replace_objects:discard(o,'rebuild_furniture_assembly_or_supported_prop')

atlas=bpy.data.images.load(str(P/'textures/FurnitureAtlas_v06.png'),check_existing=True);atlas.pack()
texture_slots=[];wood_pool=list(range(32))+list(range(56,64));special_pool=list(range(32,56))
cube_faces=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
def atlasmat(name,tile):
    m=bpy.data.materials.new('MAT_'+name+'_v06');m.use_nodes=True
    t=m.node_tree.nodes.new('ShaderNodeTexImage');t.image=atlas;t.interpolation='Linear';t.extension='EXTEND'
    bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.86
    m.node_tree.links.new(t.outputs['Color'],bs.inputs['Base Color']);m['atlas_tile']=tile
    return m
def setatlas(o,tiles):
    layer=o.data.uv_layers.new(name='UVMap')
    for face in o.data.polygons:
        axis=max(range(3),key=lambda i:abs(face.normal[i]));ax=[i for i in range(3) if i!=axis]
        vertices=[o.data.vertices[o.data.loops[i].vertex_index].co for i in face.loop_indices]
        lo=[min(v[a] for v in vertices) for a in ax];hi=[max(v[a] for v in vertices) for a in ax]
        tile=tiles[face.material_index];row,col=divmod(tile,8)
        for li,v in zip(face.loop_indices,vertices):
            q=[(v[a]-lo[j])/max(hi[j]-lo[j],.001) for j,a in enumerate(ax)]
            if axis==2 and hi[0]-lo[0]>hi[1]-lo[1]:q.reverse()
            # セル縁の罫線や隣の素材を拾わないよう、UVを内側へ十分に収める。
            layer.data[li].uv=((col+.06+q[0]*.88)/8,(7-row+.06+q[1]*.88)/8)
furniture=[];history={}
table_centers=[v for v in specs if v['kind']=='table']
for spec in specs:
    family=spec['family'];kind=spec['kind'];cx,cy,_=spec['center'];dx,dy,h=spec['dimensions'];base=spec['base']
    yaw=0.;w,d=dx,dy
    if kind=='chair':
        nearest=min(table_centers,key=lambda q:(q['center'][0]-cx)**2+(q['center'][1]-cy)**2)
        yaw=math.atan2(nearest['center'][0]-cx,-(nearest['center'][1]-cy)) if family!='BedroomArmchair' else math.pi/4
        w=d=.50;h=1.16
    elif kind not in ['table','bed','toilet','bath']:
        if dy>dx:w,d=dy,dx;yaw=math.pi/2
        room=next((p for p in meta['rooms_world_1F'].values() if pointin((cx,cy),p)),None)
        if room:
            target=np.mean(room,axis=0)-[cx,cy];front=np.array([math.sin(yaw),-math.cos(yaw)])
            if np.dot(front,target)<0:yaw+=math.pi
    if kind=='table':h=.48 if family=='LivingCoffeeTable' else .9 if family=='KitchenIsland' else .78
    if kind=='bed':h=.86
    if kind=='sofa':h=.95;base=0
    vertices=[];faces=[];material_ids=[];parts=[]
    def part(label,pos,size,mat=0):
        x,y,z=pos;a,b,c=[v/2 for v in size];off=len(vertices)
        vertices.extend([(x-a,y-b,z-c),(x+a,y-b,z-c),(x+a,y+b,z-c),(x-a,y+b,z-c),(x-a,y-b,z+c),(x+a,y-b,z+c),(x+a,y+b,z+c),(x-a,y+b,z+c)])
        faces.extend([tuple(off+i for i in f) for f in cube_faces]);material_ids.extend([mat]*6)
        parts.append({'part':label,'center':list(pos),'size':list(size)})
    if kind=='table':
        top=.085
        part('Top',(0,0,h-top/2),(w,d,top))
        leg=.10 if family=='LivingCoffeeTable' else .12
        for x in [-w/2+.15,w/2-.15]:
            for y in [-d/2+.15,d/2-.15]:part('Leg',(x,y,(h-top+.01)/2),(leg,leg,h-top+.01))
        for y in [-d/2+.15,d/2-.15]:part('Apron',(0,y,h-top-.055),(w-.2,.075,.13))
        for x in [-w/2+.15,w/2-.15]:part('Apron',(x,0,h-top-.055),(.075,d-.2,.13))
    elif kind=='chair':
        part('Seat',(0,0,.49),(.5,.5,.10));part('Upholstery',(0,-.01,.556),(.42,.40,.04),1)
        for x in [-.18,.18]:
            for y in [-.18,.18]:part('Leg',(x,y,.235),(.085,.085,.47))
            part('BackPost',(x,.19,.79),(.065,.065,.68))
        part('BackTop',(0,.19,1.09),(.45,.085,.14))
        part('BackBottom',(0,.19,.66),(.42,.075,.08))
        for x in [-.105,0,.105]:part('BackSlat',(x,.19,.88),(.055,.055,.38))
    elif kind=='sofa':
        part('Base',(0,0,.29),(w,d,.38),0);part('Back',(0,d/2-.09,.67),(w,.18,.56),0)
        for x in [-w/2+.10,w/2-.10]:part('Arm',(x,0,.51),(.20,d,.46),0)
        n=2 if w<2.6 else 3
        for i in range(n):part('Cushion',(-w/2+.2+(w-.4)*(i+.5)/n,-.055,.53),((w-.4)/n-.025,d-.23,.15),1)
        for x in [-w/2+.15,w/2-.15]:
            for y in [-d/2+.12,d/2-.12]:part('Foot',(x,y,.07),(.1,.1,.14),2)
    elif kind=='bed':
        part('Frame',(0,0,.23),(w,d,.28),0);part('Mattress',(0,0,.47),(w-.08,d-.08,.23),1)
        part('Headboard',(0,d/2-.035,.65),(w,.085,.90),0)
        part('Blanket',(0,-.25,.60),(w-.10,d-.7,.04),2)
        for x in [-w*.24,w*.24]:part('Pillow',(x,d/2-.37,.640),(w*.4,.42,.11),1)
        for x in [-w/2+.1,w/2-.1]:
            for y in [-d/2+.1,d/2-.1]:part('Foot',(x,y,.09),(.12,.12,.18),0)
        h=1.10
    elif kind=='shelf':
        part('Back',(0,d/2-.035,h/2),(w,.07,h))
        for x in [-w/2+.035,w/2-.035]:part('Side',(x,0,h/2),(.07,d,h))
        for z in [.04,h*.34,h*.67,h-.04]:part('Shelf',(0,0,z),(w,d,.075))
        for row,z in enumerate([h*.34,h*.67]):
            for i in range(max(2,int(w/.16))):
                bh=.18+.04*((i+row)%3)
                part('Book',(-w/2+.13+i*.14,-d*.12,z+.04+bh/2),(.095,min(.23,d-.12),bh),1+(i%2))
    elif kind=='bath':
        part('Base',(0,0,.10),(w,d,.20));
        for x in [-w/2+.05,w/2-.05]:part('Rim',(x,0,.40),(.1,d,.48))
        for y in [-d/2+.06,d/2-.06]:part('End',(0,y,.40),(w,.12,.48))
        h=.64
    elif kind=='toilet':
        part('Pedestal',(0,.03,.18),(w*.6,d*.6,.36));part('Bowl',(0,-.08,.38),(w,d*.72,.18))
        part('Seat',(0,-.08,.48),(w*.96,d*.68,.045),1);part('Cistern',(0,d/2-.10,.61),(w*.85,.22,.55));h=.89
    elif kind=='sink':
        part('Cabinet',(0,0,h*.43),(w,d,h*.86),0);part('Basin',(0,0,h-.06),(w+.02,d+.02,.12),1)
    elif kind=='appliance':
        part('Body',(0,0,h/2),(w,d,h));part('Door',(0,-d/2-.02,h*.46),(w*.72,.05,h*.62),1)
        part('Glass',(0,-d/2-.05,h*.46),(w*.48,.018,h*.42),2)
        for x in [-.18,0,.18]:part('Dial',(x,-d/2-.026,h*.86),(.045,.03,.045),1)
    elif kind=='piano':
        part('Body',(0,.10,h*.52),(w,d*.65,h*.96));part('Keyboard',(0,-d*.32,.76),(w*.9,d*.34,.13),1)
        for i in range(22):part('Key',(-w*.43+i*w*.039,-d*.36,.8375),(w*.036,d*.24,.025),1+(i%3==0))
    elif kind=='fireplace':
        part('Hearth',(0,-.04,.09),(w+.08,d+.08,.18),0)
        for x in [-w*.39,w*.39]:part('Jamb',(x,0,h*.48),(w*.22,d,h*.84),0)
        part('Mantel',(0,0,h-.10),(w+.06,d+.06,.20),0);part('Firebox',(0,d*.35,h*.4),(w*.54,.035,h*.60),2)
    elif kind=='clock':
        part('Body',(0,0,h*.48),(w,d,h*.96));part('Dial',(0,-d/2-.025,h*.83),(w*.86,.05,w*.86),1)
    elif kind=='breaker':
        part('Box',(0,0,h/2),(w,d,h),0)
        for x in [-w*.24,0,w*.24]:part('Switch',(x,-d/2-.025,h*.53),(.065,.065,.20),1)
    else:
        part('Body',(0,0,h/2),(w,d,h),0)
        n=2 if w>.9 else 1
        for i in range(n):
            x=-w/2+w*(i+.5)/n
            part('Door',(x,-d/2-.018,h*.51),(w/n-.035,.035,h*.88),0)
            part('Handle',(x+w/n*.30,-d/2-.045,h*.53),(.03,.045,.16),1)
        if 'Counter' in family or 'Vanity' in family:
            part('Countertop',(0,0,h+.025),(w+.025,d+.025,.05),2)
        if 'Vanity' in family or family=='KitchenCounterNorth':
            sx=-w*.24 if family=='KitchenCounterNorth' else 0
            bw=min(.58,w*.7);bd=min(.40,d*.7)
            part('SinkBottom',(sx,0,h+.06),(bw,bd,.035),2)
            for x in [sx-bw/2,sx+bw/2]:part('SinkRim',(x,0,h+.10),(.035,bd+.04,.10),2)
            for y in [-bd/2,bd/2]:part('SinkRim',(sx,y,h+.10),(bw,.035,.10),2)
            part('Tap',(sx,bd/2+.025,h+.19),(.055,.05,.25),1)
        if family=='KitchenCounterNorth':
            for x in [w*.2,w*.32]:
                for y in [-.14,.14]:part('Burner',(x,y,h+.065),(.24,.24,.035),1)
    pool=wood_pool if kind in ['table','chair','bed','shelf','cabinet','piano','clock'] and family!='StorageLocker' else special_pool
    tile=pool.pop(0)
    tiles=[tile,32+(len(furniture)%8),56+(len(furniture)%8)]
    if kind in ['appliance','breaker','sink','toilet','bath','fireplace']:tiles=[48+len(furniture)%8,50,55]
    if kind=='sofa':tiles=[40+len(furniture)%8,32+len(furniture)%8,56+len(furniture)%8]
    name=family+'_001_v06'
    me=bpy.data.meshes.new(name+'_Mesh');me.from_pydata(vertices,[],faces);me.update()
    o=bpy.data.objects.new('GEO_'+name,me);FG.objects.link(o);o.location=(cx,cy,base);o.rotation_euler.z=yaw
    for i,t in enumerate(tiles):me.materials.append(atlasmat(family+'_'+str(i),t))
    for f,mi in zip(me.polygons,material_ids):f.material_index=int(mi)
    setatlas(o,tiles)
    # 家具を回り込む際に細い脚へ引っ掛からないよう、占有範囲を単純な箱で表す。
    h=max(h,max(p['center'][2]+p['size'][2]/2 for p in parts))
    q=box('COL_'+name,(cx,cy,base+h/2),(w+.02,d+.06,h),'Metal',FC)
    # boxはワールド頂点なので、原点を家具中心へ移してから表示メッシュと同じ回転にする。
    for v in q.data.vertices:v.co-=Vector((cx,cy,base))
    q.location=(cx,cy,base);q.rotation_euler.z=yaw;q.hide_render=True;q.display_type='WIRE'
    o['collision_owner']=q.name;q['render_owner']=o.name;o['revision']='v06';q['revision']='v06'
    for old,new in [(spec['old_collider'],q.name)]:history[old]=new
    spec.update(render=o.name,collider=q.name,parts=parts,texture_tiles=tiles,rotation=yaw,height=h)
    furniture.append(spec);texture_slots.append({'object':o.name,'material':me.materials[0].name,'tile':tiles[0]})
    # 天板の内側へ整理した生活小物。天板を貫通したり空中に浮かない高さで置く。
    if kind=='table':
        for i in range(3 if family=='DiningTable' else 2):
            px=cx+(-.25+i*.25 if w>1 else 0);py=cy+(i-1)*min(.45,d*.22)
            if family in ['DiningTable','KitchenIsland']:
                vv=[(px+.14*math.cos(k*math.tau/12),py+.14*math.sin(k*math.tau/12),h+z) for z in [.005,.025] for k in range(12)]
                ff=[tuple(reversed(range(12))),tuple(range(12,24))]+[(k,(k+1)%12,(k+1)%12+12,k+12) for k in range(12)]
                ob=mesh('GEO_'+family+'_Plate_%03d_v06'%(i+1),vv,ff,'Ceramic',FG)
            else:
                ob=box('GEO_'+family+'_Clutter_%03d'%(i+1),(px,py,h+.04),(.18,.25,.08),'Paper',FG)
            ob['collision_owner']=q.name
    print('FURNITURE',name,kind,flush=True)

# 消えた棚の付属品として残った装飾は、新しいオーナーへ参照を引き継ぐ。
for o in s.objects:
    if o.get('collision_owner') in history:o['collision_owner']=history[o['collision_owner']]

# 1階全室の天井を復元し、旧階段の上にも連続した天井を張る。
polys=list(meta['rooms_world_1F'].values())
for name,poly in meta['rooms_world_1F'].items():slab('GEO_Ceiling_'+name,poly,3.10,'Ceiling',CG,CC,.10)

# 室内平面の和集合に沿う寄棟屋根。距離場を共有するので部屋境界で屋根が食い違わない。
xs=sorted(set(round(x,5) for poly in polys for x,y in poly));ys=sorted(set(round(y,5) for poly in polys for x,y in poly))
cells=[];edges={}
inside=lambda x,y:any(pointin((x,y),poly) for poly in polys)
occupied={(i,j) for i in range(len(xs)-1) for j in range(len(ys)-1) if inside((xs[i]+xs[i+1])/2,(ys[j]+ys[j+1])/2)}
empty={(i,j) for i in range(len(xs)-1) for j in range(len(ys)-1)}-occupied
outside={p for p in empty if p[0] in [0,len(xs)-2] or p[1] in [0,len(ys)-2]};queue=list(outside)
while queue:
    i,j=queue.pop()
    for q in [(i-1,j),(i+1,j),(i,j-1),(i,j+1)]:
        if q in empty and q not in outside:outside.add(q);queue.append(q)
# 部屋ポリゴンの間の小さな隙間を天窓にしない。外周へ通じる凹部だけを残す。
occupied|=empty-outside
for i,(a,b) in enumerate(zip(xs,xs[1:])):
    for j,(c,d) in enumerate(zip(ys,ys[1:])):
        if (i,j) not in occupied:continue
        cells.append((a,b,c,d))
        for p,q in [((a,c),(b,c)),((b,c),(b,d)),((b,d),(a,d)),((a,d),(a,c))]:
            key=tuple(sorted([p,q]));edges[key]=edges.get(key,0)+1
outline=[e for e,n in edges.items() if n==1]
def distance(x,y):
    best=1e9
    for (a,b),(c,d) in outline:
        t=max(0,min(1,((x-a)*(c-a)+(y-b)*(d-b))/max((c-a)**2+(d-b)**2,1e-9)))
        best=min(best,math.hypot(x-a-t*(c-a),y-b-t*(d-b)))
    return best
roof_vs=[];roof_fs=[];lookup={}
def roof_vert(x,y):
    key=(round(x,5),round(y,5))
    if key not in lookup:lookup[key]=len(roof_vs);roof_vs.append((x,y,3.20+.34*distance(x,y)))
    return lookup[key]
for a,b,c,d in cells:
    nx=max(1,math.ceil((b-a)/1.1));ny=max(1,math.ceil((d-c)/1.1))
    for i in range(nx):
        for j in range(ny):
            x0=a+(b-a)*i/nx;x1=a+(b-a)*(i+1)/nx;y0=c+(d-c)*j/ny;y1=c+(d-c)*(j+1)/ny
            ids=[roof_vert(x0,y0),roof_vert(x1,y0),roof_vert(x1,y1),roof_vert(x0,y1)]
            roof_fs.extend([(ids[0],ids[1],ids[2]),(ids[0],ids[2],ids[3])])
o=mesh('GEO_SingleStoreyRoof_001_v06',roof_vs,roof_fs,'RoofShingle',RG);proxy(o,RC)
for i,((a,b),(c,d)) in enumerate(outline):
    box('GEO_Eave_%03d'%i,((a+c)/2,(b+d)/2,3.10),(abs(c-a)+.30,abs(d-b)+.30,.20),'Trim',RG,RC)

# 完成版の名前・参照だけをv06へ更新する。v05ファイル自体には書き込まない。
for o in s.objects:
    o.name=o.name.replace('_v05','_v06');o['revision']='v06'
    for key in ['collision_owner','render_owner']:
        if key in o:o[key]=o[key].replace('_v05','_v06')
for c in bpy.data.collections:c.name=c.name.replace('_v05','_v06')
for im in bpy.data.images:
    fn=im.filepath.replace('\\','/').rsplit('/',1)[-1]
    if (P/'textures'/fn).is_file():im.filepath=str(P/'textures'/fn)
s.name='Mansion_Horror_v06'
bpy.context.view_layer.update()
dynamic=[o for o in s.objects if o.type=='MESH' and o.name.startswith('GIMMICK_Door_')]
render=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GEO_','GIMMICK_')) and o not in dynamic]
architecture_render=[o for o in render if o.name not in FG.objects]
js('surface_repairs_v06.json',cleanup(architecture_render,True));bpy.context.view_layer.update()
js('surface_audit_v06.json',cleanup(architecture_render))
collisions=[o for o in s.objects if o.type=='MESH' and o.name.startswith('COL_') and not any('DoorCOL' in c.name for c in o.users_collection)]
exterior=[o for o in render if any(c.name in ['Exterior_GEO_v06','Roof_GEO_v06'] for c in o.users_collection)]
stats={}
for file,items in [('mansion_render_v06.obj',render+dynamic),('mansion_static_v06.obj',render),('mansion_interior_v06.obj',[o for o in render if o not in exterior]+dynamic),('mansion_exterior_v06.obj',exterior),('mansion_collision_v06.obj',collisions),('nav_input_v06.obj',collisions)]:stats[file]=export_obj(file,items)
meta=json.loads(json.dumps(meta).replace('_v05','_v06'))
meta['doors']=[d for d in meta['doors'] if d['name'] in bpy.data.objects]
for d in meta['doors']:
    export_obj(d['asset'],[bpy.data.objects[d['name']]],True);export_obj(d['collider_asset'],[bpy.data.objects[d['collider']]],True)
mtl=[]
for m in set(m for o in render+dynamic+collisions for m in o.data.materials if m):
    images=[n.image for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image] if m.use_nodes else []
    fn=images[0].filepath.replace('\\','/').rsplit('/',1)[-1] if images else 'T_Trim_002.png'
    mtl+=['newmtl '+m.name,'Kd 1 1 1','Ka .05 .05 .05','Ks .02 .02 .02','Ns 4','illum 2','map_Kd textures/'+fn,'']
(P/'mansion_v06.mtl').write_text('\n'.join(mtl),encoding='utf8')
meta.update(revision='v06',source_revision='v05',storeys=1,rooms_world_2F={},second_floor_z=None,stairs=None,attic_hatch=None,triangles=stats)
meta['ducts']=[d for d in meta['ducts'] if d['floor_z']<1]
meta['duct_entries']=[d for d in meta['duct_entries'] if d['floor_z']<1]
meta['hiding_places']=[h for h in meta['hiding_places'] if h['name'] in bpy.data.objects]
meta['exterior_windows']=[w for w in meta['exterior_windows'] if w['source'] in bpy.data.objects]
meta['exterior_faces']=[f for f in meta.get('exterior_faces',[]) if f['object'] in bpy.data.objects]
if 'room_materials' in meta:
    for key,items in meta['room_materials'].items():
        if isinstance(items,dict):meta['room_materials'][key]={k:v for k,v in items.items() if k in meta['rooms_world_1F']}
meta['limitations']=['Exterior ground and roads intentionally absent. Exterior door thresholds have no outside walkable ground.','Only first-floor ducts remain.','Furniture uses unique material/atlas region assignments; geometry and colliders rebuilt.','Runtime door/hide/posture logic remains engine-owned.']
meta['surface_repairs']='surface_repairs_v06.json';meta['object_history']='object_history_v06.json';meta['collision_pairs']='collider_pairs_v06.json'
js('stage_manifest_v06.json',meta);js('removed_objects_v06.json',removed);js('furniture_rebuild_v06.json',furniture);js('furniture_texture_assignments_v06.json',texture_slots);js('object_history_v06.json',history)
js('collider_pairs_v06.json',[{'render':o.name,'colliders':[o.get('collision_owner')] if o.get('collision_owner','') in bpy.data.objects else [re.sub(r'^(GEO|GIMMICK)_','COL_',o.name)] if re.sub(r'^(GEO|GIMMICK)_','COL_',o.name) in bpy.data.objects else [],'detail_without_dedicated_collision':False} for o in render+dynamic])
for c in bpy.data.collections:
    c.hide_render='COL' in c.name or 'GUIDE' in c.name.upper()
    c.hide_viewport=c.hide_render or c in [RG,CG]
for o in s.objects:
    if o.name.startswith('COL_'):o.hide_render=True
camera=s.camera
if camera is None:
    data=bpy.data.cameras.new('Camera_v06');camera=bpy.data.objects.new('VIEW_Exterior_v06',data);s.collection.objects.link(camera);s.camera=camera
camera.location=(46,-44,39);camera.data.type='ORTHO';camera.data.ortho_scale=60;camera.rotation_euler=(Vector((0,15,0))-camera.location).to_track_quat('-Z','Y').to_euler()
s.render.resolution_x=1400;s.render.resolution_y=1000;s.cycles.samples=16
bpy.ops.wm.save_as_mainfile(filepath=str(P/'mansion_horror_v06.blend'))
print('SAVED_V06',stats,'furniture',len(furniture),flush=True)
