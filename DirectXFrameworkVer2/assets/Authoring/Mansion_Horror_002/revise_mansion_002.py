"""Blender 4.5: preserve revision 001 and produce the numbered horror revision 002."""
import bpy, json, math, re, csv
import shutil
import numpy as np
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
P = AUTHORING
SRC=P.parent/'Mansion_Test'
REV='002'
s=bpy.data.scenes['Mansion_Test']; bpy.context.window.scene=s; s.name='Mansion_Horror_002'
oldmeta=json.loads((SRC/'stage_manifest.json').read_text(encoding='utf8'))
mapping={}; mats={}; additions=[]
def numbered(name):
    name=re.sub(r'\.(\d{3})$',lambda m:'_Part'+str(int(m[1])+1).zfill(3),name)
    return name+'_002'
for o in list(s.objects):
    old=o.name; o.name=numbered(old); mapping[old]=o.name; o['revision']='002'; o['source_object_001']=old
    if o.type=='MESH': o.data=o.data.copy(); o.data.name=o.name+'_Mesh'
for c in s.collection.children: c.name=numbered(c.name)
geo=bpy.data.collections['01_GEO_002']; col=bpy.data.collections['02_COL_002']; gimm=bpy.data.collections['03_GIMMICK_002']
pres=bpy.data.collections['06_PRESENTATION_002']; guides=bpy.data.collections['05_GUIDES_002']
detail=bpy.data.collections.new('07_Details_002'); s.collection.children.link(detail)
ceiling=bpy.data.collections.new('08_Ceilings_002'); s.collection.children.link(ceiling)
dynamiccol=bpy.data.collections.new('09_DoorCOL_002'); s.collection.children.link(dynamiccol)
ceilingcol=bpy.data.collections.new('10_CeilingCOL_002');s.collection.children.link(ceilingcol)
col.hide_viewport=False
bpy.context.view_layer.update()
def xy(p): return ((p[0]-710)/39,(920-p[1])/39)
def uv(o,period=1.5):
    layer=o.data.uv_layers.active or o.data.uv_layers.new(name='UVMap')
    for face in o.data.polygons:
        axes=[a for a in range(3) if a!=max(range(3),key=lambda i:abs(face.normal[i]))]
        for li in face.loop_indices:
            v=o.matrix_world@o.data.vertices[o.data.loops[li].vertex_index].co
            layer.data[li].uv=(v[axes[0]]/period,v[axes[1]]/period)
def box(name,p,size,z,material,collection=detail,owner=None):
    x,y=xy(p); bpy.ops.mesh.primitive_cube_add(size=1,location=(x,y,z+size[2]/2))
    o=bpy.context.object; base=name; part=1
    while bpy.data.objects.get(base+'_002'):
        part+=1;base=name+'_Part'+str(part).zfill(3)
    o.name=base+'_002'; o.scale=size; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for c in list(o.users_collection):c.objects.unlink(o)
    collection.objects.link(o); o.data.materials.append(mats[material]); uv(o)
    o['revision']='002'; o['collision_policy']='shared_parent' if owner else 'decorative_no_collision'
    if owner:o['collision_owner']=owner
    additions.append(o.name);return o
def cylinder(name,p,r,h,z,material,owner=None):
    x,y=xy(p); bpy.ops.mesh.primitive_cylinder_add(vertices=10,radius=r,depth=h,location=(x,y,z+h/2))
    o=bpy.context.object;o.name=name+'_002'
    for c in list(o.users_collection):c.objects.unlink(o)
    detail.objects.link(o);o.data.materials.append(mats[material]);uv(o)
    o['collision_policy']='shared_parent' if owner else 'decorative_no_collision'
    if owner:o['collision_owner']=owner
    additions.append(o.name);return o

# Native procedural albedo textures: low resolution, broad wear, no baked lighting.
n=256; rng=np.random.default_rng(29012); yy,xx=np.mgrid[:n,:n]/n
def noise(freq):
    a=rng.random((freq,freq)); gx=xx*freq;gy=yy*freq;ix=gx.astype(int);iy=gy.astype(int)
    fx=gx-ix;fy=gy-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy)
    return (a[iy%freq,ix%freq]*(1-fx)+a[iy%freq,(ix+1)%freq]*fx)*(1-fy)+(a[(iy+1)%freq,ix%freq]*(1-fx)+a[(iy+1)%freq,(ix+1)%freq]*fx)*fy
palette={
 'WoodFloor':(.105,.067,.038),'Door':(.075,.051,.031),'Furniture':(.090,.055,.031),
 'Trim':(.040,.033,.025),'Tile':(.25,.27,.20),'Stone':(.22,.20,.15),
 'Carpet':(.14,.034,.026),'Fabric':(.14,.15,.115),'Metal':(.105,.13,.115),
 'Brass':(.21,.14,.06),'Ceramic':(.43,.40,.30),'Glass':(.10,.15,.13),
 'Grass':(.040,.055,.033),'Paper':(.45,.36,.21),'Red':(.12,.035,.021),
 'Grime':(.048,.050,.026),'Ceiling':(.32,.30,.245),'Leather':(.075,.051,.042),
 'Plaster':(.25,.24,.18),'Ink':(.028,.027,.022),'FadedPhoto':(.21,.18,.13),
}
for name,color in palette.items():
    broad=noise(5); mid=noise(17);fine=rng.random((n,n));wear=noise(9)
    val=.60+.55*broad+.18*(mid-.5)+.16*(fine-.5)
    rgb=np.array(color)[None,None,:]*val[:,:,None]
    stain=np.maximum(0,.5-broad)*1.5
    rgb*=1-stain[:,:,None]
    if name in ['WoodFloor','Door','Furniture','Trim']:
        grain=.04*np.sin(xx*570+np.sin(yy*26)*4)+.025*np.sin(xx*1700+yy*30)
        rgb*=1+grain[:,:,None]
        seams=(np.mod(xx*5,1)<.020)|(np.mod(yy*2+np.floor(xx*5)%2*.5,1)<.010)
        rgb[seams]*=.30
        # Broken scratches follow the wood grain without raising collision geometry.
        scratches=(noise(71)>.69)&(np.mod(xx*89,1)<.15)
        rgb[scratches]*=1.65
    elif name in ['Tile','Ceramic']:
        if name=='Tile':
            grout=(np.mod(xx*4,1)<.04)|(np.mod(yy*4,1)<.04);rgb[grout]*=.30
            cracked=(abs(np.mod(xx*3+yy*.8,1)-.45)<.009)&(wear<.47);rgb[cracked]*=.32
        rust=np.clip((wear-.54)*3,0,.6);rgb=rgb*(1-rust[:,:,None])+np.array([.11,.055,.022])*rust[:,:,None]
    elif name in ['Metal','Brass','Red']:
        rust=np.clip((wear-.43)*3,0,.85);rgb=rgb*(1-rust[:,:,None])+np.array([.14,.061,.025])*rust[:,:,None]
        rgb*=1+(.055*np.sin(yy*1200))[:,:,None]
    elif name in ['Carpet','Fabric','Leather']:
        rgb*=1+(.035*np.sin(xx*800)+.035*np.sin(yy*800))[:,:,None]
        faded=np.maximum(0,broad-.46)*.5;rgb+=faded[:,:,None]*np.array([.20,.18,.11])
        if name=='Carpet':
            diamond=abs(np.sin(xx*math.pi*8)*np.sin(yy*math.pi*8))>.78
            rgb[diamond]*=1.55
    elif name=='Paper':
        lines=(np.mod(yy*27,1)<.13)&(xx>.12)&(xx<.88)&(wear>.2);rgb[lines]*=.4
    elif name=='FadedPhoto':
        silhouette=((xx-.51)**2/.045+(yy-.45)**2/.14)<1;rgb[silhouette]*=.23
    rgba=np.ones((n,n,4),np.float32);rgba[:,:,:3]=np.clip(rgb,.006,.75)
    im=bpy.data.images.new('TEX_'+name+'_002',width=n,height=n,alpha=False);im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw=str(P/'textures'/('T_'+name+'_002.png'));im.file_format='PNG';im.save()
for name in ['Wall']+list(palette):
    im=bpy.data.images.load(str(P/'textures'/('T_'+name+'_002.png')),check_existing=True)
    m=bpy.data.materials.new('MAT_'+name+'_002');m.use_nodes=True;m.diffuse_color=(*(palette.get(name,(.28,.23,.11))),1)
    nodes=m.node_tree.nodes;bs=nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.91;bs.inputs['Specular IOR Level'].default_value=.18
    tex=nodes.new('ShaderNodeTexImage');tex.image=im;tex.interpolation='Closest';tex.extension='REPEAT';m.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
    mats[name]=m;im.pack();im.filepath='//textures/T_'+name+'_002.png'
for o in list(s.objects):
    if o.type!='MESH':continue
    for i,m in enumerate(o.data.materials):
        key=m.name.removeprefix('MAT_').split('.')[0]
        if key in mats:o.data.materials[i]=mats[key]
    # Different world-space wall UV offsets break the obvious repeated stains.
    if o.name.startswith('GEO_Wall_'):
        for loop in o.data.uv_layers.active.data:loop.uv.x+=float(rng.integers(0,9))*.025
print('MATERIALS_READY',len(mats),flush=True)

# Restrained shape changes are inside the existing broad collision envelopes.
for o in list(geo.objects):
    if 'Sofa_' in o.name:
        o.data.materials[0]=mats['Leather']
    if any(t in o.name for t in ['_Chair_Back','Dining_W','Dining_E','StudyChair_Back']):
        # Preserve legs and navigable footprint; a slightly crooked chair back is enough.
        if '_Back_' in o.name:o.rotation_euler.z+=math.radians(float(rng.uniform(-3,3)))
    if 'Mattress' in o.name:
        for v in o.data.vertices:
            if v.co.z>0:v.co.z+=float(rng.uniform(-.025,.018))
for name,p,w,d,axis in [('SofaNorth',(280,551),2.4,.8,'x'),('SofaEast',(365,660),.9,1.7,'y')]:
    owner='COL_Sofa_'+('North' if axis=='x' else 'East')+'_002'
    if axis=='x':
        box('GEO_'+name+'_Backrest', (280,539),(w,.16,.38),.64,'Leather',owner=owner)
        for px in [239,321]:box('GEO_'+name+'_Arm',(px,551),(.23,.8,.25),.67,'Leather',owner=owner)
        for px in [263,294]:box('GEO_'+name+'_Cushion',(px,553),(.75,.58,.15),.82,'Fabric',owner=owner)
    else:
        box('GEO_'+name+'_Backrest',(380,660),(.15,d,.38),.67,'Leather',owner=owner)
        for py in [634,686]:box('GEO_'+name+'_Arm',(365,py),(.9,.20,.23),.70,'Leather',owner=owner)
    if bpy.data.objects.get(owner):bpy.data.objects[owner].scale.z=1.2

# Rumpled blanket with a small fixed vertex count.
verts=[];faces=[]
for j in range(6):
    for i in range(5):
        x,y=xy((439+i*15,133+j*12));verts.append((x,y,.68+.035*math.sin(i*1.8+j*.7)))
for j in range(5):
    for i in range(4):a=j*5+i;faces.append((a,a+1,a+6,a+5))
me=bpy.data.meshes.new('Blanket_002');me.from_pydata(verts,[],faces);me.update();o=bpy.data.objects.new('GEO_BedBlanket_002',me);detail.objects.link(o);me.materials.append(mats['Fabric']);uv(o);o['collision_owner']='COL_BedFrame_002'

# Personal clutter stays on tables and counters, outside circulation routes.
for i,(px,py) in enumerate([(586,472),(646,503),(616,545)]):
    owner='COL_DiningTable_002';cylinder('GEO_DiningCup_'+str(i+1).zfill(3),(px,py),.085,.14,.94,'Ceramic',owner)
    cylinder('GEO_DiningCupTea_'+str(i+1).zfill(3),(px,py),.067,.005,1.068,'Ink',owner)
for i in range(5):
    o=box('GEO_AbandonedLetter_'+str(i+1).zfill(3),(272+i*7,605-i*5),(.24,.32,.008),.94+i*.008,'Paper',owner='COL_LivingCoffeeTable_002');o.rotation_euler.z=math.radians(i*17)
for i,(px,py) in enumerate([(941,353),(954,353),(1035,422),(1035,439)]):
    cylinder('GEO_KitchenJar_'+str(i+1).zfill(3),(px,py),.10,.24,.95,'Glass','COL_KitchenCounterNorth_002' if py==353 else 'COL_KitchenCounterEast_002')
cylinder('GEO_StainedCookingPot',(967,363),.27,.26,.96,'Metal','COL_KitchenCounterNorth_002')
cylinder('GEO_PotLid',(967,363),.29,.04,1.22,'Metal','COL_KitchenCounterNorth_002')
for i,px in enumerate([1203,1270,1336]):
    for j in range(4):
        box('GEO_StorageBook_%02d_%02d'%(i+1,j+1),(px-14+j*9,233),(.16,.23,.36),2.02,'Paper',owner='COL_StorageShelf'+('' if i==0 else '_Part'+str(i+1).zfill(3))+'_002')

# Door relief follows the open leaf; hinges remain the origin for engine interaction.
for o in list(gimm.objects):
    if o.type!='MESH' or not o.name.startswith('GIMMICK_Door_'):continue
    # Separate movable collision mesh for each door, excluded from the static navmesh source.
    q=o.copy();q.data=o.data.copy();q.name=o.name.replace('GIMMICK_','COL_');dynamiccol.objects.link(q);q['dynamic']=True;q['render_owner']=o.name;q.hide_render=True;q.display_type='WIRE'
    o['collision_owner']=q.name

# Framed portraits mounted against existing walls rather than free-standing obstacles.
for i,(p,axis,owner) in enumerate([((650,620),'H','LongHall'),((830,560),'H','LongHall'),((480,429),'V','Dining'),((395,345),'H','Study')]):
    dims=(.70,.055,.90) if axis=='H' else (.055,.70,.90)
    f=box('GEO_PortraitFrame_'+str(i+1).zfill(3),p,dims,1.05,'Trim');f['collision_policy']='wall_mounted_detail'
    px,py=p
    q=(px,py+1.4) if axis=='H' else (px+1.4,py)
    dims=(.57,.012,.75) if axis=='H' else (.012,.57,.75)
    photo=box('GEO_PortraitPhoto_'+str(i+1).zfill(3),q,dims,1.12,'FadedPhoto');photo['collision_policy']='wall_mounted_detail'
    layer=photo.data.uv_layers.active
    for face in photo.data.polygons:
        axes=[a for a in range(3) if a!=max(range(3),key=lambda j:abs(face.normal[j]))]
        for li in face.loop_indices:
            v=photo.data.vertices[photo.data.loops[li].vertex_index].co
            layer.data[li].uv=tuple(v[a]/dims[a]+.5 for a in axes)

# Broken plaster and damp patches are flat visual details; no snagging collider edges.
def patch(name,p,w,h,z,axis='H'):
    x,y=xy(p);points=[];count=12
    for i in range(count):
        a=i*math.tau/count;r=float(rng.uniform(.70,1));u=math.cos(a)*w*.5*r;v=math.sin(a)*h*.5*r
        points.append((x+u,y,z+v) if axis=='H' else (x,y+u,z+v))
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(points,[],[tuple(range(count))]);mesh.update()
    obj=bpy.data.objects.new(name+'_002',mesh);detail.objects.link(obj);mesh.materials.append(mats['Grime']);uv(obj);obj['collision_policy']='wall_mounted_detail';return obj
for i,(p,w,h,z,axis) in enumerate([((920,712),2,.5,.4,'H'),((751,445),.7,1.1,.9,'V'),((826,178),.7,.8,.65,'V'),((1250,528),1,.5,.45,'H'),((1148,440),.7,1,.75,'V'),((310,481),1.3,.65,.6,'H')]):
    # Offset toward the room so the decal does not z-fight with the wall.
    px,py=p
    if axis=='H':py+=4
    else:px+=4
    patch('GEO_DampPatch_'+str(i+1).zfill(3),(px,py),w,h,z,axis)

# Ragged curtains: a coarse folded silhouette, hung alongside opaque windows.
for i,(px,py,axis) in enumerate([(473,60,'H'),(140,715,'H'),(885,95,'H'),(145,391,'V')]):
    for side in [-1,1]:
        v=[];f=[]
        for k in range(6):
            u=(k/5-.5)*.34+side*.65;fold=.05*math.sin(k*2.1)
            x,y=xy((px,py)); base=(x+u,y-.13-fold) if axis=='H' else (x+.13+fold,y+u)
            v.extend([(*base,.9+.11*math.sin(k*2.4)),(*base,2.27)])
        for k in range(5):f.append((2*k,2*k+2,2*k+3,2*k+1))
        m=bpy.data.meshes.new('Curtain');m.from_pydata(v,[],f);m.update();o=bpy.data.objects.new('GEO_Curtain_%02d_%s_002'%(i+1,'L' if side<0 else 'R'),m);detail.objects.link(o);m.materials.append(mats['Fabric']);uv(o);o['collision_policy']='wall_mounted_detail'

# Optional solid ceilings give the first-person previews enclosed interiors.
for o in list(geo.objects):
    if not o.name.startswith('GEO_Floor_'):continue
    q=o.copy();q.data=o.data.copy();q.name=o.name.replace('GEO_Floor_','GEO_Ceiling_');ceiling.objects.link(q)
    for v in q.data.vertices:v.co.z+=3.18
    q.data.materials.clear();q.data.materials.append(mats['Ceiling']);q['collision_policy']='optional_ceiling'
    cp=q.copy();cp.data=q.data.copy();cp.name=q.name.replace('GEO_','COL_');ceilingcol.objects.link(cp);cp.hide_render=True;cp.display_type='WIRE';q['collision_owner']=cp.name
ceiling.hide_viewport=True;ceiling.hide_render=True

# Lighting is included as an editable preview; the exported albedo carries the wear.
for o in list(pres.objects):
    if o.type=='LIGHT':o.data=o.data.copy()
    if o.type=='LIGHT' and o.data.type=='POINT':o.data.energy=42;o.data.color=(1,.67,.34);o.data.shadow_soft_size=.14
    if o.name.startswith('PREVIEW_Sun'):o.data.energy=.75
if s.world:s.world=s.world.copy()
s.world.node_tree.nodes['Background'].inputs[0].default_value=(.18,.21,.19,1);s.world.node_tree.nodes['Background'].inputs[1].default_value=.28
for name,p,power in [('Living',(292,582),55),('Dining',(620,491),60),('Kitchen',(930,446),55),('LongHall',(810,668),35),('Entrance',(710,826),50),('NorthHall',(795,303),35),('Bathroom',(746,199),30),('Bedroom',(440,206),35)]:
    d=bpy.data.lights.new('PREVIEW_Practical_'+name+'_002','AREA');d.energy=power;d.shape='DISK';d.size=1.0;d.color=(1,.76,.50) if name!='Kitchen' else (.66,.78,.68)
    o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=(*xy(p),2.82)
    cylinder('GEO_CeilingFixture_'+name,p,.22,.10,2.86,'Metal')
    # A visible warm bulb avoids lights that appear to have no physical source.
    bulb=cylinder('GEO_CeilingBulb_'+name,p,.13,.04,2.82,'Ceramic')
    bulbmat=mats['Ceramic'].copy();bulbmat.name='MAT_Bulb_'+name+'_002'
    bs=bulbmat.node_tree.nodes.get('Principled BSDF');bs.inputs['Emission Color'].default_value=(1,.68,.34,1);bs.inputs['Emission Strength'].default_value=2.0
    bulb.data.materials[0]=bulbmat
# Broad low-intensity bounce keeps the main routes readable below the practical lights.
for i,p in enumerate([(1040,679),(860,679),(630,679),(615,490)]):
    d=bpy.data.lights.new('PREVIEW_Bounce_%02d_002'%i,'AREA');d.energy=85 if i<3 else 50;d.size=2;d.color=(.86,.85,.73)
    o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=(*xy(p),2.42)
for name,p,target in [('Hall',(1090,680),(540,650)),('Dining',(697,589),(605,438)),('Living',(422,689),(205,549))]:
    d=bpy.data.cameras.new('PREVIEW_Interior_'+name+'_002');d.lens=22;d.clip_start=.06;d.clip_end=100
    o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=(*xy(p),1.62)
    o.rotation_euler=(Vector((*xy(target),1.30))-o.location).to_track_quat('-Z','Y').to_euler()
s.render.engine='CYCLES';s.cycles.samples=32;s.cycles.use_denoising=True;s.render.resolution_x=1600;s.render.resolution_y=1100;s.render.resolution_percentage=100
s.view_settings.view_transform='AgX';s.view_settings.exposure=.30
guides.hide_render=True
dynamiccol.hide_viewport=False;dynamiccol.hide_render=True
ceiling.hide_viewport=False;ceilingcol.hide_viewport=False;ceilingcol.hide_render=True
bpy.context.view_layer.update()
print('DETAILS_READY',len(detail.objects),flush=True)

# Every original non-decorative component retains its proxy. Small details use a shared proxy.
pairings=[]
for o in list(geo.objects)+list(detail.objects)+list(gimm.objects)+list(ceiling.objects):
    if o.type!='MESH':continue
    cname=o.name.replace('GEO_','COL_',1).replace('GIMMICK_','COL_',1)
    if bpy.data.objects.get(cname) and bpy.data.objects[cname].users_collection[0] in [col,dynamiccol]:owner=cname
    else:owner=o.get('collision_owner','')
    if owner and not bpy.data.objects.get(owner):owner=''
    if not owner:
        # Associate decorative fragments with the nearest existing proxy, avoiding hundreds of tiny colliders.
        point=o.matrix_world@(sum((Vector(v) for v in o.bound_box),Vector())/8)
        best=None;dist=1e9
        for c in col.objects:
            if c.type!='MESH':continue
            pts=[c.matrix_world@Vector(v) for v in c.bound_box];lo=Vector([min(v[i] for v in pts) for i in range(3)]);hi=Vector([max(v[i] for v in pts) for i in range(3)])
            ds=sum(max(lo[i]-point[i],0,point[i]-hi[i])**2 for i in range(3))
            if ds<dist:best=c;dist=ds
        if best:owner=best.name
    o['collision_owner']=owner
    pairings.append({'render':o.name,'collider':owner,'policy':'dedicated' if owner==cname else 'shared_simplified','revision':'002'})

def objwrite(filename,objects,local=False):
    lines=['# Revision 002, metres, RH Y-up; existing Assimp converts to LH.','mtllib '+('../mansion_002.mtl' if local else 'mansion_002.mtl')];idx=1;nt=0
    if filename.startswith('../../Mesh/'):
        lines[1] = 'mtllib ../mansion.mtl'
    for o in objects:
        if o.type!='MESH':continue
        m=o.data;m.calc_loop_triangles();layer=m.uv_layers.active;normal=o.matrix_world.to_3x3().inverted().transposed()
        lines+=['o '+o.name,'usemtl '+m.materials[0].name]
        for tri in m.loop_triangles:
            face=[]
            for li in tri.loops:
                v=o.matrix_world@m.vertices[m.loops[li].vertex_index].co
                if local:v-=o.location
                no=(normal@tri.normal).normalized();t=layer.data[li].uv if layer else (0,0)
                lines+=['v %.6f %.6f %.6f'%(v.x,v.z,-v.y),'vt %.6f %.6f'%(t[0],t[1]),'vn %.6f %.6f %.6f'%(no.x,no.z,-no.y)];face.append('%d/%d/%d'%(idx,idx,idx));idx+=1
            lines.append('f '+' '.join(face));nt+=1
    (P/filename).write_text('\n'.join(lines)+'\n',encoding='utf8');return nt
mtl=[]
for k,m in mats.items():mtl+=['newmtl '+m.name,'Ka 0.05 0.05 0.05','Kd 1 1 1','Ks 0.02 0.02 0.02','Ns 4','d 1','illum 2','map_Kd textures/T_'+k+'_002.png','']
for m in bpy.data.materials:
    if m.name.startswith('MAT_Bulb_'):mtl+=['newmtl '+m.name,'Kd 1 1 1','Ke 0.15 0.10 0.05','illum 2','map_Kd textures/T_Ceramic_002.png','']
(P/'mansion_002.mtl').write_text('\n'.join(mtl),encoding='utf8')
statics=list(geo.objects)+list(detail.objects)+[o for o in gimm.objects if not o.name.startswith('GIMMICK_Door_')]
doors=[o for o in gimm.objects if o.name.startswith('GIMMICK_Door_')]
triangles={}
for filename,objects in [('mansion_render_002.obj',statics+doors),('mansion_static_002.obj',statics),('mansion_collision_002.obj',list(col.objects)),('mansion_doors_open_002.obj',doors),('mansion_ceiling_002.obj',list(ceiling.objects)),('mansion_door_collision_002.obj',list(dynamiccol.objects)),('mansion_ceiling_collision_002.obj',list(ceilingcol.objects))]:triangles[filename]=objwrite(filename,objects)
(P/'doors').mkdir(exist_ok=True)
for d in oldmeta['doors']:
    d['source_name_001']=d['name'];d['name']=mapping[d['name']];d['asset']='doors/'+d['name']+'.obj'
    # Door プレハブが使う扉だけをゲーム用に書き出し、残りは屋敷の検証用として制作フォルダに置く。
    if d['name'] == 'GIMMICK_Door_KitchenNorth_002':
        d['asset'] = '../../Mesh/Mansion_Horror/doors/GIMMICK_Door_KitchenNorth.obj'
        door_dir = (P/d['asset']).parent
        door_dir.mkdir(parents=True, exist_ok=True)
        # OBJ と MTL の相対パスを保つため、ゲーム側にもマテリアルと参照画像を同じ配置で出力する。
        (door_dir.parent/'mansion.mtl').write_text('\n'.join(mtl).replace('_002.png', '.png'), encoding='utf8')
        (door_dir.parent/'textures').mkdir(exist_ok=True)
        for line in mtl:
            if line.startswith('map_Kd '):
                texture = line.split(' ', 1)[1]
                shutil.copy2(P/texture, door_dir.parent/texture.replace('_002.png', '.png'))
    objwrite(d['asset'],[bpy.data.objects[d['name']]],True)
    d['collider']=d['name'].replace('GIMMICK_','COL_');d['collider_asset']='doors/'+d['collider']+'.obj';objwrite(d['collider_asset'],[bpy.data.objects[d['collider']]],True)
for h in oldmeta['hiding_places']:h['name']=mapping[h['name']]
oldmeta.update({'revision':'002','source_revision':'001 (Mansion_Test)','triangles':triangles,'added_objects':additions,'collision_pairs':'collider_pairs_002.json','object_history':'object_history_002.json','texture_style':'aged albedo; 256px native textures plus generated wallpaper; nearest filtering','ceilings':'Optional separate mesh, disabled in plan views; enable for interiors'})
(P/'stage_manifest_002.json').write_text(json.dumps(oldmeta,indent=2,ensure_ascii=False),encoding='utf8')
(P/'collider_pairs_002.json').write_text(json.dumps(pairings,indent=2),encoding='utf8')
(P/'object_history_002.json').write_text(json.dumps({'001_to_002':mapping,'new_in_002':additions},indent=2),encoding='utf8')
boxes=[]
for o in col.objects:
    if 'Floor_' in o.name or 'Exterior_' in o.name:continue
    pts=[o.matrix_world@Vector(v) for v in o.bound_box];boxes.append({'name':o.name,'min':[min(v[i] for v in pts) for i in range(3)],'max':[max(v[i] for v in pts) for i in range(3)]})
(P/'collision_bounds_002.json').write_text(json.dumps(boxes,indent=2),encoding='utf8')
s.camera=bpy.data.objects['PREVIEW_Overview_002']
for c in [col,dynamiccol,ceilingcol,ceiling]:c.hide_viewport=True
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':area.spaces.active.overlay.show_overlays=False;area.spaces.active.shading.type='MATERIAL';area.spaces.active.region_3d.view_perspective='CAMERA'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'mansion_horror_002.blend'))
print('REVISION_SAVED',triangles,flush=True)
