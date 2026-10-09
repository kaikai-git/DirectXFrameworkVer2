"""添付間取りから、独立した屋根と画像テクスチャを持つ平屋を生成する。"""
import bpy
import bmesh
import math
import json
import shutil
from pathlib import Path
from mathutils import Vector, Quaternion

OUT = Path(__file__).resolve().parent
SOURCE = OUT.parent / 'Mansion_Horror_v06/textures'
VERSION = '001'
HEIGHT = 2.85
HALF_WALL = .09
DOOR_HEIGHT = 2.2
# 図面上の位置をメートルに置き換える。原点は玄関中央、床面をZ=0とする。
ORIGIN = (5.245, 13.35)
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'textures').mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'House_Floorplan_v01'
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

def collection(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c

body = collection('01_HOUSE_GEO_v01')
roof = collection('02_ROOF_GEO_v01_Toggle_visibility')
collision = collection('03_COLLISION_v01_Not_for_render')
preview = collection('04_PREVIEW_Not_exported')
markers = collection('05_DOOR_OPENINGS_Reference_only')

texture_files = {
    'WoodFloor': 'T_WoodFloor_002.png', 'StudyPaper': 'T_StudyPaper_v03.png',
    'BathTile': 'T_BathTile_v03.png', 'BedroomPaper': 'T_BedroomPaper_v03.png',
    'KitchenTile': 'T_KitchenTile_v03.png', 'UtilityPaint': 'T_UtilityPaint_v03.png',
    'Carpet': 'T_Carpet_002.png', 'Plaster': 'T_DustPlaster_v03.png',
    'Exterior': 'T_ExteriorSiding_v04.png', 'Roof': 'T_RoofShingle_v04.png',
    'Trim': 'T_Trim_002.png', 'Foundation': 'T_FoundationBrick_v04.png',
}
materials = {}
for key, filename in texture_files.items():
    destination = OUT / 'textures' / ('House_' + key + '_v01.png')
    if not destination.exists():
        shutil.copy2(SOURCE / filename, destination)
    img = bpy.data.images.load(str(destination), check_existing=True)
    mat = bpy.data.materials.new('MAT_House_' + key + '_001')
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Roughness'].default_value = .94
    tex = mat.node_tree.nodes.new('ShaderNodeTexImage')
    tex.image = img
    tex.interpolation = 'Linear'
    tex.extension = 'REPEAT'
    mat.node_tree.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
    materials[key] = mat

def world(p):
    return (p[0] - ORIGIN[0], ORIGIN[1] - p[1], p[2])

def room_at(x, y):
    if 0 < x < 4.10 and 3.12 < y < 11.53:
        return 'West'
    if 6.75 < x < 12.48 and 0 < y < 3.12:
        return 'North'
    if 6.32 < x < 14.05 and 4.86 < y < 8.56:
        return 'Central'
    if 6.32 < x < 16.46 and 4.86 < y < 13.35:
        return 'Southeast'
    if 4.10 < x < 18.50 and 3.12 < y < 13.35:
        return 'Hall'
    return 'Outside'

floor_mats = {'West':'WoodFloor', 'North':'BathTile', 'Central':'Carpet',
              'Southeast':'KitchenTile', 'Hall':'WoodFloor'}
wall_mats = {'West':'StudyPaper', 'North':'BathTile', 'Central':'BedroomPaper',
             'Southeast':'UtilityPaint', 'Hall':'Plaster', 'Outside':'Exterior'}

class Builder:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.keys = []
        self.lookup = {}

    def face(self, points, key):
        ids = []
        for point in points:
            value = tuple(round(v, 6) for v in world(point))
            if value not in self.lookup:
                self.lookup[value] = len(self.vertices)
                self.vertices.append(value)
            ids.append(self.lookup[value])
        self.faces.append(ids)
        self.keys.append(key)

    def make(self, name, target):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.vertices, [], self.faces)
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        target.objects.link(obj)
        keys = list(dict.fromkeys(self.keys))
        for k in keys:
            mesh.materials.append(materials[k])
        for poly, key in zip(mesh.polygons, self.keys):
            poly.material_index = keys.index(key)
        uv = mesh.uv_layers.new(name='UVMap')
        # 実寸ベースのUVで床材・壁紙の大きさを統一し、壁を伸ばしても柄を引き伸ばさない。
        for poly in mesh.polygons:
            normal = poly.normal
            key = keys[poly.material_index]
            repeat = 1.6 if key == 'WoodFloor' else 1.8
            for loop in poly.loop_indices:
                co = mesh.vertices[mesh.loops[loop].vertex_index].co
                if abs(normal.z) > .6:
                    u, v = co.x, co.y
                elif abs(normal.x) > abs(normal.y):
                    u, v = co.y, co.z
                else:
                    u, v = co.x, co.z
                uv.data[loop].uv = (u / repeat, v / repeat)
        return obj

# 赤線の開口は壁を切り欠く。位置を保ち、扉・敷居の段差は作らない。
doors = [
    {'name':'Entrance','axis':'H','fixed':13.35,'a':4.58,'b':5.91,'rooms':['Outside','Hall']},
    {'name':'WestRoom','axis':'V','fixed':4.10,'a':9.50,'b':10.83,'rooms':['Hall','West']},
    {'name':'NorthRoom','axis':'H','fixed':3.12,'a':6.75,'b':8.08,'rooms':['Hall','North']},
    {'name':'CentralRoom','axis':'V','fixed':6.32,'a':6.52,'b':7.85,'rooms':['Hall','Central']},
    {'name':'SoutheastRoom','axis':'H','fixed':4.86,'a':14.59,'b':15.92,'rooms':['Hall','Southeast']},
]
# 北のドアは外壁の角に接するため、外壁厚を引いた開口幅になる点も検証する。
segments = [
    ('H',3.12,0,6.75), ('V',6.75,0,3.12), ('H',0,6.75,12.48),
    ('V',12.48,0,3.12), ('H',3.12,12.48,18.50), ('V',18.50,3.12,13.35),
    ('H',13.35,4.10,18.50), ('V',4.10,11.53,13.35), ('H',11.53,0,4.10),
    ('V',0,3.12,11.53), ('V',4.10,3.12,11.53), ('H',3.12,6.75,12.48),
    ('V',6.32,4.86,13.35), ('H',4.86,6.32,16.46), ('V',16.46,4.86,13.35),
    ('H',8.56,6.32,14.05), ('V',14.05,4.86,8.56),
]
boxes = []
for axis, fixed, a, b in segments:
    gaps = [d for d in doors if d['axis']==axis and d['fixed']==fixed and a<=d['a'] and d['b']<=b]
    cuts = sorted({a,b,*[v for d in gaps for v in (d['a'],d['b'])]})
    for lo, hi in zip(cuts,cuts[1:]):
        gap = any(d['a'] <= (lo+hi)/2 <= d['b'] for d in gaps)
        start = lo if any(lo==d['b'] for d in gaps) else lo-HALF_WALL
        end = hi if any(hi==d['a'] for d in gaps) else hi+HALF_WALL
        if gap:
            start,end=lo,hi
        z0=DOOR_HEIGHT if gap else 0
        if axis=='H':
            boxes.append((start,fixed-HALF_WALL,end,fixed+HALF_WALL,z0,HEIGHT))
        else:
            boxes.append((fixed-HALF_WALL,start,fixed+HALF_WALL,end,z0,HEIGHT))

xs=sorted(set([v for b in boxes for v in (b[0],b[2])]))
ys=sorted(set([v for b in boxes for v in (b[1],b[3])]))
zs=[-.18,0,DOOR_HEIGHT,HEIGHT]

def in_footprint(x,y):
    return ((-.09<x<4.19 and 3.03<y<11.62) or
            (4.01<x<18.59 and 3.03<y<13.44) or
            (6.66<x<12.57 and -.09<y<3.21))

def solid(x,y,z):
    if z<0:
        return in_footprint(x,y)
    return any(b[0]<x<b[2] and b[1]<y<b[3] and b[4]<=z<b[5] for b in boxes)

occupied=set()
for i in range(len(xs)-1):
    for j in range(len(ys)-1):
        for k in range(len(zs)-1):
            if solid((xs[i]+xs[i+1])/2,(ys[j]+ys[j+1])/2,(zs[k]+zs[k+1])/2):
                occupied.add((i,j,k))

building=Builder()
floor_face_count=0
for i,j,k in sorted(occupied):
    x,X=xs[i:i+2];y,Y=ys[j:j+2];z,Z=zs[k:k+2]
    cx,cy=(x+X)/2,(y+Y)/2
    surfaces=[
        ((-1,0,0),[(x,y,z),(x,Y,z),(x,Y,Z),(x,y,Z)],(x-.015,cy)),
        ((1,0,0),[(X,Y,z),(X,y,z),(X,y,Z),(X,Y,Z)],(X+.015,cy)),
        ((0,-1,0),[(X,y,z),(x,y,z),(x,y,Z),(X,y,Z)],(cx,y-.015)),
        ((0,1,0),[(x,Y,z),(X,Y,z),(X,Y,Z),(x,Y,Z)],(cx,Y+.015)),
        ((0,0,-1),[(x,y,z),(X,y,z),(X,Y,z),(x,Y,z)],(cx,cy)),
        ((0,0,1),[(x,Y,Z),(X,Y,Z),(X,y,Z),(x,y,Z)],(cx,cy)),
    ]
    for (di,dj,dk),points,sample in surfaces:
        if (i+di,j+dj,k+dk) in occupied:
            continue
        if dk==1 and k==0:
            key=floor_mats.get(room_at(*sample),'WoodFloor')
            floor_face_count+=1
        elif k==0:
            key='Foundation'
        elif dk:
            key='Plaster'
        else:
            region=room_at(*sample)
            # 開口の見込み面は部屋境界上に来るため、外壁と誤認せず木の枠材を使う。
            key='Trim' if region=='Outside' and in_footprint(*sample) else wall_mats[region]
        building.face(points,key)
house=building.make('GEO_House_Floorplan_001',body)

# 直交格子の境界面のみから生成したため、交差壁・床の重複面は存在しない。
col=house.copy();col.data=house.data.copy();col.name='COL_House_Floorplan_001'
collision.objects.link(col)
col.display_type='WIRE';col.hide_render=True
col['usage']='Static floor and walls; exclude from drawing'

# 屋根は本体と独立。L字の凹みと北側の張り出しにも軒が沿う寄棟の形にする。
roof_rects=[(-.36,2.76,18.86,11.89),(3.74,11.17,18.86,13.71),(6.39,-.36,12.84,3.48)]
rx=sorted(set([round(i*.48,5) for i in range(-1,41)]+[b[a] for b in roof_rects for a in (0,2)]))
ry=sorted(set([round(i*.48,5) for i in range(-1,30)]+[b[a] for b in roof_rects for a in (1,3)]))
def roof_inside(x,y):
    return any(a<x<c and b<y<d for a,b,c,d in roof_rects)
tiles={(i,j) for i in range(len(rx)-1) for j in range(len(ry)-1)
       if roof_inside((rx[i]+rx[i+1])/2,(ry[j]+ry[j+1])/2)}
boundary=[]
for i,j in sorted(tiles):
    x,X=rx[i:i+2];y,Y=ry[j:j+2]
    for neighbor,edge in [((i-1,j),((x,y),(x,Y))),((i+1,j),((X,y),(X,Y))),
                          ((i,j-1),((x,y),(X,y))),((i,j+1),((x,Y),(X,Y)))]:
        if neighbor not in tiles:
            boundary.append(edge)
def roof_z(x,y):
    # 軒からの距離で勾配を作り、張り出しの接合部には谷を設けて隙間をなくす。
    distances=[]
    for (a,b),(c,d) in boundary:
        dx=max(min(a,c)-x,0,x-max(a,c))
        dy=max(min(b,d)-y,0,y-max(b,d))
        distances.append(dx+dy)
    return HEIGHT+.16+min(min(distances)*.40,2.10)
rb=Builder()
for i,j in sorted(tiles):
    x,X=rx[i:i+2];y,Y=ry[j:j+2]
    top=[(x,Y,roof_z(x,Y)),(X,Y,roof_z(X,Y)),(X,y,roof_z(X,y)),(x,y,roof_z(x,y))]
    rb.face([top[0],top[1],top[2]],'Roof')
    rb.face([top[0],top[2],top[3]],'Roof')
    rb.face([(x,y,HEIGHT),(X,y,HEIGHT),(X,Y,HEIGHT),(x,Y,HEIGHT)],'Plaster')
    for neighbor,points in [
        ((i-1,j),[(x,y,HEIGHT),(x,Y,HEIGHT),top[0],top[3]]),
        ((i+1,j),[(X,Y,HEIGHT),(X,y,HEIGHT),top[2],top[1]]),
        ((i,j-1),[(X,y,HEIGHT),(x,y,HEIGHT),top[3],top[2]]),
        ((i,j+1),[(x,Y,HEIGHT),(X,Y,HEIGHT),top[1],top[0]])]:
        if neighbor not in tiles:
            rb.face(points,'Trim')
roof_obj=rb.make('GEO_Roof_Floorplan_001',roof)

def box_obj(name,center,size,key,target):
    bpy.ops.mesh.primitive_cube_add(size=1,location=world(center))
    obj=bpy.context.object;obj.name=name
    obj.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    target.objects.link(obj)
    obj.data.materials.append(materials[key])
    bpy.ops.object.mode_set(mode='EDIT');bpy.ops.uv.cube_project(cube_size=1.8);bpy.ops.object.mode_set(mode='OBJECT')
    return obj

# 縁木は開口幅を狭めない位置へ置き、コリジョンは平滑な壁のままにする。
for door in doors:
    a,b,f=door['a'],door['b'],door['fixed']
    axis=door['axis'];mid=(a+b)/2
    for side in (-1,1):
        face=f+side*(HALF_WALL+.018)
        for value,suffix in [(a-.035,'L'),(b+.035,'R')]:
            if door['name']=='NorthRoom' and suffix=='L':
                continue
            center=(value,face,1.10) if axis=='H' else (face,value,1.10)
            size=(.07,.035,2.20) if axis=='H' else (.035,.07,2.20)
            box_obj('GEO_Frame_'+door['name']+'_'+suffix+str(side)+'_001',center,size,'Trim',body)
        center=(mid,face,2.235) if axis=='H' else (face,mid,2.235)
        size=(b-a+.14,.035,.07) if axis=='H' else (.035,b-a+.14,.07)
        box_obj('GEO_Frame_'+door['name']+'_Head'+str(side)+'_001',center,size,'Trim',body)
    empty=bpy.data.objects.new('GIMMICK_DoorSocket_'+door['name']+'_001',None)
    markers.objects.link(empty)
    empty.location=world((mid,f,0) if axis=='H' else (f,mid,0))
    empty.empty_display_type='ARROWS';empty.empty_display_size=.3
    empty['opening_height_m']=DOOR_HEIGHT;empty['plan_width_m']=b-a

def export(objects,filename):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False);obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/filename),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=True,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

export(list(body.objects),'house_floorplan_v01_BODY.fbx')
export([roof_obj],'house_floorplan_v01_ROOF.fbx')
export([col],'house_floorplan_v01_COL.fbx')
col.hide_set(True);collision.hide_render=True;collision.hide_viewport=True
markers.hide_render=True;markers.hide_viewport=True

scene.world=bpy.data.worlds.new('Preview_World')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.26,.29,.33,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.65
scene.render.engine='CYCLES';scene.cycles.samples=24
scene.cycles.use_denoising=True
scene.render.resolution_x=1500;scene.render.resolution_y=1150
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
scene.view_settings.exposure=1.15

def camera(name,position,target,ortho=None,lens=24):
    data=bpy.data.cameras.new(name);obj=bpy.data.objects.new(name,data);preview.objects.link(obj)
    obj.location=world(position);t=Vector(world(target))
    obj.rotation_euler=(t-obj.location).to_track_quat('-Z','Y').to_euler()
    data.lens=lens;data.clip_end=250
    if ortho:
        data.type='ORTHO';data.ortho_scale=ortho
    return obj

cam_plan=camera('PREVIEW_Plan',(9.25,6.675,30),(9.25,6.675,0),21.2)
cam_overview=camera('PREVIEW_Cutaway',(22,27,28),(9.25,7,0),26)
cam_ext=camera('PREVIEW_Exterior',(25,28,19),(9.25,6.8,1.3),26)
cam_int=camera('PREVIEW_Entrance',(5.20,12.95,1.65),(5.2,4.4,1.55),None,20)
for name,pos,power,size,color in [
    ('PREVIEW_Key',(-1,3,20),3700,14,(1,.86,.69)),
    ('PREVIEW_Fill',(18,10,17),2900,12,(.66,.79,1)),
    ('PREVIEW_Front',(6,18,12),2000,10,(1,.9,.76))]:
    data=bpy.data.lights.new(name,'AREA');data.energy=power;data.shape='DISK';data.size=size;data.color=color
    obj=bpy.data.objects.new(name,data);preview.objects.link(obj);obj.location=world(pos)
    obj.rotation_euler=(Vector(world((9,7,0)))-obj.location).to_track_quat('-Z','Y').to_euler()

def render(cam,filename,show_roof):
    scene.camera=cam;roof.hide_render=not show_roof
    scene.render.filepath=str(OUT/filename)
    bpy.ops.render.render(write_still=True)

for image in bpy.data.images:
    if image.source=='FILE':
        image.filepath=bpy.path.relpath(image.filepath,start=str(OUT))
scene.camera=cam_overview;roof.hide_render=True;roof.hide_viewport=True
preview.hide_viewport=True
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active;space.shading.type='MATERIAL'
            space.region_3d.view_location=Vector(world((9.25,6.7,0)))
            space.region_3d.view_rotation=cam_overview.rotation_euler.to_quaternion()
            space.region_3d.view_distance=26
            space.clip_end=250
            space.overlay.show_extras=False
            space.overlay.show_floor=False
bpy.ops.object.select_all(action='DESELECT')
house.select_set(True);bpy.context.view_layer.objects.active=house
scene['README']='屋根は02_ROOFのモニタとカメラをONで表示。BODY / ROOF / COLは同一原点。単位m。赤線5箇所を開口。'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'house_floorplan_v01.blend'))

stats={}
for group in (body,roof,collision):
    objects=[o for o in group.objects if o.type=='MESH']
    stats[group.name]={'objects':len(objects),'vertices':sum(len(o.data.vertices) for o in objects),
        'triangles':sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in objects)}
manifest={'version':'v01','units':'meters','wall_height':HEIGHT,'wall_thickness':2*HALF_WALL,
    'door_height':DOOR_HEIGHT,'doors':doors,'coordinate_conversion':{'origin_plan_m':ORIGIN,'blender_y':'plan origin y minus plan y'},
    'rooms':{'West':'dark timber / study wallpaper','North':'aged pale tiles',
             'Central':'faded red carpet / bedroom wallpaper','Southeast':'grimy olive tile / worn green paint',
             'Hall':'timber / damp plaster'},'stats':stats,
    'footprint':'main rectangle plus west and north wings, per reference','furniture':False,'door_leaves':False,
    'texture_source':'Mansion_Horror_v06, local images copied with unique keys'}
(OUT/'manifest_v01.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
render(cam_plan,'preview_floorplan_v01.png',False)
render(cam_overview,'preview_cutaway_v01.png',False)
render(cam_ext,'preview_exterior_v01.png',True)
render(cam_int,'preview_interior_v01.png',False)
print('HOUSE_BUILD_COMPLETE',json.dumps(stats))
