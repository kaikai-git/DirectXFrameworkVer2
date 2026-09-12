"""Reproducible Blender 4.5 blockout; coordinates traced from supplied plan.
Run inside Blender. Stages: build(), texture(), present(), export().
"""
import bpy, math, json, os
import numpy as np
from pathlib import Path
from mathutils import Vector
from mathutils.geometry import tessellate_polygon

OUT = Path(__file__).resolve().parent
S = 39.0
WALL = .18
HEIGHT = 3.0
ROOMS = {
 'EntranceHall': [(530,715),(925,715),(925,920),(530,920)],
 'LongHall': [(475,615),(750,615),(750,555),(1080,555),(1080,575),(1170,575),(1170,715),(475,715)],
 'Living': [(55,478),(475,478),(475,745),(235,745),(235,715),(55,715)],
 'Study': [(145,312),(310,312),(310,270),(385,270),(385,340),(420,340),(420,478),(145,478)],
 'WestPassage': [(420,270),(475,270),(475,478),(420,478)],
 'Dining': [(475,335),(750,335),(750,615),(475,615)],
 'Kitchen': [(750,335),(1080,335),(1080,555),(750,555)],
 'NorthHall': [(475,270),(1145,270),(1145,335),(475,335)],
 'Bedroom': [(270,175),(365,175),(365,60),(575,60),(575,105),(640,105),(640,170),(550,170),(550,270),(270,270)],
 'BedroomCloset': [(550,170),(640,170),(640,270),(550,270)],
 'Bathroom': [(640,95),(825,95),(825,270),(640,270)],
 'Laundry': [(825,95),(965,95),(965,115),(1005,115),(1005,65),(1040,65),(1040,115),(1050,115),(1050,270),(825,270)],
 'BackEntrance': [(1050,115),(1195,115),(1195,225),(1145,225),(1145,270),(1050,270)],
 'Storage': [(1145,225),(1380,225),(1380,375),(1145,375)],
 'EastPassage': [(1080,335),(1145,335),(1145,525),(1170,525),(1170,575),(1080,575)],
 'BreakerRoom': [(1145,375),(1310,375),(1310,525),(1145,525)],
 'Toilet': [(1170,525),(1305,525),(1305,715),(1170,715)],
 'ToiletCloset': [(1305,525),(1380,525),(1380,715),(1305,715)],
}
# axis, constant pixel coordinate, centre pixel, aperture pixels, connected rooms, swing sign
DOORS = [
 ('Front','H',920,710,60,'Exterior','EntranceHall',-1),
 ('EntryHall','H',715,710,64,'EntranceHall','LongHall',1),
 ('LivingHall','V',475,640,54,'Living','LongHall',-1),
 ('LivingWest','H',478,447.5,43,'Living','WestPassage',1),
 ('StudyWest','V',420,440,44,'Study','WestPassage',-1),
 ('WestNorth','V',475,305,48,'WestPassage','NorthHall',-1),
 ('StudyBedroom','H',270,345,42,'Study','Bedroom',1),
 ('DiningSouth','H',615,675,52,'Dining','LongHall',-1),
 ('DiningNorthWest','H',335,540,46,'Dining','NorthHall',1),
 ('DiningNorthEast','H',335,690,46,'Dining','NorthHall',1),
 ('KitchenNorth','H',335,795,46,'Kitchen','NorthHall',1),
 ('KitchenEast','V',1080,370,46,'Kitchen','EastPassage',-1),
 ('ServiceHall','H',575,1125,48,'EastPassage','LongHall',-1),
 ('StorageWest','V',1145,307,48,'Storage','NorthHall',1),
 ('BreakerWest','V',1145,462,44,'BreakerRoom','EastPassage',1),
 ('ToiletWest','V',1170,605,46,'Toilet','LongHall',1),
 ('ToiletCloset','V',1305,612,44,'Toilet','ToiletCloset',1),
 ('BedroomHall','H',270,526,44,'Bedroom','NorthHall',-1),
 ('BedroomCloset','V',550,215,42,'Bedroom','BedroomCloset',1),
 ('BathroomHall','H',270,783,44,'Bathroom','NorthHall',-1),
 ('LaundryHall','H',270,870,44,'Laundry','NorthHall',-1),
 ('LaundryBack','V',1050,240,42,'Laundry','BackEntrance',-1),
 ('BackNorth','H',270,1100,72,'NorthHall','BackEntrance',-1),
 ('Rear','V',1195,173,48,'BackEntrance','Exterior',-1),
]
OPEN_PASSAGES={'EntryHall','LivingWest','WestNorth','BackNorth'}
WINDOWS = [('H',60,473,60),('V',270,226,40),('H',95,732,45),('H',95,885,52),
 ('V',145,391,48),('H',312,205,45),('V',55,588,60),('H',715,140,90),
 ('H',745,330,65),('H',715,1065,50),('H',715,1245,50),('V',1380,577,48)]
MATERIALS = {
 'Wall':((.38,.36,.26),'wall'), 'WoodFloor':((.26,.16,.085),'plank'),
 'Tile':((.38,.41,.36),'tile'), 'Stone':((.39,.35,.27),'stone'),
 'Door':((.23,.12,.054),'wood'), 'Furniture':((.16,.09,.047),'wood'),
 'Trim':((.095,.075,.05),'wood'), 'Carpet':((.28,.045,.035),'rug'),
 'Metal':((.15,.18,.17),'metal'), 'Brass':((.48,.32,.09),'metal'),
 'Ceramic':((.72,.73,.65),'stone'), 'Fabric':((.27,.29,.27),'fabric'),
 'Glass':((.14,.36,.42),'glass'), 'Grass':((.07,.11,.065),'grass'),
 'Paper':((.72,.62,.40),'paper'), 'Red':((.42,.04,.025),'metal'),
}
cols={}; mats={}; doors_meta=[]; hide_meta=[]
def xy(p): return ((p[0]-710)/S,(920-p[1])/S)
def collection(name):
    c=bpy.data.collections.new(name); bpy.context.scene.collection.children.link(c); cols[name]=c; return c
def link(o,c):
    for old in list(o.users_collection): old.objects.unlink(o)
    cols[c].objects.link(o)
def uv_mesh(o,scale=1.5):
    uv=o.data.uv_layers.new(name='UVMap') if not o.data.uv_layers else o.data.uv_layers[0]
    for p in o.data.polygons:
        ax=max(range(3),key=lambda i:abs(p.normal[i])); axes=[i for i in range(3) if i!=ax]
        for li in p.loop_indices:
            v=o.matrix_world @ o.data.vertices[o.data.loops[li].vertex_index].co
            uv.data[li].uv=(v[axes[0]]/scale,v[axes[1]]/scale)
def cube(name,loc,size,mat='Furniture',col='01_GEO',collision=False):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc); o=bpy.context.object; o.name=name
    o.scale=size; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    link(o,col); o.data.materials.append(mats[mat]); uv_mesh(o)
    if collision: proxy(o)
    return o
def proxy(o):
    q=o.copy(); q.data=o.data.copy(); q.name='COL_'+o.name.split('_',1)[-1]
    cols['02_COL'].objects.link(q); q.hide_render=True; q.display_type='WIRE'; q['navmesh_source']=True
    return q
def box(name,p,size,z=0,mat='Furniture',collision=True,col='01_GEO'):
    x,y=xy(p); return cube(name,(x,y,z+size[2]/2),size,mat,col,collision)
def prism(name,poly,mat,z=-.18,depth=.18,col='01_GEO',collision=True):
    vv=[Vector((*xy(p),z)) for p in poly]; n=len(vv)
    # Blender XY polygon needs CCW for the upper surface.
    if sum(vv[i].x*vv[(i+1)%n].y-vv[(i+1)%n].x*vv[i].y for i in range(n))<0: vv.reverse()
    verts=[tuple(v) for v in vv]+[(v.x,v.y,z+depth) for v in vv]
    tris=tessellate_polygon([vv]); faces=[]
    for tr in tris:
        ids=[t if isinstance(t,int) else next(i for i,v in enumerate(vv) if (v-t).length<1e-6) for t in tr]
        faces.append(tuple(reversed(ids))); faces.append(tuple(i+n for i in ids))
    faces += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    me=bpy.data.meshes.new(name); me.from_pydata(verts,[],faces); me.update()
    o=bpy.data.objects.new(name,me); cols[col].objects.link(o); me.materials.append(mats[mat]); uv_mesh(o)
    if collision: proxy(o)
    return o
def cyl(name,p,r,depth,z,mat='Brass',vertices=16):
    x,y=xy(p); bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=r,depth=depth,location=(x,y,z+depth/2))
    o=bpy.context.object; o.name=name; link(o,'01_GEO'); o.data.materials.append(mats[mat]); uv_mesh(o); return o
def furniture(name,p,w,d,h,mat='Furniture',z=0): return box('GEO_'+name,p,(w,d,h),z,mat)
def chair(name,p,rot=0):
    x,y=xy(p); root=box('GEO_'+name+'_Seat',p,(.48,.48,.12),.44,'Furniture',False)
    # Compact solid obstacle prevents navmesh from threading through legs.
    box('COL_'+name,p,(.52,.52,.95),0,'Furniture',False,'02_COL')
    def part(suffix,dx,dy,z,sz):
        a=math.radians(rot); xx=dx*math.cos(a)-dy*math.sin(a); yy=dx*math.sin(a)+dy*math.cos(a)
        q=cube('GEO_'+name+suffix,(x+xx,y+yy,z),sz,'Furniture'); q.rotation_euler.z=a
    part('_Back',0,.22,.88,(.48,.08,.68))
    for dx in [-.18,.18]:
        for dy in [-.18,.18]: part('_Leg',dx,dy,.23,(.07,.07,.46))
def table(name,p,w,d):
    box('GEO_'+name+'_Top',p,(w,d,.15),.77,'Furniture',False)
    box('COL_'+name,p,(w,d,.92),0,'Furniture',False,'02_COL')
    x,y=xy(p)
    for dx in [-w/2+.12,w/2-.12]:
        for dy in [-d/2+.12,d/2-.12]: cube('GEO_'+name+'_Leg',(x+dx,y+dy,.385),(.13,.13,.77),'Furniture')
def cabinet(name,p,w,d,h=1.8,mat='Furniture'):
    o=furniture(name,p,w,d,h,mat)
    x,y=xy(p)
    for z in [.35,.85,1.35]:
        if z<h: cube('GEO_'+name+'_Rail',(x,y-d/2-.015,z),(w-.07,.035,.035),'Brass')
    return o
def hide(name,p,approach,kind):
    x,y=xy(p); o=bpy.data.objects.new('HIDE_'+name,None); cols['04_HIDE'].objects.link(o)
    o.location=(x,y,.05); o.empty_display_type='CUBE'; o.empty_display_size=.35
    o['type']=kind; o['interaction_only']=True; o['approach_blender_m']=list(xy(approach))+[0]
    hide_meta.append({'name':o.name,'type':kind,'position_blender':list(o.location),'approach_blender':list(xy(approach))+[0]})

def build():
    global cols,mats,doors_meta,hide_meta
    # Preserve the user's existing scene; construct a separate scene.
    if bpy.data.scenes.get('Mansion_Test'):
        raise RuntimeError('Mansion_Test already exists. Run regeneration in a new Blender file to preserve the current stage.')
    scene=bpy.data.scenes.new('Mansion_Test'); bpy.context.window.scene=scene
    scene.unit_settings.system='METRIC'; scene.unit_settings.scale_length=1
    for c in ['01_GEO','02_COL','03_GIMMICK','04_HIDE','05_GUIDES','06_PRESENTATION']: collection(c)
    for name,(color,kind) in MATERIALS.items():
        m=bpy.data.materials.new('MAT_'+name); m.diffuse_color=(*color,1); m.use_nodes=True
        m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*color,1)
        m.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.85; mats[name]=m
    tiled={'Kitchen','Bathroom','Laundry','Toilet','ToiletCloset','BreakerRoom'}
    for name,poly in ROOMS.items():
        prism('GEO_Floor_'+name,poly,'Tile' if name in tiled else ('Stone' if name=='EntranceHall' else 'WoodFloor'))
    # Exterior access strips are coplanar with the interior. No duplicate floor under house.
    for name,poly in {
      'FrontPath':[(680,920),(740,920),(740,1010),(680,1010)],
      'GardenSouth':[(20,950),(530,950),(530,1010),(20,1010)],
      'FrontToGarden':[(530,950),(680,950),(680,1010),(530,1010)],
      'GardenWest':[(0,30),(55,30),(55,950),(0,950)],
      'GardenCorner':[(0,950),(20,950),(20,1010),(0,1010)],
      'GardenNorth':[(55,0),(1400,0),(1400,45),(55,45)],
      'GardenNW':[(0,0),(55,0),(55,30),(0,30)],
      'RearGarden':[(1195,115),(1400,115),(1400,225),(1195,225)],
      'RearLink':[(1320,45),(1400,45),(1400,115),(1320,115)],
    }.items(): prism('GEO_Exterior_'+name,poly,'Stone')
    # Union collinear boundaries; shared partitions generated exactly once.
    lines={}
    for room,poly in ROOMS.items():
        for a,b in zip(poly,poly[1:]+poly[:1]):
            axis='H' if a[1]==b[1] else 'V'; fixed=a[1] if axis=='H' else a[0]
            lo,hi=sorted([a[0],b[0]] if axis=='H' else [a[1],b[1]])
            lines.setdefault((axis,fixed),[]).append((lo,hi))
    cuts={}
    for name,ax,f,c,w,r1,r2,swing in DOORS: cuts.setdefault((ax,f),[]).append((c-w/2,c+w/2,'door'))
    for ax,f,c,w in WINDOWS: cuts.setdefault((ax,f),[]).append((c-w/2,c+w/2,'window'))
    wall_i=0
    for (axis,fixed),spans in lines.items():
        cc=cuts.get((axis,fixed),[]); pts=sorted(set([x for span in spans for x in span]+[x for lo,hi,k in cc for x in (lo,hi)]))
        for lo,hi in zip(pts,pts[1:]):
            mid=(lo+hi)/2
            if not any(a<=mid<=b for a,b in spans): continue
            kind=next((k for a,b,k in cc if a<=mid<=b),None)
            p=(mid,fixed) if axis=='H' else (fixed,mid)
            length=(hi-lo)/S; sz=(length,WALL) if axis=='H' else (WALL,length)
            wall_i+=1
            levels=[(0,HEIGHT)] if kind is None else ([(2.3,HEIGHT-2.3)] if kind=='door' else [(0,1.1),(2.2,.8)])
            for z,h in levels: box('GEO_Wall_%03d'%wall_i,p,(*sz,h),z,'Wall',True)
            if kind is None:
                box('GEO_Wainscot_%03d'%wall_i,p,(sz[0]+.014,sz[1]+.014,.75),0,'Trim',False)
                box('GEO_Cornice_%03d'%wall_i,p,(sz[0]+.06,sz[1]+.06,.10),2.90,'Trim',False)
            if kind=='window':
                box('GEO_Window_%03d'%wall_i,p,(*sz,1.1),1.1,'Glass',True)
                box('GEO_WindowSill_%03d'%wall_i,p,(sz[0]+.12,sz[1]+.12,.09),1.06,'Trim',False)
    # Thresholds have zero step. Door jambs stay outside specified clear apertures.
    for name,ax,f,c,w,r1,r2,sgn in DOORS:
        width=w/S; p=(c,f) if ax=='H' else (f,c); x,y=xy(p)
        for end in [-1,1]:
            q=(c+end*(w/2+1.4),f) if ax=='H' else (f,c+end*(w/2+1.4))
            box('GEO_DoorFrame_'+name,q,(.07,.25,2.3) if ax=='H' else (.25,.07,2.3),0,'Door',False)
        box('GEO_DoorFrameTop_'+name,p,(width+.14,.25,.09) if ax=='H' else (.25,width+.14,.09),2.3,'Door',False)
        if name in OPEN_PASSAGES: continue
        # Hinge on first end; panel swings perpendicular into the selected room.
        hinge=xy((c-w/2,f) if ax=='H' else (f,c-w/2))
        if ax=='H': loc=(hinge[0],hinge[1]-sgn*width/2,1.125); size=(.065,width,2.25)
        else: loc=(hinge[0]+sgn*width/2,hinge[1],1.125); size=(width,.065,2.25)
        o=cube('GIMMICK_Door_'+name,loc,size,'Door','03_GIMMICK')
        # Move mesh origin to hinge without moving geometry.
        delta=Vector(loc)-Vector((*hinge,0));
        for v in o.data.vertices: v.co+=delta
        o.location=(*hinge,0); o['state']='open'; o['clear_width_m']=width; o['hinge_axis']='Z'; o['room_a']=r1; o['room_b']=r2
        doors_meta.append({'name':o.name,'room_a':r1,'room_b':r2,'clear_width_m':width,'clear_height_m':2.3,'center_blender':list(xy(p))+[0],'hinge_blender':list(o.location),'default_state':'open','axis':ax})
    # Main furniture follows the reference silhouettes and positions.
    box('GEO_Rug_Living',(270,610),(4.2,3.0,.012),.002,'Carpet',False)
    table('LivingCoffeeTable',(270,610),2.15,1.35)
    furniture('Sofa_North',(280,551),2.4,.8,.85,'Fabric'); furniture('Sofa_East',(365,660),.9,1.7,.9,'Fabric')
    furniture('Piano',(112,606),1.15,2.0,1.2,'Trim'); box('GEO_PianoKeys',(138,606),(.16,1.8,.04),.8,'Ceramic',False)
    cabinet('Fireplace',(109,509),1.7,.55,1.9,'Stone'); cabinet('LivingBookcase',(320,491),3,.5,1.8)
    hide('Living_Fireplace',(79,536),(152,546),'behind_fireplace')
    cabinet('StudyBooks',(171,393),.55,3,2.25); table('StudyDesk',(288,354),1.8,.75)
    chair('StudyChair',(288,389)); cabinet('StudyLowShelf',(359,449),1.2,.5,1.1)
    hide('Study_Bookcase',(193,439),(225,436),'behind_bookcase')
    box('GEO_Rug_Dining',(617,493),(3.4,4.4,.012),.002,'Carpet',False)
    table('DiningTable',(617,493),1.55,3.0)
    for i,py in enumerate([455,493,531]): chair('Dining_W'+str(i),(574,py),90); chair('Dining_E'+str(i),(660,py),-90)
    chair('Dining_N',(617,418),180); chair('Dining_S',(617,568))
    cabinet('DiningSideboard',(609,352),2.3,.55,1.1)
    o=box('GIMMICK_Clock',(724,522),(.48,.45,2.2),0,'Furniture',True,'03_GIMMICK'); o['requires_power']=True
    # Clock face lies on top for readable plan; front face also represented.
    cyl('GEO_ClockFace',(724,522),.20,.025,2.21,'Paper',32)
    cabinet('KitchenCounterNorth',(925,355),5.0,.72,.9); cabinet('KitchenCounterEast',(1060,443),.65,3.6,.9)
    table('KitchenIsland',(920,464),3.0,1.3)
    for i,px in enumerate([883,920,957]): chair('KitchenIsland_'+str(i),(px,506),0)
    box('GEO_KitchenSink',(890,355),(.9,.52,.09),.91,'Metal',False)
    for px in [952,974]:
        for py in [350,364]: cyl('GEO_StoveRing',(px,py),.17,.025,.92,'Trim')
    cabinet('KitchenHideCupboard',(1024,531),1.25,.55,2.2); hide('Kitchen_Cupboard',(1024,531),(975,530),'cupboard')
    box('GEO_Rug_Bedroom',(469,165),(3.0,3.8,.012),.002,'Carpet',False)
    furniture('BedFrame',(469,147),1.65,2.3,.42); box('GEO_Mattress',(469,147),(1.56,2.16,.22),.42,'Fabric',False)
    box('GEO_BedHeadboard',(469,99),(1.8,.12,1.2),0,'Furniture',False)
    box('GEO_Pillow',(469,119),(1.15,.45,.15),.64,'Ceramic',False)
    cabinet('BedroomDresser',(290,221),.6,1.65,1.2); chair('BedroomArmchair',(347,225),40)
    cabinet('ClosetShelves',(615,192),.6,.7,2.3); hide('Bedroom_Closet',(595,229),(574,232),'walk_in_closet')
    # Bath tub with an actual recessed centre represented by four simple sides.
    furniture('BathBase',(673,161),.76,1.95,.15,'Ceramic')
    for px in [659,687]: box('GEO_BathRim',(px,161),(.13,1.95,.48),.15,'Ceramic',False)
    for py in [126,196]: box('GEO_BathEnd',(673,py),(.76,.13,.48),.15,'Ceramic',False)
    box('COL_BathVolume',(673,161),(.76,1.95,.63),0,'Ceramic',False,'02_COL')
    cabinet('BathroomVanity',(797,148),.6,1.4,.85); cyl('GEO_BathSink',(732,127),.28,.14,.85,'Ceramic')
    furniture('BathroomWC',(685,231),.55,.75,.46,'Ceramic')
    for name,px,py in [('Washer',989,149),('Dryer',1021,232)]:
        furniture(name,(px,py),.7,.75,.9,'Ceramic'); cyl('GEO_'+name+'_Drum',(px,py),.26,.04,.91,'Metal',24)
    cabinet('LaundryCounter',(844,177),.55,2,.9); cabinet('LaundryShelves',(953,248),1.2,.55,1.8)
    for px in [1203,1270,1336]: cabinet('StorageShelf',(px,244),1.4,.55,2.0)
    for i,(px,py) in enumerate([(1205,342),(1240,336),(1314,338)]): furniture('StorageCrate'+str(i),(px,py),.65,.7,.7)
    hide('Storage_Locker',(1352,310),(1310,294),'locker'); cabinet('StorageLocker',(1352,310),.65,.75,2.0,'Metal')
    o=box('GIMMICK_Breaker',(1278,443),(.28,1.3,1.5),.4,'Metal',True,'03_GIMMICK'); o['interaction']='restore_power'
    for py in [424,435,446,457]: box('GEO_BreakerSwitch',(1270,py),(.12,.12,.12),1.2,'Red',False)
    furniture('ToiletWC',(1258,665),.6,.85,.46,'Ceramic'); furniture('ToiletSink',(1249,548),.72,.48,.82,'Ceramic')
    cabinet('ToiletClosetShelf',(1358,560),.5,.9,2.15); hide('Toilet_Closet',(1346,660),(1328,643),'walk_in_closet')
    cabinet('EntranceConsole',(569,884),1.7,.5,.9)
    box('GEO_EntranceRug',(710,818),(3.4,3.4,.012),.002,'Carpet',False)
    box('GEO_LongHallRunner',(825,670),(16.0,1.42,.012),.002,'Carpet',False)
    # Stair shape from reference is a blocked visual prop; upper floor intentionally absent.
    for i in range(9): box('GEO_EntranceStair_'+str(i),(888,886-i*16),(.95,.41,.18*(i+1)),0,'WoodFloor',False)
    box('COL_EntranceStairs',(888,822),(.95,3.69,2.2),0,'WoodFloor',False,'02_COL')
    # Low cost tableware and books, purely visual.
    for px in [600,634]:
        for py in [451,480,509,538]: cyl('GEO_DiningPlate',(px,py),.16,.025,.93,'Ceramic',20)
    for i in range(7): box('GEO_StudyBook_'+str(i),(254+i*8,348),(.13,.27,.06),.93,'Paper',False)
    for name,p in [('Spawn',(710,895)),('Patrol_Hall',(800,684)),('Patrol_North',(700,303)),('Patrol_Kitchen',(825,457)),('Patrol_Living',(410,570))]:
        o=bpy.data.objects.new('GIMMICK_'+name,None); cols['03_GIMMICK'].objects.link(o); o.location=(*xy(p),0); o.empty_display_type='ARROWS'; o.empty_display_size=.4
    for q in cols['02_COL'].objects: q.hide_render=True; q.display_type='WIRE'; q['navmesh_source']=True
    cols['02_COL'].hide_viewport=True; cols['02_COL'].hide_render=True
    OUT.mkdir(parents=True,exist_ok=True)
    scene['source']='User floorplan; 39 pixels per metre; north=+Y; no upper floor'
    scene['navmesh_agent_radius']=.35; scene['navmesh_cell_size']=.10
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mansion_blockout.blend'))
    print('BLOCKOUT_SAVED',len(scene.objects),'objects',len(DOORS),'doors')

def texture():
    (OUT/'textures').mkdir(exist_ok=True)
    rng=np.random.default_rng(142); n=512; y,x=np.mgrid[0:n,0:n]/n
    for name,(color,kind) in MATERIALS.items():
        noise=rng.random((n,n)); v=.92+.13*noise
        if kind in ('wood','plank'):
            v += .11*np.sin(y*650+np.sin(x*37)*3)+.035*np.sin(y*1800+x*18)
            if kind=='plank':
                seams=(np.mod(y*8,1)<.022) | (np.mod(x*2+np.floor(y*8)%2*.5,1)<.014)
                v[seams]*=.32
        elif kind=='wall':
            v+=.09*np.sin(x*math.pi*16)
            motif=np.sin(x*math.pi*16)**2*np.sin(y*math.pi*16)**2>.78; v[motif]*=.72
            v-=.15*(np.sin(x*14+y*6)*np.sin(y*18)>.4)
        elif kind=='tile':
            seams=(np.mod(x*4,1)<.025)|(np.mod(y*4,1)<.025); v[seams]=.32
            v+=.06*((np.floor(x*4)+np.floor(y*4))%2)
        elif kind=='rug':
            v+=.17*np.cos(x*80)*np.cos(y*80)
            v[(np.mod(x*4,1)<.04)|(np.mod(y*4,1)<.04)]*=1.65
        elif kind=='fabric': v+=.08*(np.sin(x*1500)+np.sin(y*1500))
        elif kind=='stone': v+=.10*np.sin(x*31+np.sin(y*18))*np.cos(y*42)
        elif kind=='grass': v+=.20*np.sin(x*170)*np.cos(y*120)
        rgb=np.clip(v[:,:,None]*np.array(color)[None,None,:],0,1)
        # Values stored as sRGB texture pixels; Blender writes these without relying on procedural nodes.
        rgba=np.ones((n,n,4),dtype=np.float32); rgba[:,:,:3]=rgb
        im=bpy.data.images.new('TEX_'+name,width=n,height=n,alpha=False)
        im.pixels.foreach_set(rgba.ravel()); im.filepath_raw=str(OUT/'textures'/('T_'+name+'.png')); im.file_format='PNG'; im.save()
        m=mats[name]; nodes=m.node_tree.nodes; tex=nodes.new('ShaderNodeTexImage'); tex.image=im; tex.extension='REPEAT'
        m.node_tree.links.new(tex.outputs['Color'],nodes.get('Principled BSDF').inputs['Base Color'])
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mansion_textured.blend'))
    print('TEXTURED',len(MATERIALS),'PNG images')

def present():
    scene=bpy.context.scene
    # Ground for presentation only, deliberately excluded from collision/export.
    cube('PREVIEW_Ground',(-.5,11,-.45),(41,30,.3),'Grass','06_PRESENTATION')
    world=bpy.data.worlds.new('Mansion_PreviewWorld'); scene.world=world; world.use_nodes=True
    world.node_tree.nodes['Background'].inputs[0].default_value=(.16,.20,.23,1); world.node_tree.nodes['Background'].inputs[1].default_value=.65
    for name,loc,power,size in [('Key',(-8,-3,25),4200,18),('Fill',(12,18,20),3200,16)]:
        data=bpy.data.lights.new('PREVIEW_'+name,'AREA'); data.energy=power; data.shape='DISK'; data.size=size
        o=bpy.data.objects.new('PREVIEW_'+name,data); cols['06_PRESENTATION'].objects.link(o); o.location=loc
        o.rotation_euler=(Vector((0,11,0))-o.location).to_track_quat('-Z','Y').to_euler()
    data=bpy.data.lights.new('PREVIEW_Sun','SUN'); data.energy=1.5; data.angle=.2
    o=bpy.data.objects.new('PREVIEW_Sun',data); cols['06_PRESENTATION'].objects.link(o); o.rotation_euler=(.35,-.4,-.3)
    for name,p in [('Entrance',(575,835)),('NorthHall',(685,283)),('Living',(389,507)),('Kitchen',(850,350)),('Dining',(494,390)),('Laundry',(920,120)),('Storage',(1165,253)),('LongHall',(1148,687))]:
        x,y=xy(p); data=bpy.data.lights.new('PREVIEW_Lamp_'+name,'POINT'); data.energy=35; data.color=(1,.62,.26); data.shadow_soft_size=.25
        o=bpy.data.objects.new(data.name,data); cols['06_PRESENTATION'].objects.link(o); o.location=(x,y,2.15)
        cyl('GEO_Lamp_'+name,p,.10,.15,1.95,'Brass')
    for name,loc,target,ortho in [('Plan',(0,11,48),(0,11,0),39),('Overview',(29,-30,40),(0,11,0),44)]:
        data=bpy.data.cameras.new('PREVIEW_'+name); data.type='ORTHO'; data.ortho_scale=ortho
        o=bpy.data.objects.new(data.name,data); cols['06_PRESENTATION'].objects.link(o); o.location=loc
        o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
    # English room labels are presentation-only; Japanese correspondence lives in README.
    anchors={'EntranceHall':(720,852),'LongHall':(850,687),'Living':(280,689),'Study':(296,428),'WestPassage':(447,382),'Dining':(617,390),'Kitchen':(898,407),'NorthHall':(735,303),'Bedroom':(456,240),'BedroomCloset':(596,251),'Bathroom':(746,207),'Laundry':(924,201),'BackEntrance':(1120,159),'Storage':(1254,289),'EastPassage':(1112,415),'BreakerRoom':(1215,405),'Toilet':(1238,610),'ToiletCloset':(1342,688)}
    for name,p in anchors.items():
        d=bpy.data.curves.new('LABEL_'+name,'FONT'); d.body=name; d.align_x='CENTER'; d.size=.27 if 'Passage' not in name and 'Closet' not in name else .19; d.extrude=0
        o=bpy.data.objects.new('LABEL_'+name,d); cols['05_GUIDES'].objects.link(o); o.location=(*xy(p),3.12); d.materials.append(mats['Paper'])
    scene.render.engine='CYCLES'; scene.cycles.samples=24; scene.cycles.use_denoising=True
    scene.render.resolution_x=1600; scene.render.resolution_y=1200; scene.render.resolution_percentage=100
    scene.view_settings.view_transform='AgX'
    scene.camera=bpy.data.objects['PREVIEW_Plan']
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            area.spaces.active.region_3d.view_perspective='CAMERA'; area.spaces.active.shading.type='MATERIAL'
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mansion_textured.blend'))
    print('PRESENTATION_READY')

def export():
    # Bake OBJ vertices directly into right-handed Y-up coordinates (x,z,-y).
    # Engine aiProcess_ConvertToLeftHanded then makes north +Z. Avoid FBX unit ambiguity.
    outmtl=['# Diffuse-only PNG materials for AssimpPerse.']
    for name in MATERIALS:
        outmtl += ['newmtl MAT_'+name,'Ka 0.1 0.1 0.1','Kd 1 1 1','Ks 0.03 0.03 0.03','Ns 8','d 1','illum 2','map_Kd textures/T_'+name+'.png','']
    (OUT/'mansion.mtl').write_text('\n'.join(outmtl),encoding='utf8')
    def objwrite(filename,objects,local=False):
        lines=['# 1 unit = 1 metre; RH Y-up; engine converts once to LH.','mtllib '+('../mansion.mtl' if local else 'mansion.mtl')]; offset=1; tris=0
        for o in objects:
            if o.type!='MESH': continue
            me=o.data; me.calc_loop_triangles(); uv=me.uv_layers.active
            lines += ['o '+o.name,'usemtl '+(me.materials[0].name if me.materials else 'MAT_Stone')]
            normalmat=o.matrix_world.to_3x3().inverted().transposed()
            for tr in me.loop_triangles:
                ids=[]
                for li in tr.loops:
                    vi=me.loops[li].vertex_index; v=o.matrix_world @ me.vertices[vi].co
                    if local: v-=o.location
                    no=(normalmat@tr.normal).normalized(); t=uv.data[li].uv if uv else (0,0)
                    lines += ['v %.6f %.6f %.6f'%(v.x,v.z,-v.y),'vt %.6f %.6f'%(t[0],t[1]),'vn %.6f %.6f %.6f'%(no.x,no.z,-no.y)]
                    ids.append('%d/%d/%d'%(offset,offset,offset)); offset+=1
                lines.append('f '+' '.join(ids)); tris+=1
        (OUT/filename).write_text('\n'.join(lines)+'\n',encoding='utf8'); return tris
    geo=list(cols['01_GEO'].objects); gimm=list(cols['03_GIMMICK'].objects); col=list(cols['02_COL'].objects)
    stats={}
    for filename,objects in [('mansion_render.obj',geo+gimm),('mansion_static.obj',geo+[o for o in gimm if not o.name.startswith('GIMMICK_Door_')]),('mansion_collision.obj',col),('mansion_doors_open.obj',[o for o in gimm if o.name.startswith('GIMMICK_Door_')])]: stats[filename]=objwrite(filename,objects)
    meta={'metres_per_pixel':1/S,'wall_thickness_m':WALL,'wall_height_m':HEIGHT,'source_image':'codex-clipboard-b23c6c24-55f3-4c28-b696-681a0f4d3256.png','blender_axes':'X east, Y north, Z up; front door origin','obj_axes':'RH Y-up: (Blender X, Blender Z, -Blender Y)','engine_axes':'After existing Assimp ConvertToLeftHanded: X east, Y up, Z north','rooms':ROOMS,'doors':doors_meta,'hiding_places':hide_meta,'triangles':stats,'recast_recommended':{'cellSize':.10,'cellHeight':.10,'agentRadius':.35,'agentHeight':1.8,'agentMaxClimb':.2,'agentMaxSlope':45},'limitations':['No upper floor; entrance staircase blocked by proxy.','Door states and hiding interactions are metadata only.','Static collision excludes doors; add dynamic door obstacles in engine.','Roofless test model; no baked game lighting.']}
    (OUT/'stage_manifest.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2),encoding='utf8')
    meta['open_passages']=[{'name':n,'room_a':a,'room_b':b,'clear_width_m':w/S,'clear_height_m':2.3} for n,ax,f,c,w,a,b,sgn in DOORS if n in OPEN_PASSAGES]
    # Each door can be loaded at its own hinge, despite Assimp PreTransformVertices merging by material.
    (OUT/'doors').mkdir(exist_ok=True)
    for d in doors_meta:
        path='doors/'+d['name']+'.obj'
        objwrite(path,[bpy.data.objects[d['name']]],local=True)
        d['asset']=path
        x,y,z=d['hinge_blender']; d['hinge_engine']=[x,z,y]
    (OUT/'stage_manifest.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2),encoding='utf8')
    # Collision data for clearance QA in Blender coordinates.
    boxes=[]
    for o in col:
        if 'Floor_' in o.name or 'Exterior_' in o.name: continue
        vv=[o.matrix_world@Vector(v) for v in o.bound_box]; lo=[min(v[i] for v in vv) for i in range(3)]; hi=[max(v[i] for v in vv) for i in range(3)]
        boxes.append({'name':o.name,'min':lo,'max':hi})
    (OUT/'collision_bounds.json').write_text(json.dumps(boxes,indent=2),encoding='utf8')
    for im in bpy.data.images:
        if im.name.startswith('TEX_'):
            im.pack(); im.filepath='//textures/T_'+im.name[4:]+'.png'
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mansion_textured.blend'))
    print('EXPORTED',stats)

if __name__=='__main__':
    build(); texture(); present(); export()
