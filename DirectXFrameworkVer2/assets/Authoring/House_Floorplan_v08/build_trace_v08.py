"""画像3のピクセル座標を共通倍率で変換し、間取りを再構築する。"""
import bpy
import bmesh
import math
import json
import shutil
from pathlib import Path
from mathutils import Vector, Matrix, Quaternion

BASE = Path(__file__).resolve().parents[1]
AUTHORING = BASE / 'House_Floorplan_v08'
OUT = BASE.parent / 'Mesh' / AUTHORING.name
OUT.mkdir(exist_ok=True)
(OUT / 'textures').mkdir(exist_ok=True)
old = (BASE / 'House_Floorplan_v01/build_house.py').read_text(encoding='utf-8')
refine = (BASE / 'House_Floorplan_v02/refine_textures.py').read_text(encoding='utf-8')
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'House_Floorplan_v08'
scene.unit_settings.system = 'METRIC'

def collection(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c

body = collection('01_HOUSE_GEO_v08')
roof = collection('02_ROOF_GEO_v08_Toggle_visibility')
collision = collection('03_COLLISION_v08_Not_for_render')
preview = collection('04_PREVIEW_Not_exported')
markers = collection('05_DOOR_OPENINGS_Reference_only')
S = 18.5 / 2689.0
def px(x):
    return (x - 6.5) * S
def py(y):
    return (y - 6.5) * S
XL, XP, XC, XN, XB, XK, XR = [px(x) for x in (6.5,597.5,923,983.5,2045.5,2396.5,2695.5)]
YN, YH, YW, YT, YB, YL, YS = [py(y) for y in (6.5,520.5,574.5,828,1367.5,1895.5,2063.5)]
ORIGIN = (px(764.5), YS)
HEIGHT, HALF_WALL, DOOR_HEIGHT = 2.85, 7*S, 2.2

def world(p):
    return (p[0]-ORIGIN[0], ORIGIN[1]-p[1], p[2])

def room_at(x,y):
    if XL<x<XP and YW<y<YL:
        return 'West'
    if XN<x<XB and YN<y<YH:
        return 'North'
    if XC<x<XB and YT<y<YB:
        return 'Central'
    if XC<x<XK and YT<y<YS:
        return 'Southeast'
    if XP<x<XR and YH<y<YS:
        return 'Hall'
    return 'Outside'

panels={'WoodFloor':(0,0),'StudyPaper':(1,0),'KitchenTile':(2,0),'UtilityPaint':(0,1),
        'BathTile':(1,1),'Plaster':(2,1),'BedroomPaper':(0,2),'Carpet':(1,2),'Exterior':(2,2)}
materials = {}
for src in (OUT.parent/'House_Floorplan_v07/textures').glob('*.png'):
    shutil.copy2(src,OUT/'textures'/src.name)
atlas = bpy.data.images.load(str(OUT/'textures/House_InteriorAtlas_v03.png'))
for key in list(panels)+['Trim','Roof','Foundation','Ceiling','Glass']:
    mat=bpy.data.materials.new('MAT_House_'+key+'_001')
    mat.use_nodes=True
    bsdf=mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Roughness'].default_value=1.0
    bsdf.inputs['Specular IOR Level'].default_value=0.0
    tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
    if key in panels:
        tex.image=atlas
        tex.extension='EXTEND'
    else:
        image_key='Plaster' if key in ('Ceiling','Glass') else key
        tex.image=bpy.data.images.load(str(OUT/'textures'/('House_'+image_key+'_v03.png')),check_existing=True)
        tex.extension='REPEAT'
    tex.interpolation='Closest'
    mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
    if key=='Glass':
        bsdf.inputs['Alpha'].default_value=.22
        bsdf.inputs['Roughness'].default_value=.55
        mat.diffuse_color=(.32,.38,.34,.22)
        mat.surface_render_method='DITHERED'
    materials[key]=mat

exec(old[old.index('class Builder:'):old.index('# 赤線の開口')],globals())
floor_mats={'West':'WoodFloor','North':'BathTile','Central':'Carpet','Southeast':'KitchenTile','Hall':'WoodFloor'}
wall_mats={'West':'StudyPaper','North':'BathTile','Central':'BedroomPaper','Southeast':'UtilityPaint','Hall':'Plaster','Outside':'Exterior'}
doors=[
    dict(name='Entrance',axis='H',fixed=YS,a=px(668),b=px(862),rooms=['Outside','Hall']),
    dict(name='WestRoom',axis='V',fixed=XP,a=py(1503),b=py(1697),rooms=['Hall','West']),
    dict(name='NorthRoom',axis='H',fixed=YH,a=px(984),b=px(1177),rooms=['Hall','North']),
    dict(name='CentralRoom',axis='V',fixed=XC,a=py(1068),b=py(1262),rooms=['Hall','Central']),
    dict(name='SoutheastRoom',axis='H',fixed=YT,a=px(2125),b=px(2319),rooms=['Hall','Southeast'])]
windows=[dict(name='LivingHall',axis='V',fixed=XP,a=py(660),b=py(854),low=.95,high=2.05),
         dict(name='NorthHall',axis='H',fixed=YH,a=px(1650),b=px(1843),low=.95,high=2.05)]
segments=[('H',YW,XL,XP),('V',XP,YH,YW),('H',YH,XP,XN),('V',XN,YN,YH),
          ('H',YN,XN,XB),('V',XB,YN,YH),('H',YH,XB,XR),('V',XR,YH,YS),
          ('H',YS,XP,XR),('V',XP,YL,YS),('H',YL,XL,XP),('V',XL,YW,YL),
          ('V',XP,YW,YL),('H',YH,XN,XB),('V',XC,YT,YS),('H',YT,XC,XK),
          ('V',XK,YT,YS),('H',YB,XC,XB),('V',XB,YT,YB)]

def make_boxes(include_windows):
    boxes=[]
    for axis,fixed,a,b in segments:
        openings=[d for d in doors+windows if d['axis']==axis and d['fixed']==fixed and a<=d['a']<d['b']<=b]
        cuts=sorted({a,b,*[v for d in openings for v in (d['a'],d['b'])]})
        half=9.5*S if axis=='H' and fixed==YT else HALF_WALL
        for lo,hi in zip(cuts,cuts[1:]):
            gap=next((d for d in openings if d['a']<=(lo+hi)/2<=d['b']),None)
            start=lo if any(lo==d['b'] for d in openings) else lo-HALF_WALL
            end=hi if any(hi==d['a'] for d in openings) else hi+HALF_WALL
            spans=[(0,HEIGHT)]
            if gap:
                start,end=lo,hi
                if 'low' in gap:
                    spans=[(0,gap['low']),(gap['high'],HEIGHT)] if include_windows else [(0,HEIGHT)]
                else:
                    spans=[(DOOR_HEIGHT,HEIGHT)]
            for z0,z1 in spans:
                boxes.append((start,fixed-half,end,fixed+half,z0,z1) if axis=='H' else (fixed-half,start,fixed+half,end,z0,z1))
    return boxes

def in_footprint(x,y):
    h=HALF_WALL
    return ((XL-h<x<XP+h and YW-h<y<YL+h) or (XP-h<x<XR+h and YH-h<y<YS+h) or (XN-h<x<XB+h and YN-h<y<YH+h))

def build_volume(name,target,include_windows):
    boxes=make_boxes(include_windows)
    xs=sorted({v for b in boxes for v in (b[0],b[2])})
    ys=sorted({v for b in boxes for v in (b[1],b[3])})
    zs=sorted({-.18,0,HEIGHT,DOOR_HEIGHT,.95,2.05})
    occupied=set()
    for i in range(len(xs)-1):
        for j in range(len(ys)-1):
            x,y=(xs[i]+xs[i+1])/2,(ys[j]+ys[j+1])/2
            for k in range(len(zs)-1):
                z=(zs[k]+zs[k+1])/2
                if (z<0 and in_footprint(x,y)) or (z>=0 and any(a<x<c and b<y<d and e<z<f for a,b,c,d,e,f in boxes)):
                    occupied.add((i,j,k))
    builder=Builder()
    for i,j,k in sorted(occupied):
        x,X=xs[i:i+2];y,Y=ys[j:j+2];z,Z=zs[k:k+2]
        cx,cy=(x+X)/2,(y+Y)/2
        surfaces=[((-1,0,0),[(x,y,z),(x,Y,z),(x,Y,Z),(x,y,Z)],(x-.001,cy)),
            ((1,0,0),[(X,Y,z),(X,y,z),(X,y,Z),(X,Y,Z)],(X+.001,cy)),
            ((0,-1,0),[(X,y,z),(x,y,z),(x,y,Z),(X,y,Z)],(cx,y-.001)),
            ((0,1,0),[(x,Y,z),(X,Y,z),(X,Y,Z),(x,Y,Z)],(cx,Y+.001)),
            ((0,0,-1),[(x,y,z),(X,y,z),(X,Y,z),(x,Y,z)],(cx,cy)),
            ((0,0,1),[(x,Y,Z),(X,Y,Z),(X,y,Z),(x,y,Z)],(cx,cy))]
        for (di,dj,dk),points,sample in surfaces:
            if (i+di,j+dj,k+dk) in occupied:
                continue
            if dk==1 and k==0:
                key=floor_mats.get(room_at(*sample),'WoodFloor')
            elif k==0:
                key='Foundation'
            elif dk:
                key='Plaster'
            else:
                region=room_at(*sample)
                key='Trim' if region=='Outside' and in_footprint(*sample) else wall_mats[region]
            builder.face(points,key)
    return builder.make(name,target)

house=build_volume('GEO_House_Floorplan_008',body,True)
collider=build_volume('COL_House_Floorplan_008',collision,False)
collider.display_type='WIRE';collider.hide_render=True
roof_rects=[(XL-.36,YW-.36,XP+.36,YL+.36),(XP-.36,YH-.36,XR+.36,YS+.36),(XN-.36,YN-.36,XB+.36,YH+.36)]
roof_code=old[old.index('rx=sorted'):old.index('def export(objects,filename):')]
roof_code=roof_code.replace('range(-1,30)','range(-1,33)').replace("'Plaster')","'Ceiling')")
exec(roof_code,globals())
for w in windows:
    a,b,f=w['a'],w['b'],w['fixed'];mid=(a+b)/2
    for side in (-1,1):
        face=f+side*(HALF_WALL+.018)
        for val,part in [(a-.025,'L'),(b+.025,'R')]:
            center=(val,face,1.5) if w['axis']=='H' else (face,val,1.5)
            size=(.05,.035,1.20) if w['axis']=='H' else (.035,.05,1.20)
            box_obj('GEO_Window_'+w['name']+'_'+part+str(side)+'_008',center,size,'Trim',body)
        for height,part in [(.925,'Sill'),(2.075,'Head')]:
            center=(mid,face,height) if w['axis']=='H' else (face,mid,height)
            size=(b-a+.10,.05,.05) if w['axis']=='H' else (.05,b-a+.10,.05)
            box_obj('GEO_Window_'+w['name']+'_'+part+str(side)+'_008',center,size,'Trim',body)
    center=(mid,f,1.5) if w['axis']=='H' else (f,mid,1.5)
    size=(b-a,.012,1.10) if w['axis']=='H' else (.012,b-a,1.10)
    box_obj('GEO_Window_'+w['name']+'_Glass_008',center,size,'Glass',body)

keys={i:m.name.removeprefix('MAT_House_').removesuffix('_001') for i,m in enumerate(house.data.materials)}
uvcode=refine[refine.index('bm=bmesh.new()'):refine.index('# Colliderの形状')]
uvcode=uvcode.replace('abs(center.y-4.70)<.03',f'abs(center.y-{ORIGIN[1]-YB-HALF_WALL})<.03')
exec(uvcode,globals())
collider.data.materials.clear();collider.data.materials.append(materials['Trim'])
for p in collider.data.polygons:
    p.material_index=0
for obj in bpy.data.objects:
    if obj.name.endswith('_001'):
        obj.name=obj.name[:-4]+'_008'
for mat in bpy.data.materials:
    mat.name=mat.name.replace('_001','_008')

# 屋根・枠・窓・コリジョンを本体に追従させ、編集時の位置ずれを防ぐ。
for obj in list(body.objects)+list(roof.objects)+list(collision.objects)+list(markers.objects):
    if obj!=house:
        obj.parent=house
        obj.matrix_parent_inverse=Matrix.Identity(4)
house.matrix_world=Matrix(((2.9806246757507324,0,0,-3.409881830215454),
    (0,2.9806246757507324,0,-7.2364630699157715),(0,0,2.9806246757507324,-2.0614821910858154),(0,0,0,1)))
bpy.context.view_layer.update()
export_code=old[old.index('def export(objects,filename):'):old.index("export(list(body.objects)")]
exec(export_code,globals())
export(list(body.objects),'house_floorplan_v08_BODY.fbx')
export([roof_obj],'house_floorplan_v08_ROOF.fbx')
export([collider],'house_floorplan_v08_COL.fbx')
collision.hide_viewport=True;collision.hide_render=True;collider.hide_set(True)
markers.hide_viewport=True;markers.hide_render=True
center=house.matrix_world@Vector(world(((XL+XR)/2,(YN+YS)/2,0)))
camera_data=bpy.data.cameras.new('PREVIEW_Plan')
cam=bpy.data.objects.new('PREVIEW_Plan',camera_data);preview.objects.link(cam)
cam.location=center+Vector((0,0,100));camera_data.type='ORTHO';camera_data.ortho_scale=62
scene.camera=cam
scene.world=bpy.data.worlds.new('Preview_World');scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.8
for pos,power in [((-20,0,50),18000),((35,30,45),15000)]:
    data=bpy.data.lights.new('PREVIEW_Area','AREA');data.energy=power;data.size=35
    obj=bpy.data.objects.new('PREVIEW_Area',data);preview.objects.link(obj);obj.location=pos
    obj.rotation_euler=(center-obj.location).to_track_quat('-Z','Y').to_euler()
preview.hide_viewport=True
scene.render.engine='CYCLES';scene.cycles.samples=16;scene.cycles.use_denoising=True
scene.render.resolution_x=1500;scene.render.resolution_y=1200;scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
for img in bpy.data.images:
    if img.source=='FILE':
        img.filepath=bpy.path.relpath(img.filepath,start=str(OUT))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active;space.shading.type='MATERIAL';space.overlay.show_overlays=False
            space.region_3d.view_rotation=Quaternion((1,0,0,0))
            space.region_3d.view_location=center;space.region_3d.view_distance=62
            space.region_3d.view_perspective='ORTHO';space.clip_end=500
bpy.ops.object.select_all(action='DESELECT')
bpy.context.preferences.filepaths.save_version=0
roof.hide_viewport=False;roof.hide_render=False
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'house_floorplan_v08_with_roof.blend'))
roof.hide_viewport=True;roof.hide_render=True
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'house_floorplan_v08.blend'))
manifest={'version':'v08','source_image':'C:/Users/kaian/Downloads/画像3.png','source_pixels':[2703,2076],
    'meters_per_pixel':S,'wall_height':HEIGHT,'wall_thickness':HALF_WALL*2,'door_height':DOOR_HEIGHT,
    'doors':doors,'windows':windows,'coordinate_conversion':{'origin_plan_m':ORIGIN},
    'wall_segments':segments,'bedroom_bounds':[XC,YT,XB,YB],'footprint_rects':[(XL,YW,XP,YL),(XP,YH,XR,YS),(XN,YN,XB,YH)],
    'building_matrix':[list(r) for r in house.matrix_world],'pixel_trace_tolerance':3,
    'note':'Wall centerlines measured from source; both axes use the same scale. Windows are fixed glazed internal windows, collision blocks traversal.'}
(OUT/'manifest_v08.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
scene.render.filepath=str(OUT/'preview_plan_v08.png')
bpy.ops.render.render(write_still=True)
print('TRACE_BUILD_COMPLETE')
