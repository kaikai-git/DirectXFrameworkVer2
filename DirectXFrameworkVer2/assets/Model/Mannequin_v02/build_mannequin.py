"""汚れた等身大マネキンを、表示用の実頂点を200以内で制作する。"""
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
scene.name='Mannequin_v02'
scene.unit_settings.system='METRIC'
asset=bpy.data.collections.new('Mannequin_ASSET')
preview=bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
image=bpy.data.images.load(str(OUT/'textures/T_Mannequin_002.png'))
mat=bpy.data.materials.new('MAT_Mannequin_AgedIvory_002')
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

def ellipse(x,y,z,width,depth,n=6):
    """楕円断面で正面の幅と奥行きを分け、人体の輪郭を少ない頂点で表す。"""
    return [(x+width*math.cos(2*math.pi*i/n),y+depth*math.sin(2*math.pi*i/n),z) for i in range(n)]

loft('Torso',[ellipse(0,0,z,w,d,8) for z,w,d in [
    (.923,.168,.115),(1.078,.146,.097),(1.292,.207,.129),(1.404,.221,.10),(1.465,.080,.065)]],'body')
loft('Neck',[ellipse(0,0,1.444,.043,.049),ellipse(-.005,-.006,1.548,.044,.053)],'head')
head=[]
turn=math.radians(-8)
for z,w,d in [(1.534,.048,.065),(1.590,.078,.088),(1.704,.088,.098),(1.777,.051,.060)]:
    head.append([(x*math.cos(turn)-y*math.sin(turn)-.005,x*math.sin(turn)+y*math.cos(turn)-.013,z)
                 for x,y,z in ellipse(0,0,z,w,d)])
loft('Head',head,'head')

def arm(name,centers,widths,depths):
    """肘の折れと手首の絞りを独立した断面にし、腹部に添えた手までつなぐ。"""
    rings=[]
    for i,center in enumerate(centers):
        tangent=Vector(centers[min(len(centers)-1,i+1)])-Vector(centers[max(0,i-1)])
        # 腕の向きに合わせた単位軸を使い、曲げても断面の太さを一定に保つ。
        across=Vector((-tangent.z,0,tangent.x)).normalized()
        rings.append([tuple(Vector(center)+across*(math.cos(2*math.pi*j/6)*widths[i])+
                            Vector((0,math.sin(2*math.pi*j/6)*depths[i],0))) for j in range(6)])
    loft(name,rings,'limb',cap_bottom=True)

arm('HangingArm',[(-.205,0,1.405),(-.271,-.002,1.151),(-.258,-.056,.951),(-.269,-.068,.898),(-.275,-.078,.831)],
    [.063,.044,.027,.040,.025],[.075,.056,.035,.028,.015])
arm('BentArm',[(.205,0,1.405),(.284,-.061,1.146),(-.050,-.174,.987),(-.101,-.185,.944),(-.168,-.180,.895)],
    [.063,.047,.028,.041,.024],[.075,.056,.035,.028,.016])
for side,label in [(-1,'Left'),(1,'Right')]:
    loft(label+'Leg',[
        ellipse(side*.083,0,.948,.086,.107),
        ellipse(side*.098,-.007,.535,.052,.071),
        ellipse(side*.108,.008,.267,.048,.068),
        ellipse(side*.114,.003,.093,.034,.046),
        ellipse(side*.115,-.068,0,.051,.139)],'limb',cap_bottom=False)

mesh=bpy.data.meshes.new('MannequinMesh_002')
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
obj=bpy.data.objects.new('GEO_Mannequin_002',mesh)
asset.objects.link(obj)
for name,indices in parts.items():
    group=obj.vertex_groups.new(name=name)
    group.add(indices,1,'REPLACE')
obj['height_design_m']=1.777
obj['scale_baked']=S
obj['front_direction']='Blender -Y / DirectX -Z'
assert len(mesh.vertices)==196, len(mesh.vertices)
assert len(mesh.vertices)<=200

# 家具としての固定配置を想定し、表示メッシュと別の単純な箱で全身を覆う。
low=[min(p[a] for p in vertices) for a in range(3)]
high=[max(p[a] for p in vertices) for a in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((low[a]+high[a])*.5*S for a in range(3)))
col=bpy.context.object
col.name='COL_Mannequin_002'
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
scene.render.filepath=str(OUT/'preview_mannequin_v02.png')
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
image.filepath='//textures/T_Mannequin_002.png'
(OUT/'mannequin_manifest_v02.json').write_text(json.dumps({'stats':stats,'scale_baked':S,
    'design_bounds_xyz_m':[low,high],'height_design_m':1.777,'front':'Blender -Y / DirectX -Z',
    'origin_ja':'床面の両足中央','pose_ja':'片腕を腹部へ斜めに曲げ、反対の腕を下ろした立ち姿'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mannequin_v02.blend'))
bpy.ops.render.render(write_still=True)
print('MANNEQUIN_COMPLETE',json.dumps(stats))
