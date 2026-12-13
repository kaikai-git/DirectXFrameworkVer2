"""ユーザーの頂点数緩和に合わせ、輪郭と手足を作り込んだマネキン。"""
import bpy
import bmesh
import math
import json
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'Mannequin'
S=2.9806246757507324
assert bpy.app.background, '既存の編集内容を保護するため別プロセスで実行する。'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.name='Mannequin_v04'
scene.unit_settings.system='METRIC'
asset=bpy.data.collections.new('Mannequin_ASSET')
preview=bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
image=bpy.data.images.load(str(OUT/'textures/T_Mannequin.png'))
mat=bpy.data.materials.new('MAT_Mannequin_AgedIvory_004')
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

"""細身の比率へ修正し、肩・首・骨盤を共有頂点で連続させる。"""

def ring(points,name):
    """断面の頂点番号を保持し、後続の部位と同じ頂点で接続する。"""
    indices=list(range(len(vertices),len(vertices)+len(points)))
    vertices.extend(points)
    parts.setdefault(name,[]).extend(indices)
    return indices

def bridge(first,second,region,v0=0,v1=1):
    """二つの開口を共有辺でつなぎ、独立した筒の継ぎ目をなくす。"""
    assert len(first)==len(second)
    n=len(first)
    for i in range(n):
        j=(i+1)%n
        face([first[i],first[j],second[j],second[i]],
             [(i/n,v0),((i+1)/n,v0),((i+1)/n,v1),(i/n,v1)],region,True)

def cap(indices,region):
    """指先と頭頂など、外へ露出する末端だけを閉じる。"""
    n=len(indices)
    face(indices,[(.5+.42*math.cos(2*math.pi*i/n),.5+.42*math.sin(2*math.pi*i/n)) for i in range(n)],region,True)

def ellipse(x,y,z,w,front,back=None,n=16,side=1):
    """前後の厚みを分け、胸・腹・後頭部を同じ円柱にしない。"""
    back=front if back is None else back
    return [(x+side*w*math.cos(2*math.pi*i/n),
             y+(front if math.sin(2*math.pi*i/n)<0 else back)*math.sin(2*math.pi*i/n),z) for i in range(n)]

torso=[]
specs=[(.954,.150,.101,.106),(1.018,.147,.097,.096),(1.105,.127,.084,.088),
       (1.216,.141,.106,.099),(1.331,.157,.105,.094),(1.387,.159,.087,.086),
       (1.432,.153,.068,.075),(1.476,.049,.045,.049)]
for z,w,front,back in specs:
    points=ellipse(0,0,z,w,front,back)
    shaped=[]
    for x,y,height in points:
        if y<0:
            # 胸部の厚みを控えめに左右へ分け、胸骨を浅く落とす。
            strength=math.exp(-((z-1.315)/.071)**2)
            y+=.010*strength*math.exp(-(x/.031)**2)
            y-=.010*strength*math.exp(-((abs(x)-.067)/.030)**2)
        shaped.append((x,y,height))
    torso.append(ring(shaped,'Torso'))
for k in range(len(torso)-1):
    for i in range(16):
        # 左右の脇から肩に開口を残し、上腕をここへ直接接続する。
        if k in (4,5) and i in (14,15,0,1,6,7,8,9):
            continue
        j=(i+1)%16
        face([torso[k][i],torso[k][j],torso[k+1][j],torso[k+1][i]],
             [(i/16,k/7),((i+1)/16,k/7),((i+1)/16,(k+1)/7),(i/16,(k+1)/7)],'body',True)

# 首の下端は胸の頂点を使うため、円柱を差し込んだような境界が出ない。
previous=torso[-1]
for k,(z,w,f,b,y) in enumerate([(1.501,.039,.044,.047,.003),(1.537,.041,.048,.049,.002)]):
    current=ring(ellipse(-.003,y,z,w,f,b),'Neck')
    bridge(previous,current,'head',k*.05,(k+1)*.05)
    previous=current
turn=math.radians(-7)
for k,(z,w,front,back) in enumerate([(1.544,.043,.055,.051),(1.567,.063,.076,.064),(1.603,.077,.080,.083),
        (1.655,.082,.078,.095),(1.710,.079,.076,.088),(1.754,.058,.057,.065),(1.777,.020,.023,.026)]):
    points=[(x*math.cos(turn)-y*math.sin(turn)-.003,x*math.sin(turn)+y*math.cos(turn)-.010,z)
            for x,y,z in ellipse(0,0,z,w,front,back)]
    current=ring(points,'Head')
    bridge(previous,current,'head',.10+.90*k/7,.10+.90*(k+1)/7)
    previous=current
cap(previous,'head')

def tube(name,centers,widths,depths,side=1,n=12,attach=None,close=True):
    """中心線の向きに断面を合わせ、肩・肘・手首の厚みを連続して変える。"""
    previous=attach
    for k,center in enumerate(centers):
        tangent=Vector(centers[min(k+1,len(centers)-1)])-Vector(centers[max(k-1,0)])
        # 左右で断面の始点を外側へそろえ、脇の開口と上腕がねじれずにつながるようにする。
        across=Vector((-tangent.z*side,0,tangent.x*side)).normalized()
        points=[tuple(Vector(center)+across*(math.cos(2*math.pi*i/n)*widths[k])+
                      Vector((0,math.sin(2*math.pi*i/n)*depths[k],0))) for i in range(n)]
        current=ring(points,name)
        if previous is not None:
            bridge(previous,current,'limb',k/len(centers),(k+1)/len(centers))
        else:
            cap(current,'limb')
        previous=current
    if close:
        cap(previous,'limb')
    return previous

def shoulder_socket(side):
    """肩の上辺から脇の下までの境界を、上腕と同じ周回順に並べる。"""
    sequence=[(6,0),(6,1),(6,2),(5,2),(4,2),(4,1),(4,0),(4,15),(4,14),(5,14),(6,14),(6,15)]
    return [torso[k][i if side>0 else (8-i)%16] for k,i in sequence]

left_centers=[(-.180,0,1.405),(-.185,.002,1.345),(-.189,.003,1.261),(-.196,-.005,1.161),
              (-.194,-.023,1.098),(-.190,-.044,.990),(-.187,-.060,.897)]
right_centers=[(.180,0,1.405),(.187,.001,1.343),(.197,-.004,1.237),(.210,-.031,1.115),
               (.151,-.065,1.085),(.069,-.105,1.043),(-.022,-.148,.998)]
wrists=[]
for name,side,centers in [('HangingArm',-1,left_centers),('BentArm',1,right_centers)]:
    end=tube(name,centers,[.043,.046,.042,.031,.037,.029,.021],
             [.050,.049,.045,.034,.039,.030,.025],side=side,attach=shoulder_socket(side),close=False)
    wrists.append((name,side,centers,end))

# 左右の脚の内側が三つの股下頂点を共有し、骨盤から太ももへ一続きになる。
crotch=ring([(0,.047,.886),(0,0,.871),(0,-.048,.891)],'Pelvis')
for side,name in [(1,'RightLeg'),(-1,'LeftLeg')]:
    base=[torso[0][i] for i in ([0,1,2,3,4] if side>0 else [8,7,6,5,4])]
    base+=crotch
    base += [torso[0][i] for i in ([12,13,14,15] if side>0 else [12,11,10,9])]
    for k,(x,y,z,w,f,b) in enumerate([
            (.073,0,.869,.073,.096,.098),(.078,.004,.756,.066,.088,.087),
            (.083,-.003,.630,.051,.068,.069),(.087,-.013,.534,.039,.052,.050),
            (.090,.004,.454,.042,.058,.063),(.093,.018,.347,.046,.063,.070),
            (.096,.013,.220,.034,.047,.048),(.098,.010,.113,.026,.035,.038),
            (.098,-.025,.065,.034,.080,.063),(.098,-.066,.023,.045,.126,.100),
            (.098,-.066,0,.044,.124,.099)]):
        current=ring(ellipse(side*x,y,z,w,f,b,n=12,side=side),name)
        bridge(base,current,'limb',k/11,(k+1)/11)
        base=current
    cap(base,'limb')

for name,side,centers,wrist_loop in wrists:
    wrist=Vector(centers[-1])
    direction=(wrist-Vector(centers[-2])).normalized()
    across=Vector((-direction.z*side,0,direction.x*side)).normalized()
    palm=[]
    for distance,width,depth in [(.032,.033,.020),(.076,.032,.014)]:
        center=wrist+direction*distance
        current=ring([tuple(center+across*(width*math.cos(2*math.pi*j/12))+
                           Vector((0,depth*math.sin(2*math.pi*j/12),0))) for j in range(12)],name+'Palm')
        bridge(wrist_loop,current,'limb')
        wrist_loop=current
    cap(wrist_loop,'limb')
    for i,(offset,length,radius) in enumerate([(-.024,.061,.0075),(-.008,.075,.008),(.009,.078,.008),(.025,.065,.007)]):
        base=wrist+direction*.069+across*offset
        tube(name+'Finger'+str(i+1),[tuple(base),tuple(base+direction*length*.53+Vector((0,.004,0))),
                                   tuple(base+direction*length+Vector((0,.012,0)))],
             [radius,radius*.90,radius*.52],[radius*.9,radius*.85,radius*.50],side=side,n=4)
    thumb_side=-1 if side<0 else 1
    base=wrist+direction*.021+across*(.025*thumb_side)
    tube(name+'Thumb',[tuple(base),tuple(base+across*(.015*thumb_side)+direction*.024+Vector((0,.008,0))),
                      tuple(base+across*(.017*thumb_side)+direction*.054+Vector((0,.016,0)))],
         [.011,.010,.0065],[.010,.009,.006],side=side,n=4)

# 肩の開口内に残った未使用断面点を除き、実際に使う頂点だけを数える。
used=sorted({v for f in faces for v in f})
mapping={v:i for i,v in enumerate(used)}
vertices[:]=[vertices[i] for i in used]
faces[:]=[tuple(mapping[i] for i in f) for f in faces]
for name,indices in parts.items():
    parts[name]=[mapping[i] for i in indices if i in mapping]

# 肩の開口から上腕への曲率だけを緩め、接続輪郭に現れる局所的なくぼみを取り除く。
neighbors=[set() for _ in vertices]
for polygon in faces:
    for i,index in enumerate(polygon):
        other=polygon[(i+1)%len(polygon)]
        neighbors[index].add(other)
        neighbors[other].add(index)
weights=[.48*math.exp(-((z-1.388)/.066)**4) if abs(x)>.080 and 1.285<z<1.465 else 0 for x,y,z in vertices]
for _ in range(4):
    previous=[Vector(v) for v in vertices]
    for i,weight in enumerate(weights):
        if weight:
            average=sum((previous[j] for j in neighbors[i]),Vector())/len(neighbors[i])
            vertices[i]=tuple(previous[i].lerp(average,weight))


mesh=bpy.data.meshes.new('MannequinMesh_004')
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
assert all(e.is_manifold for e in bm.edges), '接続部または末端に開いた境界があります。'
topology={'boundary_edges':sum(e.is_boundary for e in bm.edges),'nonmanifold_edges':sum(not e.is_manifold for e in bm.edges)}
bm.to_mesh(mesh)
bm.free()
mesh.update()
# Assimpが全スムーズ面のPOINT法線を省略しないよう、明示的な分割法線として出力する。
mesh.normals_split_custom_set([tuple(n.vector) for n in mesh.corner_normals])
# DirectXの描画経路は頂点色を画像へ乗算するため、黄ばみを同じ線形色で渡す。
colors=mesh.color_attributes.new(name='AgedOchre',type='FLOAT_COLOR',domain='POINT')
for value in colors.data:
    value.color=tint
obj=bpy.data.objects.new('GEO_Mannequin_004',mesh)
asset.objects.link(obj)
for name,indices in parts.items():
    group=obj.vertex_groups.new(name=name)
    group.add(indices,1,'REPLACE')
obj['height_design_m']=1.777
obj['scale_baked']=S
obj['front_direction']='Blender -Y / DirectX -Z'
# 今回はユーザーが増量を許可しているため、輪郭に必要な範囲で1100頂点以内に抑える。
assert len(mesh.vertices)<=1100

# 家具としての固定配置を想定し、表示メッシュと別の単純な箱で全身を覆う。
low=[min(p[a] for p in vertices) for a in range(3)]
high=[max(p[a] for p in vertices) for a in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((low[a]+high[a])*.5*S for a in range(3)))
col=bpy.context.object
col.name='COL_Mannequin_004'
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
    bpy.ops.export_scene.fbx(filepath=str(OUT/(target.name.removesuffix('_004')+'.fbx')),use_selection=True,object_types={'MESH'},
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
camera.location=(3.1,-14,3.5)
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
scene.render.filepath=str(OUT/'preview_mannequin.png')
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
image.filepath='//textures/T_Mannequin_004.png'
(OUT/'mannequin_manifest.json').write_text(json.dumps({'stats':stats,'topology':topology,'scale_baked':S,
    'design_bounds_xyz_m':[low,high],'height_design_m':1.777,'front':'Blender -Y / DirectX -Z',
    'origin_ja':'床面の両足中央','pose_ja':'片腕を腹部へ斜めに曲げ、反対の腕を下ろした立ち姿'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'mannequin_v04.blend'))
bpy.ops.render.render(write_still=True)
print('MANNEQUIN_COMPLETE',json.dumps(stats))

clay=bpy.data.materials.new('QA_Clay')
clay.use_nodes=True
clay.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.42,.42,.42,1)
clay.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.8
original=mesh.materials[0]
mesh.materials[0]=clay
camera.location=(0,-14,2.60)
aim(camera)
scene.render.filepath=str(OUT/'qa_front_clay.png')
bpy.ops.render.render(write_still=True)
mesh.materials[0]=original
