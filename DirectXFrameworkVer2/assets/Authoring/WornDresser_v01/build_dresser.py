"""屋敷の家具と同じ縮尺で四段タンス・当たり判定・確認画像を書き出す。"""
from pathlib import Path
from math import radians, sin, cos

import bpy
from mathutils import Vector


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
SCALE = 2.9806246757507324
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'WornDresser_v01'
scene.unit_settings.system = 'METRIC'
scene.render.engine = 'CYCLES'
bpy.context.preferences.filepaths.save_version = 0

art = bpy.data.images.load(str(OUT / 'textures/T_WornDresser_001.png'))
material = bpy.data.materials.new('MAT_WornWalnut_001')
material.use_nodes = True
shader = material.node_tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value = .94
shader.inputs['Specular IOR Level'].default_value = .12
texture = material.node_tree.nodes.new('ShaderNodeTexImage')
texture.image = art
texture.interpolation = 'Closest'
material.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])


def rect(left, bottom, right, top):
    return [(left,bottom), (right,bottom), (right,top), (left,top)]


rail = rect(.025, .258, .97, .277)
wood = rect(.03, .295, .92, .468)


class Surface:
    def __init__(self):
        self.positions = []
        self.indices = {}
        self.faces = []
        self.uvs = []

    def face(self, points, uvs):
        ids = []
        for pt in points:
            key = tuple(round(n, 7) for n in pt)
            if key not in self.indices:
                self.indices[key] = len(self.positions)
                self.positions.append(tuple(n*SCALE for n in key))
            ids.append(self.indices[key])
        assert len(ids) == len(uvs)
        self.faces.append(ids)
        self.uvs.append(uvs)

    def object(self, name):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.positions, [], self.faces)
        mesh.materials.append(material)
        uv = mesh.uv_layers.new(name='UVMap')
        for poly, coords in zip(mesh.polygons, self.uvs):
            for loop, coord in zip(poly.loop_indices, coords):
                uv.data[loop].uv = coord
        assert not mesh.validate()
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        scene.collection.objects.link(obj)
        return obj


model = Surface()
groups = {}


def group(name, start):
    groups[name] = range(start, len(model.positions))


# 内側まで折り返すコの字の板で、出た引き出しの上から箱の奥をのぞけるようにする。
outline = [(-.576,-.252),(-.54,-.252),(-.54,.228),(.54,.228),
           (.54,-.252),(.576,-.252),(.576,.257),(-.576,.257)]
for i, a in enumerate(outline):
    b = outline[(i+1) % len(outline)]
    points = [(*a,.132), (*b,.132), (*b,.962), (*a,.962)]
    if i in (5, 7):
        uv = [(.984,.004),(.984,.245),(.006,.245),(.006,.004)]
    elif i in (0, 4):
        uv = [(.03,.253),(.03,.269),(.97,.269),(.97,.253)]
    else:
        uv = wood
    model.face(points, uv)

# 引き出しの隙間に見える前桟と裏板を上下に分け、二段目の開口を残す。
for low, high in [(.132,.575),(.782,.962)]:
    model.face([(-.54,-.244,low),(.54,-.244,low),(.54,-.244,high),(-.54,-.244,high)],wood)
group('Carcase', 0)

# 台輪の下を浅いアーチ形に切り欠き、暗い床でも左右の脚を輪郭で区別できるようにする。
start = len(model.positions)
skirt = [(-.593,0),(-.479,0),(-.438,.058),(.431,.058),(.471,0),(.593,0),
         (.593,.139),(-.593,.139)]
for y, reverse in [(-.269,False),(.264,True)]:
    points = [(x,y,z) for x,z in skirt]
    uv = [(.006+(x+.593)/1.186*.988, .004+z/.139*.026) for x,z in skirt]
    model.face(points[::-1] if reverse else points, uv[::-1] if reverse else uv)
for i, (x,z) in enumerate(skirt):
    nx,nz = skirt[(i+1) % len(skirt)]
    model.face([(x,-.269,z),(x,.264,z),(nx,.264,nz),(nx,-.269,nz)],rail)
group('Bracket plinth', start)

# 天板の上面と木口をまたぐ欠け。斜めの二面を残し、視点を動かすと刃の入った深さが見える。
start = len(model.positions)
left, right, front, back = -.612,.612,-.284,.277
low, high = .962,1.012
a,b = (left,front,high),(right,front,high)
c,d = (right,back,high),(left,back,high)
mouth_l = (-.288,front,high)
tip = (-.117,-.174,high)
mouth_r = (-.205,front,high)
bite = (-.254,front,.973)
top = [a,mouth_l,tip,mouth_r,b,c,d]
model.face(top, [(.004+(x-left)/(right-left)*.992,
                  .254+(y-front)/(back-front)*.242) for x,y,z in top])
fascia = [(left,front,low),(right,front,low),b,mouth_r,bite,mouth_l,a]
model.face(fascia, [(.006+(x-left)/(right-left)*.988,.002+(z-low)/(high-low)*.026)
                    for x,y,z in fascia])
# 明るい木繊維と暗い割れ目を別々の面に割り当て、溝をフラットな線に見せない。
model.face([mouth_l,bite,tip],[(.426,.943),(.346,.897),(.382,.922)])
model.face([bite,mouth_r,tip],[(.305,.831),(.39,.885),(.401,.895)])
for p,q in [(b,c),(c,d),(d,a)]:
    model.face([(p[0],p[1],low),(q[0],q[1],low),q,p],rail)
model.face([(left,back,low),(right,back,low),(right,front,low),(left,front,low)],wood)
group('Chopped crown', start)


def drawer_uv(row):
    return rect(.003, 1-(row+1)*.125+.0016, .997, 1-row*.125-.0016)


for row, (low,high) in enumerate([(.786,.957),(.583,.773),(.371,.571),(.145,.362)]):
    start = len(model.positions)
    if row != 1:
        # 閉じた前板は前桟の内側に収め、細い段差と木口を画像の玉縁で表す。
        model.face([(-.536,-.249,low),(.536,-.249,low),(.536,-.249,high),
                    (-.536,-.249,high)], drawer_uv(row))
    else:
        # 引き出し全体をわずかにねじり、手前へ引いたまま片方のレールが落ちた姿勢にする。
        yaw, sag = radians(1.9), radians(-.8)
        def corner(x,y,z):
            return (x*cos(yaw)-y*sin(yaw), -.416+x*sin(yaw)+y*cos(yaw),
                    z+x*sin(sag)+.035*y)

        rim = [(-.524,0),(.524,0),(.524,.389),(-.524,.389)]
        inner = [(-.505,.023),(.505,.023),(.505,.368),(-.505,.368)]
        for i, a in enumerate(rim):
            j = (i+1) % 4
            b, ib, ia = rim[j], inner[j], inner[i]
            model.face([corner(*a,low),corner(*b,low),corner(*b,high),corner(*a,high)],
                       drawer_uv(row) if i==0 else wood)
            model.face([corner(*ib,low+.021),corner(*ia,low+.021),corner(*ia,high),corner(*ib,high)],wood)
            model.face([corner(*a,high),corner(*b,high),corner(*ib,high),corner(*ia,high)],rail)
        model.face([corner(*pt,low+.021) for pt in inner],wood)
        model.face([corner(*pt,low) for pt in reversed(rim)],wood)
    group('Drawer %d' % (row+1), start)

geo = model.object('GEO_WornDresser_001')
for name, indices in groups.items():
    geo.vertex_groups.new(name=name).add(list(indices), 1, 'REPLACE')
assert len(geo.data.loops) <= 200, len(geo.data.loops)

# 本体は箱一つ、飛び出した引き出しは別の箱で近似し、引き出し下の空間に壁を作らない。
collision = Surface()
def collision_box(x1,x2,y1,y2,z1,z2):
    ring = [(x1,y1),(x2,y1),(x2,y2),(x1,y2)]
    for i, a in enumerate(ring):
        b = ring[(i+1)%4]
        collision.face([(*a,z1),(*b,z1),(*b,z2),(*a,z2)],wood)
    collision.face([(*p,z1) for p in reversed(ring)],wood)
    collision.face([(*p,z2) for p in ring],wood)
collision_box(-.612,.612,-.284,.277,0,1.012)
collision_box(-.524,.524,-.432,-.284,.576,.781)
col = collision.object('COL_WornDresser_001')
col.display_type = 'WIRE'
col.hide_render = True
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')),use_selection=True,
                             object_types={'MESH'},axis_forward='-Z',axis_up='Y',
                             apply_scale_options='FBX_SCALE_UNITS',path_mode='RELATIVE',
                             bake_anim=False,add_leaf_bones=False)
    print(obj.name, 'Blender vertices:', len(obj.data.vertices), 'corners:', len(obj.data.loops))
col.hide_set(True)
geo.select_set(True)
bpy.context.view_layer.objects.active = geo

preview = bpy.data.collections.new('Preview')
scene.collection.children.link(preview)
def preview_object(name, data):
    obj = bpy.data.objects.new(name, data)
    preview.objects.link(obj)
    obj.hide_set(True)
    return obj

scene.world = bpy.data.worlds.new('Studio')
scene.world.use_nodes = True
background = scene.world.node_tree.nodes['Background']
background.inputs[0].default_value = (.25,.28,.32,1)
background.inputs[1].default_value = .46
target = Vector((0,-.16,1.46))
camera = preview_object('Preview camera', bpy.data.cameras.new('Preview lens'))
camera.location = (4.1,-8.4,4.25)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 5.45
scene.camera = camera
for name,pos,power,size in [('Window',(-3,-5.1,7),980,4.0),('Fill',(4.2,-3,4.2),580,4.0),
                            ('Rim',(1.2,4,5.5),670,3.2)]:
    light = bpy.data.lights.new(name,'AREA')
    light.energy, light.size = power,size
    lamp = preview_object(name,light)
    lamp.location = pos
    lamp.rotation_euler = (target-lamp.location).to_track_quat('-Z','Y').to_euler()
floor = bpy.data.meshes.new('Studio floor')
floor.from_pydata([(-100,-100,-.004),(100,-100,-.004),(100,100,-.004),(-100,100,-.004)],[],[(0,1,2,3)])
preview_object('Studio floor',floor)
floor_mat = bpy.data.materials.new('Studio charcoal')
floor_mat.diffuse_color = (.05,.057,.057,1)
floor.materials.append(floor_mat)
scene.render.resolution_x, scene.render.resolution_y = 1050,900
scene.render.resolution_percentage = 100
scene.render.image_settings.color_mode = 'RGB'
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.filepath = '//preview_worn_dresser_v01.png'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.shading.type = 'SOLID'
            space.shading.color_type = 'TEXTURE'
            space.shading.show_shadows = True
            space.shading.show_cavity = False
            space.overlay.show_overlays = False
            space.region_3d.view_location = target
            space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective = 'ORTHO'
            space.region_3d.view_distance = 6.5
art.pack()
art.filepath = '//textures/T_WornDresser_001.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'worn_dresser_v01.blend'),relative_remap=False)
bpy.ops.render.render(write_still=True)
