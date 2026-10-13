"""汚れた等身大マネキンを、書き出し後も200頂点以内で制作する。"""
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
scene.name='Mannequin_v01'
scene.unit_settings.system='METRIC'
asset=bpy.data.collections.new('Mannequin_ASSET')
preview=bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
image=bpy.data.images.load(str(OUT/'textures/T_Mannequin_001.png'))
mat=bpy.data.materials.new('MAT_Mannequin_AgedIvory_001')
mat.use_nodes=True
shader=mat.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value=.9
shader.inputs['Specular IOR Level'].default_value=.12
tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=image
tex.interpolation='Closest'
mat.node_tree.links.new(tex.outputs['Color'],shader.inputs['Base Color'])
regions={'body':(.025,.475,.525,.975),'head':(.525,.975,.525,.975),'limb':(.025,.475,.025,.475)}
vertices,faces,face_uvs,smooth_faces=[],[],[],[]
parts={}

def face(indices,coords,region,smooth=False):
    """素材別の余白内へUVを収め、頭や手足に別の素材がにじまないようにする。"""
    faces.append(tuple(indices))
    a,b,c,d=regions[region]
    face_uvs.append([(a+u*(b-a),c+v*(d-c)) for u,v in coords])
    smooth_faces.append(smooth)

def loft(name,rings,region,cap_bottom=True,cap_top=False,smooth=False,levels=None):
    """最小限の断面をつないで輪郭を作り、接続先に隠れる端面を省く。"""
    start=len(vertices)
    count=len(rings[0])
    for ring in rings:
        vertices.extend(ring)
    parts[name]=list(range(start,len(vertices)))
    if levels is None:
        levels=[i/(len(rings)-1) for i in range(len(rings))]
    for ring in range(len(rings)-1):
        for i in range(count):
            j=(i+1)%count
            # 関節の高さと画像内の黒い帯を対応させ、追加ポリゴンを使わず継ぎ目を表す。
            face([start+ring*count+i,start+ring*count+j,start+(ring+1)*count+j,start+(ring+1)*count+i],
                 [(i/count,levels[ring]),((i+1)/count,levels[ring]),((i+1)/count,levels[ring+1]),(i/count,levels[ring+1])],region,smooth)
    cap_uv=[(.5+.42*math.cos(2*math.pi*i/count),.5+.42*math.sin(2*math.pi*i/count)) for i in range(count)]
    if cap_bottom:
        face([start+i for i in reversed(range(count))],list(reversed(cap_uv)),region,smooth)
    if cap_top:
        face([start+(len(rings)-1)*count+i for i in range(count)],cap_uv,region,smooth)

def triangle_ring(x,y,z,width,front,back):
    """正面に幅を持つ三角断面で、少ない面数でも左右の人型シルエットを保つ。"""
    return [(x-width,y-front,z),(x+width,y-front,z),(x,y+back,z)]

# 肩・腰・骨盤の三段だけで胴体のくびれを作り、四肢へ頂点予算を残す。
loft('Torso',[
    triangle_ring(0,0,.965,.171,.083,.115),
    triangle_ring(0,0,1.14,.116,.068,.09),
    triangle_ring(0,0,1.435,.233,.09,.115)],'body',cap_top=True)

# 頭の下端を首として細くし、肩へ差し込む。丸みは法線でつなぎ、輪郭は角を残す。
head=[]
turn=math.radians(-9)
for z,width,depth in [(1.426,.038,.043),(1.645,.084,.078),(1.765,.056,.053)]:
    ring=[]
    for x,y in [(-width,-depth),(width,-depth),(width,depth),(-width,depth)]:
        # 首の中心を軸に少し向きを変え、正面に固定された機械的な姿勢を避ける。
        ring.append((x*math.cos(turn)-y*math.sin(turn),x*math.sin(turn)+y*math.cos(turn)-.01,z))
    head.append(ring)
loft('Head',head,'head',cap_bottom=False,cap_top=True,smooth=True)

for side,label in [(-1,'Left'),(1,'Right')]:
    # 肘でわずかに外へ開き、手先は内へ戻すことで胴体との隙間を読みやすくする。
    loft(label+'Arm',[
        triangle_ring(side*.301,-.026 if side<0 else -.010,.875,.026,.035,.026),
        triangle_ring(side*.312,-.003,1.145,.036,.041,.038),
        triangle_ring(side*.231,0,1.413,.051,.053,.050)],'limb',levels=[0,.5,1])
    # 足先だけ前へ伸ばし、脚を棒で終わらせず床に接する足の輪郭を作る。
    loft(label+'Leg',[
        triangle_ring(side*.106,0,0,.048,.174,.047),
        triangle_ring(side*.106,0,.105,.031,.040,.040),
        triangle_ring(side*.104,0,.535,.051,.057,.059),
        triangle_ring(side*.096,0,.975,.073,.078,.081)],'limb',levels=[0,.12,.5,1])

mesh=bpy.data.meshes.new('MannequinMesh_001')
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
obj=bpy.data.objects.new('GEO_Mannequin_001',mesh)
asset.objects.link(obj)
for name,indices in parts.items():
    group=obj.vertex_groups.new(name=name)
    group.add(indices,1,'REPLACE')
obj['height_design_m']=1.765
obj['scale_baked']=S
obj['front_direction']='Blender -Y / DirectX -Z'
assert len(mesh.loops)==198, len(mesh.loops)
assert len(mesh.vertices)<=200

# 家具としての固定配置を想定し、表示メッシュと別の単純な箱で全身を覆う。
low=[min(p[a] for p in vertices) for a in range(3)]
high=[max(p[a] for p in vertices) for a in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((low[a]+high[a])*.5*S for a in range(3)))
col=bpy.context.object
col.name='COL_Mannequin_001'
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
        use_triangles=False,path_mode='RELATIVE',embed_textures=False,bake_anim=False,add_leaf_bones=False)

export(obj)
export(col)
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
camera.location=(5.4,-12,5.0)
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
scene.render.filepath=str(OUT/'preview_mannequin_v01.png')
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
image.filepath='//textures/T_Mannequin_001.png'
(OUT/'mannequin_manifest_v01.json').write_text(json.dumps({'stats':stats,'scale_baked':S,
    'design_bounds_xyz_m':[low,high],'height_design_m':1.765,'front':'Blender -Y / DirectX -Z',
    'origin_ja':'床面の両足中央','pose_ja':'腕を下ろした静止立ち姿'},ensure_ascii=False,indent=2),encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'mannequin_v01.blend'))
bpy.ops.render.render(write_still=True)
print('MANNEQUIN_COMPLETE',json.dumps(stats))
