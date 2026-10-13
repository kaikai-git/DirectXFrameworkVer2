"""ユーザーの頂点数緩和に合わせ、輪郭と手足を作り込んだマネキン。"""
import bpy
import bmesh
import math
import json
from pathlib import Path
from mathutils import Vector

OUT=Path(__file__).resolve().parent
S=2.9806246757507324
assert bpy.app.background, '既存の編集内容を保護するため別プロセスで実行する。'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.name='Mannequin_v03'
scene.unit_settings.system='METRIC'
asset=bpy.data.collections.new('Mannequin_ASSET')
preview=bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
image=bpy.data.images.load(str(OUT/'textures/T_Mannequin_003.png'))
mat=bpy.data.materials.new('MAT_Mannequin_AgedIvory_003')
mat.use_nodes=True
shader=mat.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value=.9
shader.inputs['Specular IOR Level'].default_value=.12
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=image
tex.interpolation='Closest'
mat.node_tree.links.new(tex.outputs['Color'],shader.inputs['Base Color'])
# 既存画像を保持し、塗装の黄ばみはマテリアルの色倍率として表す。
tint=(.36,.265,.105,1)
shader.inputs['Base Color'].default_value=(1,1,1,1)
mat.diffuse_color=(1,1,1,1)
regions={'body':(.025,.475,.525,.975),'head':(.525,.975,.525,.975),'limb':(.025,.475,.525,.975)}
vertices,faces,face_uvs,smooth_faces=[],[],[],[]
parts={}

def face(indices,coords,region,smooth=False):
    """素材別の余白内へUVを収め、頭や手足に別の素材がにじまないようにする。"""
    faces.append(tuple(indices))
    a,b,c,d=regions[region]
    face_uvs.append([(a+u*(b-a),c+v*(d-c)) for u,v in coords])
    smooth_faces.append(smooth)

def loft(name,rings,region,cap_bottom=True,cap_top=True):
    """断面間を四角面でつなぎ、凹凸のある胴や肘でも三角形化を安定させる。"""
    start=len(vertices)
    count=len(rings[0])
    for ring in rings:
        vertices.extend(ring)
    parts[name]=list(range(start,len(vertices)))
    for k in range(len(rings)-1):
        for i in range(count):
            j=(i+1)%count
            face([start+k*count+i,start+k*count+j,start+(k+1)*count+j,start+(k+1)*count+i],
                 [(i/count,k/(len(rings)-1)),((i+1)/count,k/(len(rings)-1)),
                  ((i+1)/count,(k+1)/(len(rings)-1)),(i/count,(k+1)/(len(rings)-1))],region,True)
    cap_uv=[(.5+.42*math.cos(2*math.pi*i/count),.5+.42*math.sin(2*math.pi*i/count)) for i in range(count)]
    if cap_bottom:
        face([start+i for i in reversed(range(count))],list(reversed(cap_uv)),region,True)
    if cap_top:
        face([start+(len(rings)-1)*count+i for i in range(count)],cap_uv,region,True)

"""マネキンの輪郭と関節を、低密度の断面で作り込む。"""

def ellipse(x,y,z,width,depth,n=8):
    """幅と厚みを独立して指定し、人体の扁平な断面を表す。"""
    return [(x+width*math.cos(2*math.pi*i/n),y+depth*math.sin(2*math.pi*i/n),z) for i in range(n)]

torso=[]
for z,w,front,back in [(.887,.096,.071,.083),(.945,.164,.112,.118),
        (1.012,.167,.116,.110),(1.092,.143,.095,.095),(1.180,.158,.107,.105),
        (1.284,.194,.132,.121),(1.354,.211,.127,.110),(1.406,.207,.090,.093),(1.463,.069,.055,.063)]:
    ring=[]
    for i in range(12):
        a=2*math.pi*i/12
        x=w*math.cos(a)
        y=(front if math.sin(a)<0 else back)*math.sin(a)
        if y<0:
            # 胸骨を浅くし、その左右の胸部に厚みを残して板状の正面を避ける。
            chest=math.exp(-((z-1.32)/.067)**2)
            y+=.016*chest*math.exp(-(x/.040)**2)
            y-=.012*chest*math.exp(-((abs(x)-.090)/.042)**2)
        ring.append((x,y,z))
    torso.append(ring)
loft('Torso',torso,'body')
loft('Neck',[ellipse(0,.005,1.433,.050,.055),ellipse(-.004,.002,1.487,.043,.049),
             ellipse(-.006,-.002,1.535,.046,.052)],'head')

head=[]
turn=math.radians(-8)
for z,w,front,back in [(1.522,.037,.046,.049),(1.550,.059,.073,.064),(1.593,.078,.081,.085),
        (1.652,.083,.079,.095),(1.712,.080,.077,.088),(1.756,.059,.057,.065),(1.777,.020,.023,.026)]:
    ring=[]
    for i in range(10):
        a=2*math.pi*i/10
        x=w*math.cos(a)
        y=(front if math.sin(a)<0 else back)*math.sin(a)
        # 顎と後頭部を分け、顔のない売り場用マネキンの頭部輪郭にする。
        ring.append((x*math.cos(turn)-y*math.sin(turn)-.006,x*math.sin(turn)+y*math.cos(turn)-.014,z))
    head.append(ring)
loft('Head',head,'head')

def tube(name,centers,widths,depths,n=8,region='limb'):
    """中心線に沿って断面を向け、肩・肘・指の屈曲を少ない面で維持する。"""
    rings=[]
    for i,center in enumerate(centers):
        tangent=Vector(centers[min(len(centers)-1,i+1)])-Vector(centers[max(0,i-1)])
        # 曲げ角で太さが変わらないよう、横方向の基準を単位長にそろえる。
        across=Vector((-tangent.z,0,tangent.x)).normalized()
        rings.append([tuple(Vector(center)+across*(math.cos(2*math.pi*j/n)*widths[i])+
                            Vector((0,math.sin(2*math.pi*j/n)*depths[i],0))) for j in range(n)])
    loft(name,rings,region)

tube('HangingArm',[(-.158,0,1.379),(-.222,0,1.357),(-.252,.002,1.264),(-.265,-.009,1.155),
                  (-.267,-.029,1.096),(-.258,-.051,1.005),(-.257,-.063,.946)],
     [.029,.063,.056,.037,.047,.035,.026],[.036,.065,.061,.041,.048,.037,.030])
tube('BentArm',[(.158,0,1.379),(.221,0,1.357),(.254,-.016,1.265),(.279,-.057,1.162),
               (.215,-.098,1.119),(.090,-.146,1.045),(-.052,-.174,.987)],
     [.029,.063,.055,.040,.047,.038,.027],[.036,.065,.060,.044,.051,.040,.030])

for side,label in [(-1,'Left'),(1,'Right')]:
    loft(label+'Leg',[ellipse(side*x,y,z,w,d) for x,y,z,w,d in [
        (.086,.001,.950,.074,.096),(.091,.001,.840,.082,.101),(.095,-.003,.671,.062,.082),
        (.100,-.015,.541,.046,.058),(.104,.006,.442,.050,.070),(.108,.019,.333,.055,.075),
        (.114,.010,.176,.034,.047),(.115,.003,.085,.030,.037)]],'limb')
    foot=[]
    for y,z,w,h in [(.052,.057,.030,.048),(-.009,.060,.042,.060),(-.131,.034,.052,.034),(-.192,.025,.034,.022)]:
        ring=[]
        for i in range(8):
            a=2*math.pi*i/8
            x=w*math.cos(a)
            # わずかな外向きの足先で、左右の棒が直立するような輪郭を避ける。
            angle=side*math.radians(6)
            ring.append((side*.115+x*math.cos(angle)-y*math.sin(angle),x*math.sin(angle)+y*math.cos(angle),z+h*math.sin(a)))
        foot.append(ring)
    loft(label+'Foot',foot,'limb')

def hand(name,wrist,direction):
    """掌から指を個別に伸ばし、親指と軽く曲げた四指を判別できるようにする。"""
    direction=Vector(direction).normalized()
    across=Vector((-direction.z,0,direction.x)).normalized()
    wrist=Vector(wrist)
    tube(name+'Palm',[tuple(wrist+direction*d) for d in [0,.033,.064]],
         [.025,.039,.034],[.027,.023,.016],n=6)
    for i,(offset,length,radius) in enumerate([(-.026,.054,.008),(-.008,.070,.009),(.011,.073,.009),(.028,.058,.008)]):
        base=wrist+direction*.058+across*offset
        # 指先の軽い屈曲で、平板なミトン状の手から自然な休止姿勢へ変える。
        centers=[tuple(base),tuple(base+direction*length*.55+Vector((0,.004,0))),
                 tuple(base+direction*length+Vector((0,.014,0)))]
        tube(name+'Finger'+str(i+1),centers,[radius,radius*.92,radius*.52],[radius*.9,radius*.85,radius*.50],n=4)
    base=wrist+direction*.021+across*.028
    tube(name+'Thumb',[tuple(base),tuple(base+across*.025+direction*.019),
                      tuple(base+across*.027+direction*.052+Vector((0,.010,0)))],
         [.013,.012,.007],[.012,.011,.006],n=4)

hand('HangingHand',(-.257,-.063,.946),(-.045,-.02,-1))
hand('BentHand',(-.052,-.174,.987),(-.73,-.06,-.68))


mesh=bpy.data.meshes.new('MannequinMesh_003')
mesh.from_pydata([tuple(v*S for v in p) for p in vertices],[],faces)
mesh.materials.append(mat)
uv=mesh.uv_layers.new(name='UVMap')
for polygon,coords,smooth in zip(mesh.polygons,face_uvs,smooth_faces):
    polygon.use_smooth=smooth
    for loop,coord in zip(polygon.loop_indices,coords):
        uv.data[loop].uv=coord
bm=bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
assert all(f.calc_area()>1e-12 for f in bm.faces)
bm.to_mesh(mesh)
bm.free()
mesh.update()
# Assimpが全スムーズ面のPOINT法線を省略しないよう、明示的な分割法線として出力する。
mesh.normals_split_custom_set([tuple(n.vector) for n in mesh.corner_normals])
# DirectXの描画経路は頂点色を画像へ乗算するため、黄ばみを同じ線形色で渡す。
colors=mesh.color_attributes.new(name='AgedOchre',type='FLOAT_COLOR',domain='POINT')
for value in colors.data:
    value.color=tint
obj=bpy.data.objects.new('GEO_Mannequin_003',mesh)
asset.objects.link(obj)
for name,indices in parts.items():
    group=obj.vertex_groups.new(name=name)
    group.add(indices,1,'REPLACE')
obj['height_design_m']=1.777
obj['scale_baked']=S
obj['front_direction']='Blender -Y / DirectX -Z'
# 今回はユーザーが増量を許可しているため、輪郭に必要な範囲で1000頂点以内に抑える。
assert len(mesh.vertices)<=1000

# 家具としての固定配置を想定し、表示メッシュと別の単純な箱で全身を覆う。
low=[min(p[a] for p in vertices) for a in range(3)]
high=[max(p[a] for p in vertices) for a in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((low[a]+high[a])*.5*S for a in range(3)))
col=bpy.context.object
col.name='COL_Mannequin_003'
col.dimensions=tuple((high[a]-low[a])*S for a in range(3))
bpy.ops.object.transform_apply(location=True,rotation=False,scale=True)
for collection in list(col.users_collection):
    collection.objects.unlink(col)
asset.objects.link(col)
col.hide_render=True
col.display_type='WIRE'

def export(target):
    """床面原点と相対画像参照を保ち、表示用と当たり判定を個別に出力する。"""
    bpy.ops.object.select_all(action='DESELECT')
    target.select_set(True)
    bpy.context.view_layer.objects.active=target
    bpy.ops.export_scene.fbx(filepath=str(OUT/(target.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False,colors_type='LINEAR')

export(obj)
export(col)
# FBXには画像と頂点色を別々に保持し、Blenderでは同じ乗算をノードで表示する。
mix=mat.node_tree.nodes.new('ShaderNodeMixRGB')
mix.name='AgedOchreTint'
mix.blend_type='MULTIPLY'
mix.inputs[0].default_value=1
mix.inputs[2].default_value=tint
mat.node_tree.links.new(tex.outputs['Color'],mix.inputs[1])
mat.node_tree.links.new(mix.outputs[0],shader.inputs['Base Color'])
col.hide_set(True)
bpy.ops.object.select_all(action='DESELECT')
obj.select_set(True)
bpy.context.view_layer.objects.active=obj
scene.world=bpy.data.worlds.new('MannequinPreviewWorld')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.085,.105,.115,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.45
target=Vector((0,0,2.60))

def aim(item):
    """頭から足先までの輪郭と左右の奥行きが分かる位置へ視線を合わせる。"""
    item.rotation_euler=(target-item.location).to_track_quat('-Z','Y').to_euler()

camera=bpy.data.objects.new('PREVIEW_Camera',bpy.data.cameras.new('PREVIEW_Camera'))
preview.objects.link(camera)
camera.location=(3.1,-14,4.1)
aim(camera)
camera.data.type='ORTHO'
camera.data.ortho_scale=6.4
scene.camera=camera
for name,pos,energy,size in [('Key',(-4,-5,8),950,5),('Fill',(5,-3,5),500,4),('Rim',(2,4,7),1100,4)]:
    data=bpy.data.lights.new('PREVIEW_'+name,'AREA')
    data.energy=energy
    data.size=size
    light=bpy.data.objects.new(data.name,data)
    preview.objects.link(light)
    light.location=pos
    aim(light)
ground_mesh=bpy.data.meshes.new('PREVIEW_GroundMesh')
ground_mesh.from_pydata([(-200,-200,-.005),(200,-200,-.005),(200,200,-.005),(-200,200,-.005)],[],[(0,1,2,3)])
ground=bpy.data.objects.new('PREVIEW_Ground',ground_mesh)
preview.objects.link(ground)
ground_mat=bpy.data.materials.new('PREVIEW_GroundMaterial')
ground_mat.diffuse_color=(.045,.058,.063,1)
ground.data.materials.append(ground_mat)
ground.hide_set(True)
scene.render.engine='CYCLES'
scene.cycles.samples=40
scene.cycles.use_denoising=True
scene.render.resolution_x=900
scene.render.resolution_y=1200
scene.render.resolution_percentage=100
scene.render.filepath=str(OUT/'preview_mannequin_v03.png')
scene.view_settings.view_transform='AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='MATERIAL'
            space.overlay.show_overlays=False
            space.region_3d.view_location=target
            space.region_3d.view_distance=8
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective='ORTHO'
stats={item.name:{'vertices':len(item.data.vertices),'polygon_corners':len(item.data.loops),
    'triangles':sum(len(p.vertices)-2 for p in item.data.polygons)} for item in (obj,col)}
image.pack()
image.filepath='//textures/T_Mannequin_003.png'
(OUT/'mannequin_manifest_v03.json').write_text(json.dumps({'stats':stats,'scale_baked':S,
    'design_bounds_xyz_m':[low,high],'height_design_m':1.777,'front':'Blender -Y / DirectX -Z',
    'origin_ja':'床面の両足中央','pose_ja':'片腕を腹部へ斜めに曲げ、反対の腕を下ろした立ち姿'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mannequin_v03.blend'))
bpy.ops.render.render(write_still=True)
print('MANNEQUIN_COMPLETE',json.dumps(stats))
