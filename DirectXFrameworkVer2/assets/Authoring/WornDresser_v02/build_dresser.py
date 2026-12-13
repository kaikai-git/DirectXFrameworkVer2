"""屋敷の家具と同じ縮尺で四段タンス・当たり判定・確認画像を書き出す。"""
from pathlib import Path

import bpy
from mathutils import Vector


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'WornDresser'
SCALE = 2.9806246757507324
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'WornDresser_v02'
scene.unit_settings.system = 'METRIC'
scene.render.engine = 'CYCLES'
bpy.context.preferences.filepaths.save_version = 0

art = bpy.data.images.load(str(OUT / 'textures/T_WornDresser.png'))
material = bpy.data.materials.new('MAT_WornWalnut_002')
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


# 閉じた四段の背後には短い隙間しか見えないため、箱の前面を共通の下地にする。
outline = [(-.576,-.252),(.576,-.252),(.576,.257),(-.576,.257)]
for i, a in enumerate(outline):
    b = outline[(i+1) % len(outline)]
    points = [(*a,.132), (*b,.132), (*b,.962), (*a,.962)]
    if i in (1, 3):
        uv = [(.984,.004),(.984,.245),(.006,.245),(.006,.004)]
    elif i == 0:
        uv = rect(.05,.472,.88,.484)
    else:
        uv = wood
    model.face(points, uv)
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

# 手前の角を斜めに落とし、上面と木口の両方から古い板の厚みを読めるようにする。
start = len(model.positions)
left, right, front, back = -.612,.612,-.284,.277
low, high = .962,1.012
rim = [(left+.034,front),(right-.048,front),(right,front+.045),
       (right,back),(left,back),(left,front+.032)]
mouth_l, tip, mouth_r = (-.29,front,high),(-.122,-.171,high),(-.204,front,high)
bite = (-.257,front,.971)
top = [(*rim[0],high), mouth_l,tip,mouth_r, *[(*p,high) for p in rim[1:]]]
model.face(top, [(.005+(x-left)/(right-left)*.99, .255+(y-front)/(back-front)*.24)
                 for x,y,z in top])
fascia = [(*rim[0],low),(*rim[1],low),(*rim[1],high),mouth_r,bite,mouth_l,(*rim[0],high)]
model.face(fascia, [(.01+(x-left)/(right-left)*.98, .256+(z-low)/(high-low)*.018)
                    for x,y,z in fascia])
# 傷口の両面を生木と暗い裂け目に割り当て、周囲の木目から切り分ける。
model.face([mouth_l,bite,tip],[(.099,.795),(.13,.813),(.103,.799)])
model.face([bite,mouth_r,tip],[(.10,.807),(.174,.839),(.16,.834)])
for index in range(1, len(rim)):
    a, b = rim[index], rim[(index+1) % len(rim)]
    model.face([(*a,low),(*b,low),(*b,high),(*a,high)],rail)
model.face([(*p,low) for p in reversed(rim)],
           [(.02+(x-left)/(right-left)*.94,.294+(y-front)/(back-front)*.17)
            for x,y in reversed(rim)])
group('Chopped crown', start)

# 各段の前板の張り出しを同じ厚みにそろえ、段の境界は幅広の面取りで見せる。
for row, (low,high) in enumerate([(.778,.955),(.581,.772),(.371,.575),(.145,.365)]):
    start = len(model.positions)
    width = .551
    bevel = .007
    outer = [(-width,-.252,low),(width,-.252,low),
             (width,-.252,high),(-width,-.252,high)]
    inner = [(-width+bevel,-.262,low+bevel),(width-bevel,-.262,low+bevel),
             (width-bevel,-.262,high-bevel),(-width+bevel,-.262,high-bevel)]
    def front_mapping(points):
        return [(.006+(x+width)/(2*width)*.988,
                 1-(row+1)*.125+.001+(z-low)/(high-low)*.123) for x,y,z in points]
    model.face(inner, front_mapping(inner))
    # 薄い左右の木口も塞ぎ、側面から見て前板が浮かないようにする。
    for i, a in enumerate(outer):
        j = (i+1) % 4
        points = [a,outer[j],inner[j],inner[i]]
        model.face(points, front_mapping(points))
    group('Drawer %d' % (row+1), start)

geo = model.object('GEO_WornDresser_002')
for name, indices in groups.items():
    geo.vertex_groups.new(name=name).add(list(indices), 1, 'REPLACE')
assert len(geo.data.loops) <= 200, len(geo.data.loops)

# 引き出しの前板は天板より内側で閉じているため、家具全体を一つの箱で近似する。
collision = Surface()
def collision_box(x1,x2,y1,y2,z1,z2):
    ring = [(x1,y1),(x2,y1),(x2,y2),(x1,y2)]
    for i, a in enumerate(ring):
        b = ring[(i+1)%4]
        collision.face([(*a,z1),(*b,z1),(*b,z2),(*a,z2)],wood)
    collision.face([(*p,z1) for p in reversed(ring)],wood)
    collision.face([(*p,z2) for p in ring],wood)
collision_box(-.612,.612,-.284,.277,0,1.012)
col = collision.object('COL_WornDresser_002')
col.display_type = 'WIRE'
col.hide_render = True
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name.removesuffix('_002')+'.fbx')),use_selection=True,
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
scene.render.filepath = '//preview_worn_dresser_v02.png'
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
art.filepath = '//textures/T_WornDresser_002.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'worn_dresser_v02.blend'),relative_remap=False)
bpy.ops.render.render(write_still=True)
