"""Build v03 from the immutable v02 Blender file. Metres, Blender Z-up."""
import bpy, json, math, re
import numpy as np
from pathlib import Path
from mathutils import Vector
from mathutils.geometry import tessellate_polygon
P=Path(__file__).resolve().parent;SRC=P.parent/'Mansion_Horror_002'; K=1.2; Z2=3.96
s=bpy.data.scenes['Mansion_Horror_002'];bpy.context.window.scene=s;s.name='Mansion_Horror_v03'
meta=json.loads((SRC/'stage_manifest_002.json').read_text(encoding='utf8'))
cols={};mats={};renames={};records=[];ports=[];ducts=[];newdoors=[]
for c in s.collection.children:
    c.hide_viewport=False
    c.name=c.name.replace('_002','_v03');cols[c.name]=c
bpy.context.view_layer.update()
def coll(name):
    c=bpy.data.collections.new(name);s.collection.children.link(c);cols[name]=c;return c
G1=cols['01_GEO_v03'];C1=cols['02_COL_v03'];I1=cols['03_GIMMICK_v03'];D1=cols['07_Details_v03'];CE1=cols['08_Ceilings_v03'];CC1=cols['10_CeilingCOL_v03']
G2=coll('F2_GEO_v03');C2=coll('F2_COL_v03');I2=coll('F2_GIMMICK_v03');ST=coll('Stair_GEO_v03');SC=coll('Stair_COL_v03')
DG=coll('Duct_GEO_v03');DC=coll('Duct_COL_v03');GUIDE=coll('Duct_Guides_v03');CE2=coll('F2_Ceiling_v03');CC2=coll('F2_CeilingCOL_v03');ATT=coll('Attic_GEO_v03');ATC=coll('Attic_COL_v03')
for o in list(s.objects):
    old=o.name;o.name=old.replace('_002','_v03');renames[old]=o.name
    o.location.x*=K;o.location.y*=K
    if o.type=='MESH':
        o.data=o.data.copy();o.data.name=o.name+'_Mesh'
        architecture=any(t in old for t in ['Floor_','Wall_','Wainscot_','Cornice_','Window','DoorFrame','Door_','Ceiling_','Ground','Exterior_','Rug','Runner'])
        if architecture:
            for v in o.data.vertices:v.co.x*=K;v.co.y*=K
    elif o.type=='CAMERA':o.data=o.data.copy();o.data.ortho_scale*=K;o.location.z*=K
    o['revision']='v03'
    for key in ['approach_blender_m']:
        if key in o:
            a=list(o[key]);a[0]*=K;a[1]*=K;o[key]=a
    if 'collision_owner' in o:o['collision_owner']=o['collision_owner'].replace('_002','_v03')
    if 'clear_width_m' in o:o['clear_width_m']*=K
    if 'EntranceStair' in old or 'Ceiling_EntranceHall' in old:bpy.data.objects.remove(o,do_unlink=True)
bpy.context.view_layer.update()
for m in bpy.data.materials:
    if m.name.startswith('MAT_') and '_002' in m.name:mats[m.name.removeprefix('MAT_').removesuffix('_002')]=m
for im in bpy.data.images:
    if im.name.startswith('TEX_') or im.filepath:
        name=im.filepath.replace('\\','/').rsplit('/',1)[-1]
        if (P/'textures'/name).is_file():im.filepath='//textures/'+name
F1={name:[((x-710)/39*K,(920-y)/39*K) for x,y in poly] for name,poly in meta['rooms'].items()}
F2={
 'MasterBedroom':[(-16.8,8),(-8.5,8),(-8.5,14.6),(-11,14.6),(-11,17.2),(-16.8,17.2)],
 'WalkInCloset':[(-11,14.6),(-8.5,14.6),(-8.5,17.2),(-11,17.2)],
 'GuestRoom':[(-8.5,10.6),(-1.3,10.6),(-1.3,17.2),(-8.5,17.2)],
 'ChildRoom':[(-1.3,10.6),(6.5,10.6),(6.5,17.2),(-1.3,17.2)],
 'Storage2F':[(6.5,10.6),(11,10.6),(11,17.2),(6.5,17.2)],
 'AtticAccess':[(11,10.6),(14.6,10.6),(14.6,15.2),(11,15.2)],
 'Toilet2F':[(14.6,8),(18,8),(18,12),(14.6,12)],
 'Hall2F':[(-8.5,8),(14.6,8),(14.6,10.6),(-8.5,10.6)],
}
def pointin(p,poly):
    x,y=p;inside=False
    for (a,b),(c,d) in zip(poly,poly[1:]+poly[:1]):
        if (b>y)!=(d>y) and x<(c-a)*(y-b)/(d-b)+a:inside=not inside
    return inside
def uv(o,period=1.5):
    lay=o.data.uv_layers.active or o.data.uv_layers.new(name='UVMap')
    for f in o.data.polygons:
        axes=[i for i in range(3) if i!=max(range(3),key=lambda k:abs(f.normal[k]))]
        for li in f.loop_indices:
            v=o.matrix_world@o.data.vertices[o.data.loops[li].vertex_index].co;lay.data[li].uv=(v[axes[0]]/period,v[axes[1]]/period)
def mesh(name,vs,fs,mat,group):
    me=bpy.data.meshes.new(name+'_Mesh');me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new(name,me);group.objects.link(o);me.materials.append(mats[mat]);uv(o);o['revision']='v03';return o
def proxy(o,group):
    q=o.copy();q.data=o.data.copy();q.name=re.sub(r'^(GEO|GIMMICK)_','COL_',o.name);group.objects.link(q);q.hide_render=True;q.display_type='WIRE';o['collision_owner']=q.name;q['render_owner']=o.name;return q
def box(name,p,dim,mat='Trim',group=G2,cgroup=None):
    x,y,z=p;w,d,h=[a/2 for a in dim]
    vs=[(x-w,y-d,z-h),(x+w,y-d,z-h),(x+w,y+d,z-h),(x-w,y+d,z-h),(x-w,y-d,z+h),(x+w,y-d,z+h),(x+w,y+d,z+h),(x-w,y+d,z+h)]
    fs=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    o=mesh(name if name.endswith('_v03') else name+'_v03',vs,fs,mat,group)
    if cgroup:proxy(o,cgroup)
    return o
def slab(name,poly,z,mat,group,cgroup=None,thick=.18):
    vs=[Vector((x,y,z)) for x,y in poly];n=len(vs)
    if sum(vs[i].x*vs[(i+1)%n].y-vs[(i+1)%n].x*vs[i].y for i in range(n))<0:vs.reverse()
    fs=[]
    for t in tessellate_polygon([vs]):
        ids=[i if isinstance(i,int) else next(j for j,v in enumerate(vs) if (v-i).length<1e-6) for i in t]
        fs.extend([tuple(ids),tuple(i+n for i in reversed(ids))])
    fs.extend([(i,i+n,(i+1)%n+n,(i+1)%n) for i in range(n)])
    o=mesh(name+'_v03',[tuple(v) for v in vs]+[(v.x,v.y,z-thick) for v in vs],fs,mat,group)
    if cgroup:proxy(o,cgroup)
    return o

# New surface families distinguish rooms through pattern, material and wear.
rng=np.random.default_rng(30914);n=256;Y,X=np.mgrid[:n,:n]/n
styles={'KitchenTile':((.23,.245,.16),'tile_oil'),'BathTile':((.50,.53,.49),'tile_lime'),'UtilityPaint':((.22,.28,.235),'paint'),
 'StudyPaper':((.12,.065,.055),'damask'),'BedroomPaper':((.30,.205,.19),'damask'),'GuestPaper':((.34,.30,.22),'damask'),
 'ChildPaper':((.31,.39,.40),'child'),'Concrete':((.19,.21,.195),'concrete'),'DustPlaster':((.29,.26,.20),'concrete'),'DuctMetal':((.22,.26,.255),'metal')}
def smooth_noise(k):
    a=rng.random((k,k));xx=X*k;yy=Y*k;i=xx.astype(int);j=yy.astype(int);u=xx-i;v=yy-j
    u=u*u*(3-2*u);v=v*v*(3-2*v)
    return (a[j%k,i%k]*(1-u)+a[j%k,(i+1)%k]*u)*(1-v)+(a[(j+1)%k,i%k]*(1-u)+a[(j+1)%k,(i+1)%k]*u)*v
for name,(color,kind) in styles.items():
    low=smooth_noise(5);grain=rng.random((n,n));v=.75+.4*low+.13*(grain-.5);rgb=v[:,:,None]*np.array(color)
    if kind.startswith('tile'):
        grout=(np.mod(X*5,1)<.034)|(np.mod(Y*5,1)<.034);rgb[grout]*=.3
        if kind=='tile_oil':rgb*=1-(np.maximum(0,.48-low)*1.1)[:,:,None]
        else:
            lime=np.maximum(0,low-.6)*.7;rgb+=lime[:,:,None];rgb[(grain<.14)&(low<.36)]*=.3
    elif kind=='damask':
        floral=(np.sin(X*math.pi*12)**2*np.sin(Y*math.pi*10)**2)>.67;rgb[floral]*=.7
    elif kind=='child':
        stripe=np.mod(X*8,1)<.055;rgb[stripe]*=.8
        scribble=(abs(np.sin(X*31+np.sin(Y*23))*.065+Y-.6)<.009)&(X>.12)&(X<.85);rgb[scribble]=(.16,.08,.065)
        rgb[(abs((X-.3)**2+(Y-.35)**2-.012)<.0014)]=(.18,.15,.075)
    elif kind=='paint':rgb[low<.3]=(.25,.23,.18)
    elif kind=='metal':
        seams=(np.mod(X*2,1)<.015)|(np.mod(Y*2,1)<.012);rgb[seams]*=.32
        rust=np.maximum(0,low-.58)[:,:,None];rgb=rgb*(1-rust)+np.array([.21,.09,.035])*rust
    rgba=np.ones((n,n,4),np.float32);rgba[:,:,:3]=np.clip(rgb,.008,.75)
    im=bpy.data.images.new('T_'+name+'_v03',width=n,height=n,alpha=False);im.pixels.foreach_set(rgba.ravel());im.filepath_raw=str(P/'textures'/('T_'+name+'_v03.png'));im.file_format='PNG';im.save();im.pack();im.filepath='//textures/T_'+name+'_v03.png'
    m=bpy.data.materials.new('MAT_'+name+'_v03');m.use_nodes=True;t=m.node_tree.nodes.new('ShaderNodeTexImage');t.image=im;t.interpolation='Closest';bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.88;m.node_tree.links.new(t.outputs['Color'],bs.inputs['Base Color']);mats[name]=m
wallstyle={'Living':'Wall','Study':'StudyPaper','Dining':'Wall','Kitchen':'KitchenTile','Bedroom':'BedroomPaper','BedroomCloset':'DustPlaster','Bathroom':'BathTile','Laundry':'UtilityPaint','Storage':'DustPlaster','BreakerRoom':'Concrete','Toilet':'BathTile','ToiletCloset':'DustPlaster','MasterBedroom':'BedroomPaper','WalkInCloset':'DustPlaster','GuestRoom':'GuestPaper','ChildRoom':'ChildPaper','Storage2F':'DustPlaster','AtticAccess':'Furniture','Toilet2F':'BathTile'}
floorstyle={'Living':'WoodFloor','Study':'Furniture','Bedroom':'Carpet','BedroomCloset':'WoodFloor','Kitchen':'KitchenTile','Bathroom':'BathTile','Laundry':'Concrete','Storage':'DustPlaster','BreakerRoom':'Concrete','Toilet':'BathTile','MasterBedroom':'Carpet','WalkInCloset':'WoodFloor','GuestRoom':'WoodFloor','ChildRoom':'Fabric','Storage2F':'DustPlaster','AtticAccess':'WoodFloor','Toilet2F':'BathTile','Hall2F':'WoodFloor'}
for o in G1.objects:
    if o.name.startswith('GEO_Floor_'):
        room=o.name.removeprefix('GEO_Floor_').removesuffix('_v03');o.data.materials.clear();o.data.materials.append(mats[floorstyle.get(room,'WoodFloor')]);o['room']=room
print('WIDENED_AND_MATERIALS',flush=True)

# Axis-aligned service openings are cut in both the rendering shell and the collision shell.
def cut_aabb(group,lo,hi,prefixes):
    for o in list(group.objects):
        if o.type!='MESH' or not o.name.startswith(prefixes):continue
        vs=[o.matrix_world@Vector(v) for v in o.bound_box];a=[min(v[i] for v in vs) for i in range(3)];b=[max(v[i] for v in vs) for i in range(3)]
        u=[max(a[i],lo[i]) for i in range(3)];v=[min(b[i],hi[i]) for i in range(3)]
        if any(v[i]-u[i]<1e-5 for i in range(3)):continue
        chunks=[([a[0],a[1],a[2]],[u[0],b[1],b[2]]),([v[0],a[1],a[2]],[b[0],b[1],b[2]]),([u[0],a[1],a[2]],[v[0],u[1],b[2]]),([u[0],v[1],a[2]],[v[0],b[1],b[2]]),([u[0],u[1],a[2]],[v[0],v[1],u[2]]),([u[0],u[1],v[2]],[v[0],v[1],b[2]])]
        name=o.name.removesuffix('_v03');matkey=next((k for k,m in mats.items() if m==o.data.materials[0]),'Wall');hidden=o.hide_render
        bpy.data.objects.remove(o,do_unlink=True)
        for j,(aa,bb) in enumerate(chunks):
            if min(bb[i]-aa[i] for i in range(3))<.003:continue
            q=box(name+'_Cut'+str(j+1).zfill(2),[(aa[i]+bb[i])/2 for i in range(3)],[bb[i]-aa[i] for i in range(3)],matkey,group);q.hide_render=hidden
def vent(name,axis,f,c,z,room,groups):
    w=1.10;h=1.15;lo=[c-w/2,f-.35,z-.015] if axis=='H' else [f-.35,c-w/2,z-.015];hi=[c+w/2,f+.35,z+h] if axis=='H' else [f+.35,c+w/2,z+h]
    for group in groups:cut_aabb(group,lo,hi,('GEO_Wall','COL_Wall','GEO_Wainscot','GEO_Window','COL_Window','GEO_F2Wall','COL_F2Wall','GEO_F2Window','COL_F2Window','GEO_F2Skirting'))
    pos=[c,f,z] if axis=='H' else [f,c,z]
    o=bpy.data.objects.new('GIMMICK_DuctEntry_'+name+'_v03',None);I2.objects.link(o);o.location=pos;o.empty_display_type='CUBE';o.empty_display_size=.4;o['requires_crouch']=True
    ports.append({'name':o.name,'room':room,'floor_z':z,'center_blender':pos,'width':w,'height':h,'axis':axis})
    # Narrow metal frame stays outside the clear aperture.
    for side in [-1,1]:
        p=(c+side*(w/2+.035),f,z+h/2) if axis=='H' else (f,c+side*(w/2+.035),z+h/2)
        dim=(.06,.26,h) if axis=='H' else (.26,.06,h);box('GEO_VentFrame_'+name+str(side),p,dim,'Metal',DG)

# Upper floor layout. Each shared partition is generated only once.
for name,poly in F2.items():
    slab('GEO_F2Floor_'+name,poly,Z2,floorstyle.get(name,'WoodFloor'),G2,C2,Z2-3.0)
    slab('GEO_F2Ceiling_'+name,poly,Z2+3.18,'Ceiling',CE2,CC2)
F2doors=[('MasterHall','V',-8.5,9.3,1.4,'Hall2F','MasterBedroom'),('Closet','H',14.6,-9.75,1.25,'MasterBedroom','WalkInCloset'),('ClosetGuest','V',-8.5,15.65,1.25,'WalkInCloset','GuestRoom'),('GuestHall','H',10.6,-5.3,1.4,'Hall2F','GuestRoom'),('GuestChild','V',-1.3,13.6,1.25,'GuestRoom','ChildRoom'),('ChildHall','H',10.6,2.0,1.4,'Hall2F','ChildRoom'),('StoreHall','H',10.6,8.5,1.4,'Hall2F','Storage2F'),('StoreAttic','V',11,12.0,1.25,'Storage2F','AtticAccess'),('AtticHall','H',10.6,12.8,1.25,'Hall2F','AtticAccess'),('ToiletHall','V',14.6,9.3,1.25,'Hall2F','Toilet2F')]
lines={}
for poly in F2.values():
    for a,b in zip(poly,poly[1:]+poly[:1]):
        ax='H' if a[1]==b[1] else 'V';f=a[1] if ax=='H' else a[0];lo,hi=sorted([a[0],b[0]] if ax=='H' else [a[1],b[1]]);lines.setdefault((ax,f),[]).append((lo,hi))
cuts={}
for n,ax,f,c,w,a,b in F2doors:cuts.setdefault((ax,f),[]).append((c-w/2,c+w/2,'door'))
cuts.setdefault(('H',8),[]).append((-2.8,4.8,'arch'))
for x in [-14,-5,2,8.5]:cuts.setdefault(('H',17.2),[]).append((x-.65,x+.65,'window'))
idx=0
for (ax,f),spans in lines.items():
    cc=cuts.get((ax,f),[]);pts=sorted(set([v for ab in spans for v in ab]+[v for a,b,k in cc for v in (a,b)]))
    for a,b in zip(pts,pts[1:]):
        mid=(a+b)/2
        if not any(lo<=mid<=hi for lo,hi in spans):continue
        kind=next((k for lo,hi,k in cc if lo<=mid<=hi),None);levels=[(0,3)] if not kind else ([(2.3,.7)] if kind in ['door','arch'] else [(0,1.25),(2.25,.75)])
        idx+=1
        for j,(z,h) in enumerate(levels):box('GEO_F2Wall_%03d_%d'%(idx,j),(mid,f,Z2+z+h/2) if ax=='H' else (f,mid,Z2+z+h/2),(b-a,.18,h) if ax=='H' else (.18,b-a,h),'Wall',G2,C2)
        if kind=='window':box('GEO_F2Window_%03d'%idx,(mid,f,Z2+1.75) if ax=='H' else (f,mid,Z2+1.75),(b-a,.12,1) if ax=='H' else (.12,b-a,1),'Glass',G2,C2)
for name,ax,f,c,w,a,b in F2doors:
    hinge=(c-w/2,f,Z2) if ax=='H' else (f,c-w/2,Z2);sgn=-1 if name=='MasterHall' else 1
    p=(hinge[0],hinge[1]+w/2,Z2+1.1) if ax=='H' else (hinge[0]+sgn*w/2,hinge[1],Z2+1.1)
    o=box('GIMMICK_F2Door_'+name,p,(.065,w,2.2) if ax=='H' else (w,.065,2.2),'Door',I2)
    for v in o.data.vertices:v.co-=Vector(hinge)
    o.location=hinge;proxy(o,cols['09_DoorCOL_v03']);newdoors.append({'name':o.name,'room_a':a,'room_b':b,'center_blender':[c,f,Z2] if ax=='H' else [f,c,Z2],'hinge_blender':list(hinge),'hinge_engine':[hinge[0],hinge[2],hinge[1]],'clear_width_m':w,'clear_height_m':2.3,'default_state':'open','axis':ax})

# U stair: visible treads, smooth solid ramps for capsule motion and Recast.
def ramp(name,x0,x1,y0,y1,z0,z1):
    vs=[(x0,y0,-.05),(x1,y0,-.05),(x1,y1,-.05),(x0,y1,-.05),(x0,y0,z0),(x1,y0,z0),(x1,y1,z1),(x0,y1,z1)]
    fs=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    o=mesh('COL_StairRamp_'+name+'_v03',vs,fs,'WoodFloor',SC);o.hide_render=True
ramp('Lower',-2.8,-1.2,1.2,4.5,0,2.16);ramp('Upper',.6,2.2,1.2,4.5,3.96,2.16)
for i in range(12):
    rise=(i+1)*.18
    box('GEO_StairLower_%02d'%i,(-2,1.2+(i+.5)*.275,rise/2),(1.6,.275,rise),'WoodFloor',ST)
for i in range(10):
    h=2.16+(i+1)*.18
    box('GEO_StairUpper_%02d'%i,(1.4,4.5-(i+.5)*.33,h/2),(1.6,.33,h),'WoodFloor',ST)
box('GEO_StairMidLanding',(-.3,5.2,2.07),(5,1.4,.18),'WoodFloor',ST,SC)
for n,poly in {'Front':[(-2.8,0),(4.8,0),(4.8,1.2),(-2.8,1.2)],'Side':[(2.2,1.2),(4.8,1.2),(4.8,8),(2.2,8)],'Rear':[(-2.8,6.3),(2.2,6.3),(2.2,8),(-2.8,8)]}.items():slab('GEO_StairTop_'+n,poly,Z2,'WoodFloor',ST,SC)
for n,p,d in [('South',(1,0,Z2+1.5),(7.6,.18,3)),('West',(-2.8,4,Z2+1.5),(.18,8,3)),('East',(4.8,4,Z2+1.5),(.18,8,3))]:box('GEO_StairLobbyWall_'+n,p,d,'Wall',ST,SC)
slab('GEO_StairLobbyCeiling',[(-2.8,0),(4.8,0),(4.8,8),(-2.8,8)],Z2+3.18,'Ceiling',CE2,CC2)
for n,p,d in [('TopInner',(2.23,3.75,Z2+.48),(.08,5.1,.96)),('RearEdge',(-.3,6.3,Z2+.48),(5,.08,.96)),('FrontEdge',(-1.1,1.2,Z2+.48),(3.4,.08,.96))]:box('GEO_StairGuard_'+n,p,d,'Trim',ST,SC)
print('SECOND_FLOOR_AND_STAIRS',flush=True)

# Upper-floor furnishings preserve normal clear corridors.
def furn(name,p,dim,mat='Furniture'):
    return box('GEO_F2_'+name,(p[0],p[1],Z2+dim[2]/2),dim,mat,G2,C2)
def bed(name,x,y,w):
    furn(name+'_Frame',(x,y),(w,2.2,.38));box('GEO_F2_'+name+'_Mattress',(x,y,Z2+.50),(w-.08,2.08,.24),'Fabric',G2)
    box('GEO_F2_'+name+'_Head',(x,y+1.05,Z2+.7),(w+.1,.12,1.4),'Furniture',G2)
    box('GEO_F2_'+name+'_Pillow',(x,y+.7,Z2+.67),(w*.7,.42,.15),'Ceramic',G2)
bed('MasterBed',-14.0,13.5,1.9);bed('GuestBed',-5.7,14,1.5);bed('ChildBed',1,14.7,1.1)
for name,p,dim,mat in [('MasterDresser',(-16.25,10.1),(.65,2,1.15),'Furniture'),('GuestDesk',(-2.1,15.7),(1.1,.65,.8),'Furniture'),('ChildDesk',(4.8,15.8),(1.4,.65,.75),'Furniture'),('ChildToyChest',(4.8,11.5),(1.1,.6,.55),'Door'),('StorageShelfA',(7.05,13.7),(.65,2.1,2.0),'Furniture'),('StorageShelfB',(10.4,13.8),(.65,1.7,1.9),'Furniture'),('ToiletWC',(17,10.6),(.6,.85,.48),'Ceramic'),('ToiletSink',(15.6,11.5),(.75,.45,.84),'Ceramic'),('ClosetCabinet',(-10.55,15.5),(.55,1.25,2.1),'Furniture')]:furn(name,p,dim,mat)
for i in range(4):box('GEO_F2_ChildBlock_%02d'%i,(4.45+i*.22,11.5,Z2+.65),(.16,.16,.18),['Door','Paper','Fabric','Red'][i],G2)
for name,p in [('MasterCloset',(-9.5,15.6)),('StorageShelf',(8.2,13.7)),('GuestBed',(-4.3,13.8))]:
    o=bpy.data.objects.new('HIDE_F2_'+name+'_v03',None);I2.objects.link(o);o.location=(*p,Z2);o['approach_blender_m']=[*p,Z2]

# Low-polygon trim and everyday clutter give the upper floor a lived-in scale.
for o in list(G2.objects):
    if not o.name.startswith('GEO_F2Wall_'):continue
    vs=[v.co for v in o.data.vertices];lo=[min(v[i] for v in vs) for i in range(3)];hi=[max(v[i] for v in vs) for i in range(3)]
    if abs(lo[2]-Z2)>.01:continue
    axis=0 if hi[0]-lo[0]>hi[1]-lo[1] else 1
    dim=[hi[i]-lo[i]+(.025 if i!=axis and i<2 else 0) for i in range(3)];dim[2]=.18
    trim=box(o.name.replace('Wall','Skirting'),[(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,Z2+.09],dim,'Trim',G2)
    trim['collision_owner']=o.name.replace('GEO_','COL_')
for name,ax,f,c,w,a,b in F2doors:
    for side in [-1,1]:
        p=(c+side*(w/2+.035),f,Z2+1.15) if ax=='H' else (f,c+side*(w/2+.035),Z2+1.15)
        box('GEO_F2DoorFrame_'+name+str(side),p,(.07,.24,2.3) if ax=='H' else (.24,.07,2.3),'Trim',G2)
    box('GEO_F2DoorFrame_'+name+'_Top',(c,f,Z2+2.33) if ax=='H' else (f,c,Z2+2.33),(w+.14,.24,.06) if ax=='H' else (.24,w+.14,.06),'Trim',G2)
for i,x in enumerate([-6.7,-3.3,5.5,10.5]):
    box('GEO_F2HallPictureFrame_%02d'%i,(x,8.13,Z2+1.72),(.72,.10,.90),'Trim',G2)
    box('GEO_F2HallPicture_%02d'%i,(x,8.19,Z2+1.72),(.60,.012,.77),'FadedPhoto',G2)
    box('GEO_F2HallSconce_%02d'%i,(x,8.19,Z2+2.33),(.13,.23,.21),'Brass',G2)
furn('HallConsole',(5.7,8.35),(1.55,.40,.78))
box('GEO_F2HallRunner',(-2,9.3,Z2+.008),(10,1.3,.014),'Carpet',G2)
for i in range(5):box('GEO_F2GuestBook_%02d'%i,(-2.4+i*.16,15.7,Z2+.9),(.11,.29,.2),['Paper','Fabric','Furniture'][i%3],G2)
furn('MasterTrunk',(-15.8,16.4),(1.2,.65,.58),'Leather')
box('GEO_F2MasterThrow',(-14,13.2,Z2+.64),(1.75,1.2,.045),'Carpet',G2)
for n,p,d in [('South',(1,0,3.48),(7.6,.18,.96)),('West',(-2.8,4,3.48),(.18,8,.96)),('East',(4.8,4,3.48),(.18,8,.96))]:
    box('GEO_StairLobbyBand_'+n,p,d,'Trim',ST,SC)

# Four service routes only. Their footprint is a union of rectangles, so bends have no internal caps.
def duct(name,path,z):
    half=.55;t=.08;h=1.15;rects=[]
    for a,b in zip(path,path[1:]):rects.append((min(a[0],b[0])-half,min(a[1],b[1])-half,max(a[0],b[0])+half,max(a[1],b[1])+half))
    xs=sorted(set(v for r in rects for v in (r[0],r[2])));ys=sorted(set(v for r in rects for v in (r[1],r[3])));edges={};count=0
    for xa,xb in zip(xs,xs[1:]):
        for ya,yb in zip(ys,ys[1:]):
            if not any(a<=(xa+xb)/2<=c and b<=(ya+yb)/2<=d for a,b,c,d in rects):continue
            count+=1;box('GEO_Duct_'+name+'_Floor%02d'%count,((xa+xb)/2,(ya+yb)/2,z-.06),(xb-xa,yb-ya,.12),'DuctMetal',DG,DC)
            box('GEO_Duct_'+name+'_Roof%02d'%count,((xa+xb)/2,(ya+yb)/2,z+h+.04),(xb-xa,yb-ya,.08),'DuctMetal',DG,DC)
            for a,b in [((xa,ya),(xb,ya)),((xb,ya),(xb,yb)),((xb,yb),(xa,yb)),((xa,yb),(xa,ya))]:key=tuple(sorted([a,b]));edges[key]=edges.get(key,0)+1
    for i,((a,b),num) in enumerate(edges.items()):
        if num!=1:continue
        mid=((a[0]+b[0])/2,(a[1]+b[1])/2)
        # An end face is open only at a designated terminal; bends remain enclosed.
        terminal=False
        for end,other in [(path[0],path[1]),(path[-1],path[-2])]:
            dx=end[0]-other[0];dy=end[1]-other[1]
            if dx and a[0]==b[0] and abs(a[0]-(end[0]+math.copysign(half,dx)))<1e-5 and abs(mid[1]-end[1])<=half:terminal=True
            if dy and a[1]==b[1] and abs(a[1]-(end[1]+math.copysign(half,dy)))<1e-5 and abs(mid[0]-end[0])<=half:terminal=True
        if terminal:continue
        dims=(abs(a[0]-b[0])+t,t,h) if a[1]==b[1] else (t,abs(a[1]-b[1])+t,h)
        # Wall thickness is outside the 1.10 m floor footprint.
        x,y=mid;eps=.02
        inside=lambda px,py:any(r[0]<px<r[2] and r[1]<py<r[3] for r in rects)
        if a[1]==b[1]:y+=-.04 if inside(x,y+eps) else .04
        else:x+=-.04 if inside(x+eps,y) else .04
        box('GEO_Duct_'+name+'_Wall%03d'%i,(x,y,z+h/2),dims,'DuctMetal',DG,DC)
    # Inspection markers are guides, not blocking grilles.
    ducts.append({'name':name,'floor_z':z,'path_blender':[[x,y,z] for x,y in path],'clear_width':1.1,'clear_height':1.15,'crouch_only':True})
duct('F1_BathLaundry',[(2.55,24.55),(2.55,27.3),(7,27.3),(7,24.55)],0)
vent('Bath','H',(920-95)/39*K,2.55,0,'Bathroom',[G1,C1]);vent('Laundry','H',(920-95)/39*K,7,0,'Laundry',[G1,C1])
# Keep the bath vanity clear of the new entrance.
for group in [G1,C1]:
    for o in group.objects:
        if 'BathroomVanity' in o.name:o.location.y-=.85
duct('F1_StoreBreaker',[(20,19.7),(22.3,19.7),(22.3,15.95),(17.95,15.95)],0)
vent('Store','V',(1380-710)/39*K,19.7,0,'Storage',[G1,C1]);vent('Breaker','V',(1310-710)/39*K,15.95,0,'BreakerRoom',[G1,C1])
duct('F2_ClosetGuest',[(-9.5,16.55),(-9.5,18.6),(-6.0,18.6),(-6,16.55)],Z2)
vent('Closet2F','H',17.2,-9.5,Z2,'WalkInCloset',[G2,C2]);vent('Guest2F','H',17.2,-6,Z2,'GuestRoom',[G2,C2])
duct('F2_StoreAttic',[(8.8,16.55),(8.8,18.6),(15.6,18.6),(15.6,14),(14.05,14)],Z2)
vent('Store2F','H',17.2,8.8,Z2,'Storage2F',[G2,C2]);vent('Attic2F','V',14.6,14,Z2,'AtticAccess',[G2,C2])

# Actual ceiling hatch and small inspection loft. Ladder needs a climb action in the engine.
for group in [CE2,CC2]:cut_aabb(group,[12.75,11.4,Z2+2.9],[14.05,12.8,Z2+3.4],('GEO_F2Ceiling','COL_F2Ceiling'))
AZ=Z2+3.18
for name,poly in {'A':[(11,10.6),(14.6,10.6),(14.6,11.4),(11,11.4)],'B':[(11,11.4),(12.75,11.4),(12.75,15.2),(11,15.2)],'C':[(14.05,11.4),(14.6,11.4),(14.6,15.2),(14.05,15.2)],'D':[(12.75,12.8),(14.05,12.8),(14.05,15.2),(12.75,15.2)]}.items():slab('GEO_AtticDeck_'+name,poly,AZ,'WoodFloor',ATT,ATC,.10)
for n,p,d in [('N',(12.8,15.2,AZ+.7),(3.6,.12,1.4)),('W',(11,12.9,AZ+.7),(.12,4.6,1.4)),('E',(14.6,12.9,AZ+.7),(.12,4.6,1.4))]:box('GEO_AtticWall_'+n,p,d,'Furniture',ATT,ATC)
box('GEO_AtticRoof',(12.8,12.9,AZ+1.5),(3.8,4.8,.14),'WoodFloor',ATT)
for x in [12.94,13.86]:box('GEO_AtticLadderRail_'+str(x),(x,11.5,Z2+1.75),(.07,.09,3.5),'Metal',G2)
for i in range(11):box('GEO_AtticLadderRung_%02d'%i,(13.4,11.5,Z2+.2+i*.29),(.92,.07,.055),'Metal',G2)
o=bpy.data.objects.new('GIMMICK_AtticHatch_v03',None);I2.objects.link(o);o.location=(13.4,12.1,AZ);o['requires_climb_action']=True
box('GIMMICK_AtticHatchPanel',(14.2,12.1,AZ+.63),(.06,1.4,1.25),'Door',I2)
print('DUCTS_AND_ATTIC',flush=True)

# Wall faces on shared partitions use the material of the room on that side.
bpy.context.view_layer.update()
for group,rooms,z in [(G1,F1,0),(G2,F2,Z2)]:
    for o in group.objects:
        if o.type!='MESH' or not ('Wall_' in o.name or 'F2Wall_' in o.name):continue
        for f in o.data.polygons:
            normal=o.matrix_world.to_3x3()@f.normal
            if abs(normal.z)>.5:continue
            p=o.matrix_world@f.center+normal.normalized()*.05
            room=next((r for r,poly in rooms.items() if pointin((p.x,p.y),poly)),None)
            mat=mats[wallstyle.get(room,'Wall')]
            if mat.name not in o.data.materials:o.data.materials.append(mat)
            f.material_index=o.data.materials.find(mat.name)

# New upstairs and duct previews. Lights remain separate from exported geometry.
pres=cols['06_PRESENTATION_v03']
for name,p in [('Master',(-13,12)),('Guest',(-5,13)),('Child',(3,13)),('Storage',(8.5,13)),('AtticAccess',(12.8,13)),('HallA',(-5,9.3)),('HallB',(4,9.3)),('HallC',(12,9.3)),('Stair',(3.5,3.5))]:
    d=bpy.data.lights.new('PREVIEW_F2Light_'+name+'_v03','AREA');d.energy=80;d.size=2;d.color=(1,.78,.55);o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=(*p,Z2+2.7)
for name,loc,target,ortho in [('Overview',(40,-48,45),(0,12,2),53),('Plan1F',(0,14,65),(0,14,0),49),('Plan2F',(0,11,65),(0,11,Z2),41)]:
    d=bpy.data.cameras.new('VIEW_'+name+'_v03');d.type='ORTHO';d.ortho_scale=ortho;o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=loc;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
for name,loc,target in [('Stair',(0,.45,1.6),(-1.7,4,2.3)),('UpperHall',(12.3,9,5.58),(-7,9.3,5.3)),('Duct',(2.55,26.6,.6),(6.5,27.3,.5))]:
    d=bpy.data.cameras.new('VIEW_'+name+'_v03');d.lens=19;d.clip_start=.03;o=bpy.data.objects.new(d.name,d);pres.objects.link(o);o.location=loc;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
for i,d in enumerate(ducts):
    points=d['path_blender']
    for j,(a,b) in enumerate(zip(points,points[1:])):
        mid=(Vector(a)+Vector(b))/2;dim=(abs(a[0]-b[0])+.10,abs(a[1]-b[1])+.10,.045);o=box('GUIDE_Duct_%d_%d'%(i,j),(mid.x,mid.y,mid.z+1.3),dim,'Glass',GUIDE);o['floor_z']=d['floor_z']
    for j,pt in enumerate(points):
        if j==0 or j==len(points)-1:continue
        ld=bpy.data.lights.new('PREVIEW_Duct_%d_%d_v03'%(i,j),'POINT');ld.energy=8;ld.color=(.60,.74,.70);lo=bpy.data.objects.new(ld.name,ld);pres.objects.link(lo);lo.location=(pt[0],pt[1],pt[2]+.65)
for room,poly in F2.items():
    x=sum(a for a,b in poly)/len(poly);y=sum(b for a,b in poly)/len(poly)
    cu=bpy.data.curves.new('LABEL_'+room,'FONT');cu.body=room;cu.align_x='CENTER';cu.size=.30;o=bpy.data.objects.new('LABEL_'+room+'_v03',cu);GUIDE.objects.link(o);o.location=(x,y,Z2+3.25);cu.materials.append(mats['Paper']);o['floor_z']=Z2
guide_mat=bpy.data.materials.new('MAT_RouteGuide_v03');guide_mat.use_nodes=True
bs=guide_mat.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=(.02,.65,.8,1);bs.inputs['Emission Color'].default_value=(.01,.5,.8,1);bs.inputs['Emission Strength'].default_value=2
label_mat=guide_mat.copy();label_mat.name='MAT_Label_v03';bs=label_mat.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=(.85,.78,.6,1);bs.inputs['Emission Color'].default_value=(.85,.78,.6,1)
for o in GUIDE.objects:
    if o.type in ['MESH','FONT']:o.data.materials.clear();o.data.materials.append(label_mat if o.type=='FONT' else guide_mat)

def export_obj(file,objects,local=False):
    lines=['# v03, metres, right handed Y-up.','mtllib '+('../mansion_v03.mtl' if local else 'mansion_v03.mtl')];idx=1;nt=0
    for o in objects:
        if o.type!='MESH':continue
        me=o.data;me.calc_loop_triangles();uvl=me.uv_layers.active;nm=o.matrix_world.to_3x3().inverted().transposed();last=None;lines.append('o '+o.name)
        for tri in me.loop_triangles:
            mat=me.materials[tri.material_index] if me.materials else mats['Metal']
            if mat!=last:lines.append('usemtl '+mat.name);last=mat
            inds=[]
            for li in tri.loops:
                v=o.matrix_world@me.vertices[me.loops[li].vertex_index].co
                if local:v-=o.location
                n=(nm@tri.normal).normalized();t=uvl.data[li].uv if uvl else (0,0)
                lines+=['v %.6f %.6f %.6f'%(v.x,v.z,-v.y),'vt %.6f %.6f'%(t[0],t[1]),'vn %.6f %.6f %.6f'%(n.x,n.z,-n.y)];inds.append('%d/%d/%d'%(idx,idx,idx));idx+=1
            lines.append('f '+' '.join(inds));nt+=1
    (P/file).write_text('\n'.join(lines)+'\n',encoding='utf8');return nt
bpy.context.view_layer.update()
visible=list(G1.objects)+list(D1.objects)+list(G2.objects)+list(ST.objects)+list(DG.objects)
interactive=[o for c in [I1,I2] for o in c.objects if o.type=='MESH']
static=visible+[o for o in interactive if 'Door_' not in o.name and 'F2Door_' not in o.name]
collision=list(C1.objects)+list(C2.objects)+list(SC.objects)+list(DC.objects)
nav=collision+list(CC1.objects)+list(CC2.objects)
stats={}
for file,objects in [('mansion_render_v03.obj',visible+interactive),('mansion_static_v03.obj',static),('mansion_collision_v03.obj',collision),('nav_input_v03.obj',nav),('mansion_ceiling_v03.obj',list(CE1.objects)+list(CE2.objects)),('mansion_ceiling_collision_v03.obj',list(CC1.objects)+list(CC2.objects)),('attic_v03.obj',list(ATT.objects)),('attic_collision_v03.obj',list(ATC.objects))]:stats[file]=export_obj(file,objects)
for d in meta['doors']:
    d['name']=d['name'].replace('_002','_v03');d['clear_width_m']*=K
    for k in ['center_blender','hinge_blender']:
        if k in d:d[k][0]*=K;d[k][1]*=K
    d['hinge_engine']=[d['hinge_blender'][0],d['hinge_blender'][2],d['hinge_blender'][1]]
for d in meta['doors']+newdoors:
    d['asset']='doors/'+d['name']+'.obj';export_obj(d['asset'],[bpy.data.objects[d['name']]],True)
    d['collider']=re.sub(r'^GIMMICK_','COL_',d['name']);d['collider_asset']='doors/'+d['collider']+'.obj';export_obj(d['collider_asset'],[bpy.data.objects[d['collider']]],True)
for h in meta['hiding_places']:
    h['name']=h['name'].replace('_002','_v03')
    for k in ['position_blender','approach_blender']:
        h[k][0]*=K;h[k][1]*=K
used={m for o in s.objects if o.type=='MESH' for m in o.data.materials if m}
mtl=[]
for m in used:
    images=[nd.image for nd in m.node_tree.nodes if nd.type=='TEX_IMAGE' and nd.image] if m.use_nodes else []
    texture='textures/'+images[0].filepath.replace('\\','/').rsplit('/',1)[-1] if images else 'textures/T_Trim_002.png'
    mtl+=['newmtl '+m.name,'Kd 1 1 1','Ka 0.05 0.05 0.05','Ks 0.02 0.02 0.02','Ns 4','illum 2','map_Kd '+texture,'']
(P/'mansion_v03.mtl').write_text('\n'.join(mtl),encoding='utf8')
meta.update({'revision':'v03','source_revision':'002','horizontal_layout_scale':K,'metres_per_pixel':K/39,'wall_thickness_m':.216,'rooms_world_1F':F1,'rooms_world_2F':F2,'second_floor_z':Z2,'doors':meta['doors']+newdoors,'ducts':ducts,'duct_entries':ports,'triangles':stats,'attic_hatch':{'bottom':[13.4,12.1,Z2],'top':[13.4,12.1,AZ],'requires_engine_climb_action':True},'stairs':{'riser':.18,'lower_tread':.275,'upper_tread':.33,'width':1.6,'rise':Z2,'mid_landing_z':2.16,'mid_landing_headroom':1.98,'collision':'two smooth ramps plus landings'},'navigation':{'standing':{'radius':.35,'height':1.8,'cell_size':.1,'cell_height':.05},'crouching':{'radius':.28,'height':.95,'cell_size':.05,'cell_height':.05}},'room_materials':{'walls':wallstyle,'floors':floorstyle}})
for passage in meta['open_passages']:passage['clear_width_m']*=K
for o in I2.objects:
    if o.name.startswith('HIDE_'):meta['hiding_places'].append({'name':o.name,'type':'hide_interaction_marker','position_blender':list(o.location),'approach_blender':list(o['approach_blender_m'])})
meta.update({'source_image':'reference_v03.png','collision_pairs':'collider_pairs_v03.json','object_history':'object_history_v03.json','added_objects':len([o for o in s.objects if o.name not in renames.values()]),'texture_style':'Packed diffuse PNGs; 10 new room-specific 256px material families, aged source wood/paper/fabric retained.','recast_recommended':meta['navigation'],'limitations':['Door opening, hide actions, posture switching and attic ladder climbing need engine logic.','Static navigation input excludes dynamic door panels.','Attic loft is a separate optional mesh; its hatch is a climb connection, not a walkable staircase.','No exterior roof or game lightmap is included. Preview lights are Blender-only.']})
all_render=[o for o in s.objects if o.type=='MESH' and o.name.startswith(('GEO_','GIMMICK_'))]
pairs=[]
for o in all_render:
    candidate=o.get('collision_owner',re.sub(r'^(GEO|GIMMICK)_','COL_',o.name))
    candidates=[candidate] if candidate in bpy.data.objects else []
    if not candidates:
        for key in ['MasterBed','GuestBed','ChildBed']:
            if 'F2_'+key in o.name:candidates=['COL_F2_'+key+'_Frame_v03']
    pairs.append({'render':o.name,'colliders':candidates,'detail_without_dedicated_collision':not bool(candidates)})
(P/'collider_pairs_v03.json').write_text(json.dumps(pairs,indent=2),encoding='utf8')
bounds=[]
for o in [ob for ob in s.objects if ob.type=='MESH' and ob.name.startswith('COL_')]:
    vv=[o.matrix_world@Vector(v) for v in o.bound_box];bounds.append({'name':o.name,'min':[min(v[i] for v in vv) for i in range(3)],'max':[max(v[i] for v in vv) for i in range(3)]})
(P/'collision_bounds_v03.json').write_text(json.dumps(bounds,indent=2),encoding='utf8')
(P/'stage_manifest_v03.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False),encoding='utf8')
(P/'object_history_v03.json').write_text(json.dumps(renames,indent=2),encoding='utf8')
for c in [C1,C2,SC,DC,CC1,CC2,CE1,CE2,ATC,cols['09_DoorCOL_v03']]:c.hide_viewport=True;c.hide_render=True
for o in s.objects:
    if o.name.startswith('COL_'):o.hide_render=True
GUIDE.hide_render=True;cols['05_GUIDES_v03'].hide_render=True
s.camera=bpy.data.objects['VIEW_Overview_v03'];s.render.engine='CYCLES';s.cycles.samples=24;s.cycles.use_denoising=True;s.render.resolution_x=1600;s.render.resolution_y=1100;s.render.resolution_percentage=100
for screen in bpy.data.screens:
    for a in screen.areas:
        if a.type=='VIEW_3D':
            sp=a.spaces.active;sp.use_local_camera=False;sp.camera=s.camera;sp.lock_camera=False;sp.clip_end=500
            sp.region_3d.view_location=(0,12,2);sp.region_3d.view_distance=55
            sp.region_3d.view_rotation=s.camera.rotation_euler.to_quaternion();sp.region_3d.view_perspective='PERSP'
            sp.region_3d.view_camera_zoom=0;sp.region_3d.view_camera_offset=(0,0);sp.region_3d.update()
            sp.overlay.show_overlays=False;sp.shading.type='MATERIAL'
bpy.ops.wm.save_as_mainfile(filepath=str(P/'mansion_horror_v03.blend'))
print('V03_SAVED',json.dumps(stats),flush=True)
