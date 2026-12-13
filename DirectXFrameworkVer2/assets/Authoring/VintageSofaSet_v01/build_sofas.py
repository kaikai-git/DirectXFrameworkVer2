"""古びた革張りの二人掛け・一人掛けを、共通の寸法基準と画像で作成する。"""
import bpy
import bmesh
import json
import math
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
S = json.loads((OUT.parent/'HouseDoor_v01/door_manifest_v01.json').read_text(encoding='utf8'))['scale_baked']
assert not (AUTHORING/'vintage_sofa_set_v01.blend').exists()
image = bpy.data.images.load(str(OUT/'textures/T_VintageSofa_001.png'),check_existing=False)
material = bpy.data.materials.new('MAT_VintageSofa_WornLeather_001')
material.use_nodes = True
shader = material.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value = .92
shader.inputs['Specular IOR Level'].default_value = .07
texture = material.node_tree.nodes.new('ShaderNodeTexImage')
texture.image = image
texture.interpolation = 'Closest'
material.node_tree.links.new(texture.outputs['Color'],shader.inputs['Base Color'])
world = bpy.data.worlds.new('SofaPreviewWorld')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (.065,.075,.09,1)
world.node_tree.nodes['Background'].inputs[1].default_value = .45

def uv_rect(points,region):
    """アトラスの境界を避け、隣接する木材や革の色が縫い目へ混ざることを防ぐ。"""
    bounds = {'plain':(.015,.015,.485,.485),'wood':(.515,.015,.985,.485),
              'cushion':(.007,.507,.493,.993),'double_back':(.507,.507,.993,.993)}
    u0,v0,u1,v1 = bounds[region]
    return [(u0+u*(u1-u0),v0+v*(v1-v0)) for u,v in points]

def make_sofa(label,width,seats):
    """共通の肘掛け・高さ・奥行きを保ち、人数に合わせて座面だけを分割する。"""
    scene = bpy.data.scenes.new('Sofa_'+label+'_v01')
    bpy.context.window.scene = scene
    scene.unit_settings.system = 'METRIC'
    geometry = bpy.data.collections.new('GEO_Sofa_'+label)
    collision = bpy.data.collections.new('COL_Sofa_'+label)
    scene.collection.children.link(geometry)
    scene.collection.children.link(collision)
    vertices,faces,uvs = [],[],[]

    def box(x0,x1,y0,y1,z0,z1,kind='plain',lean=0):
        """背もたれを後傾させる場合も8頂点に保ち、クッションの厚さを輪郭で示す。"""
        first = len(vertices)
        coordinates = [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),
                       (x0,y0+lean,z1),(x1,y0+lean,z1),(x1,y1+lean,z1),(x0,y1+lean,z1)]
        vertices.extend(tuple(c*S for c in v) for v in coordinates)
        polygons = [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
        for index,polygon in enumerate(polygons):
            faces.append(tuple(first+i for i in polygon))
            patch = 'wood' if kind == 'wood' else 'plain'
            if kind == 'seat' and index == 1:
                patch = 'cushion'
            if kind == 'back' and index == 2:
                patch = 'double_back' if seats == 2 else 'cushion'
            uvs.append(uv_rect([(0,0),(1,0),(1,1),(0,1)],patch))

    box(-width/2+.055,width/2-.055,-.32,.36,0,.105,'wood')
    box(-width/2+.025,width/2-.025,-.385,.37,.09,.30)
    # 下部から上部へ9cm後傾させて、背に体重を預けるソファーの輪郭を作る。
    box(-width/2+.055,width/2-.055,.185,.335,.285,.88,'back',.09)
    inner_width = width-.36
    cushion_width = inner_width/seats
    for seat in range(seats):
        left = -inner_width/2+seat*cushion_width
        # 座面の隙間を実形状で残し、二人掛けの中央が一枚の板に見えることを防ぐ。
        box(left+.007,left+cushion_width-.007,-.355,.205,.293,.435,'seat')
    for side in (-1,1):
        center = side*(width/2-.09)
        profile = [(-.09,.18),(.09,.18),(.09,.595),(.045,.65),(-.045,.65),(-.09,.595)]
        first = len(vertices)
        for y,rise in [(-.395,0),(.355,.065)]:
            for x,z in profile:
                # 肘掛け上部を面取りし、後ろへ高くなる形で背もたれへつなぐ。
                vertices.append(((center+x)*S,y*S,(z+(rise if z>.3 else 0))*S))
        faces.extend([tuple(first+i for i in range(6)),tuple(first+6+i for i in reversed(range(6)))])
        cap_uv = [((x+.09)/.18,(z-.18)/.47) for x,z in profile]
        uvs.extend([uv_rect(cap_uv,'plain'),uv_rect(list(reversed(cap_uv)),'plain')])
        for i in range(6):
            j = (i+1)%6
            faces.append((first+i,first+j,first+6+j,first+6+i))
            uvs.append(uv_rect([(0,0),(1,0),(1,1),(0,1)],'plain'))

    mesh = bpy.data.meshes.new('Sofa_'+label+'_Mesh')
    mesh.from_pydata(vertices,[],faces)
    mesh.update()
    uv = mesh.uv_layers.new(name='UVMap')
    for polygon,coords in zip(mesh.polygons,uvs):
        for index,coord in zip(polygon.loop_indices,coords):
            uv.data[index].uv = coord
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    assert all(edge.is_manifold for edge in bm.edges)
    assert all(face.calc_area()>1e-12 for face in bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    mesh.materials.append(material)
    obj = bpy.data.objects.new('GEO_Sofa_'+label+'_001',mesh)
    geometry.objects.link(obj)
    obj['stage_scale_baked'] = S
    obj['seats'] = seats
    obj['origin'] = '床面中央。Blender -Y / DirectX -Zが正面。'
    obj['design_dimensions_m'] = [width,.82,.88]
    bpy.ops.mesh.primitive_cube_add(size=1,location=(0,.015*S,.44*S))
    collider = bpy.context.object
    collider.name = 'COL_Sofa_'+label+'_001'
    collider.dimensions = (width*S,.82*S,.88*S)
    # 当たり判定も床面原点に統一し、FBXを同じTransformで重ねられるようにする。
    bpy.ops.object.transform_apply(location=True,rotation=False,scale=True)
    for collection in list(collider.users_collection):
        collection.objects.unlink(collider)
    collision.objects.link(collider)
    collider.hide_render = True
    collider.display_type = 'WIRE'
    return scene,obj,collider

def export(obj):
    """面とUVの境界以外で頂点が増えないよう、多角形を保持してFBXへ渡す。"""
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,
        object_types={'MESH'},axis_forward='-Z',axis_up='Y',apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',use_triangles=False,path_mode='RELATIVE',
        embed_textures=False,bake_anim=False,add_leaf_bones=False)

def point_at(obj,target):
    """前面・座面・片側面を一度に見せる位置へカメラと照明を向ける。"""
    obj.rotation_euler = (Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()

def add_preview(scene,scale=1,target=(0,0,1.2)):
    """書き出し対象に含まれない撮影用カメラと柔らかい照明を配置する。"""
    scene.world = world
    collection = bpy.data.collections.new('PREVIEW_'+scene.name)
    scene.collection.children.link(collection)
    camera = bpy.data.objects.new('PREVIEW_Camera_'+scene.name,bpy.data.cameras.new('SofaCamera'))
    collection.objects.link(camera)
    camera.location = Vector(target)+Vector((5,-8,4.3))*scale
    point_at(camera,target)
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = 6.4*scale
    scene.camera = camera
    for name,position,power,size in [('Key',(-3,-5,7),1000,5),('Fill',(5,-1,4),450,4),('Rim',(0,4,5),700,3)]:
        data = bpy.data.lights.new(name,'AREA')
        data.energy = power*scale*scale
        data.size = size*scale
        light = bpy.data.objects.new('PREVIEW_'+name,data)
        collection.objects.link(light)
        light.location = Vector(target)+Vector(position)*scale
        point_at(light,target)
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.view_settings.view_transform = 'AgX'

stats = {}
models = []
for label,width,seats in [('TwoSeat',1.62,2),('OneSeat',.96,1)]:
    scene,obj,collider = make_sofa(label,width,seats)
    for item in (obj,collider):
        export(item)
        stats[item.name] = {'vertices':len(item.data.vertices),
            'triangles':sum(len(p.vertices)-2 for p in item.data.polygons),
            'dimensions_blender':list(item.dimensions)}
    assert len(obj.data.vertices)<=200
    collider.hide_set(True)
    add_preview(scene,1 if seats==2 else .95)
    scene.render.filepath = str(OUT/('preview_sofa_'+label.lower()+'_v01.png'))
    models.append((scene,obj,collider))

pair = bpy.data.scenes.new('PREVIEW_SofaSet_v01')
bpy.context.window.scene = pair
for (scene,obj,collider),offset in zip(models,(-2.5,2.5)):
    copy = obj.copy()
    pair.collection.objects.link(copy)
    copy.location.x = offset
add_preview(pair,1.65,target=(0,0,1.1))
pair.camera.location = (6,-15,8)
point_at(pair.camera,(0,0,1.1))
pair.camera.data.ortho_scale = 10.9
pair.render.resolution_x = 1600
pair.render.resolution_y = 950
pair.render.filepath = str(OUT/'preview_sofa_set_v01.png')
image.pack()
# 個別ファイルには当該ソファーのシーンだけを含め、単体でも編集できるようにする。
for scene,obj,collider in models:
    filename = 'sofa_two_seat_v01.blend' if obj['seats']==2 else 'sofa_one_seat_v01.blend'
    bpy.data.libraries.write(str(AUTHORING/filename),{scene},path_remap='RELATIVE_ALL',fake_user=True,compress=True)
(OUT/'sofa_manifest_v01.json').write_text(json.dumps({'scale_baked':S,'stats':stats,
    'texture':'textures/T_VintageSofa_001.png','origin':'床面中央','front':'Blender -Y / DirectX -Z'},
    ensure_ascii=False,indent=2),encoding='utf8')
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.type = 'MATERIAL'
        space.overlay.show_overlays = False
        space.region_3d.view_location = (0,0,1.1)
        space.region_3d.view_distance = 12
        space.region_3d.view_rotation = pair.camera.rotation_euler.to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'vintage_sofa_set_v01.blend'))
print(json.dumps(stats))
