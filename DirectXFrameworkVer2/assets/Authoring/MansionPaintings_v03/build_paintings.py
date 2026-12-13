"""洋館の壁掛け絵画を背面中央原点の個別FBXとして出力する。"""
from pathlib import Path
import bpy
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
SCALE = 2.9806246757507324
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'

# 開口寸法、額幅、外から内へ向かう断面（額幅の比率、壁からの距離）を作品ごとに指定する。
paintings = [
    ('Portrait', .60, .80, .085, [(0,.032),(.08,.044),(.22,.046),(.30,.038),
                                     (.65,.029),(.77,.035),(.90,.032),(1,.018)]),
    ('Landscape', .99, .66, .061, [(0,.032),(.12,.036),(.25,.035),(.32,.024),
                                     (.68,.022),(.78,.032),(.92,.030),(1,.016)]),
    ('StillLife', .49, .49, .050, [(0,.026),(.15,.032),(.30,.028),(.54,.022),
                                    (.67,.028),(.79,.029),(.92,.024),(1,.014)]),
]


def make_mesh(name, width, height, border, profile, mat, collider=False):
    vertices, faces, uv_faces = [], [], []
    def ring(inset, depth):
        x = (width/2 + border-inset)*SCALE
        z = (height/2 + border-inset)*SCALE
        first = len(vertices)
        vertices.extend([(sx*x,-depth*SCALE,sz*z) for sx,sz in [(-1,-1),(1,-1),(1,1),(-1,1)]])
        return list(range(first,first+4))

    def face(indices, uvs):
        faces.append(indices)
        uv_faces.append(uvs)

    back_uv = [(.005,.005),(.995,.005),(.995,.118),(.005,.118)]
    prev = ring(0,0)
    face(prev[::-1], back_uv)
    previous_fraction = 0
    for index,(fraction,depth) in enumerate(profile):
        nxt = ring(fraction*border,depth)
        for i in range(4):
            j = (i+1)%4
            # 四隅は留め継ぎにし、彫刻模様が各辺の長手方向に沿うように展開する。
            length = (width if i%2==0 else height)+2*border
            def rail_uv(t):
                edge = .004+t*border/length*.992
                v = .248-.121*t
                return [(edge,v),(1-edge,v)]
            outer = rail_uv(previous_fraction)
            inner = rail_uv(fraction)
            face([prev[i],prev[j],nxt[j],nxt[i]],back_uv if index==0 else outer+inner[::-1])
        prev, previous_fraction = nxt,fraction
    face(prev,back_uv if collider else [(.001,.251),(.999,.251),(.999,.999),(.001,.999)])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    assert not mesh.validate()
    mesh.update()
    mesh.materials.append(mat)
    uv = mesh.uv_layers.new(name='UVMap')
    for poly,coords in zip(mesh.polygons,uv_faces):
        for loop,coord in zip(poly.loop_indices,coords):
            uv.data[loop].uv = coord
    assert len(mesh.loops)<=200
    obj = bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    return obj


def export(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,
                             object_types={'MESH'},axis_forward='-Z',axis_up='Y',
                             apply_scale_options='FBX_SCALE_UNITS',path_mode='RELATIVE',
                             bake_anim=False,add_leaf_bones=False)
    print(obj.name, 'Blender vertices', len(obj.data.vertices), 'corners',len(obj.data.loops))


visible = []
for key,w,h,border,profile in paintings:
    label = 'Painting'+key+'_003'
    art = bpy.data.images.load(str(OUT/'textures'/('T_'+label+'.png')))
    mat = bpy.data.materials.new('MAT_'+label)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = .86
    shader.inputs['Specular IOR Level'].default_value = .13
    sampler = mat.node_tree.nodes.new('ShaderNodeTexImage')
    sampler.image = art
    sampler.interpolation = 'Closest'
    mat.node_tree.links.new(sampler.outputs['Color'],shader.inputs['Base Color'])
    geo = make_mesh('GEO_'+label,w,h,border,profile,mat)
    col = make_mesh('COL_'+label,w,h,border,[(0,max(d for t,d in profile))],mat,True)
    export(geo)
    export(col)
    col.display_type = 'WIRE'
    col.hide_render = True
    col.hide_set(True)
    art.pack()
    art.filepath = '//textures/T_'+label+'.png'
    visible.append((geo,col))

# 個別FBXの原点は壁面中央に保ち、制作ファイルでは比較しやすい間隔で並べる。
for (geo,col),x in zip(visible,[-1.14,-.055,.94]):
    geo.location.x = col.location.x = x*SCALE
studio = bpy.data.collections.new('Preview')
scene.collection.children.link(studio)
def studio_object(name,data):
    obj = bpy.data.objects.new(name,data)
    studio.objects.link(obj)
    obj.hide_set(True)
    return obj

wall = bpy.data.meshes.new('Wall')
wall.from_pydata([(-30,.005,-15),(30,.005,-15),(30,.005,15),(-30,.005,15)],[],[(0,1,2,3)])
studio_object('Preview wall',wall)
wallmat = bpy.data.materials.new('Muted olive plaster')
wallmat.diffuse_color = (.062,.074,.062,1)
wall.materials.append(wallmat)
scene.world = bpy.data.worlds.new('Gallery')
scene.world.use_nodes = True
bg = scene.world.node_tree.nodes['Background']
bg.inputs[0].default_value = (.36,.37,.32,1)
bg.inputs[1].default_value = .65
target = Vector((-.38,0,0))
camera = studio_object('Preview camera',bpy.data.cameras.new('Gallery lens'))
camera.location = (-.38,-13,.35)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 9.25
scene.camera = camera
for name,pos,energy,size in [('Window',(-3,-5,4),650,5),('Fill',(3,-4,1),350,4)]:
    light = bpy.data.lights.new(name,'AREA')
    light.energy,light.size = energy,size
    obj = studio_object(name,light)
    obj.location = pos
    obj.rotation_euler = (target-obj.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active = visible[0][0]
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space = area.spaces.active
            space.shading.type='SOLID'
            space.shading.color_type='TEXTURE'
            space.overlay.show_overlays=False
            space.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
            space.region_3d.view_location=target
            space.region_3d.view_distance=12
            space.region_3d.view_perspective='ORTHO'
scene.render.engine='CYCLES'
scene.cycles.samples=20
scene.cycles.use_denoising=True
scene.render.resolution_x,scene.render.resolution_y=1500,636
scene.render.resolution_percentage=100
scene.render.image_settings.color_mode='RGB'
scene.render.filepath='//preview_mansion_paintings_v03.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'mansion_paintings_v03.blend'),relative_remap=False)
bpy.ops.render.render(write_still=True)
