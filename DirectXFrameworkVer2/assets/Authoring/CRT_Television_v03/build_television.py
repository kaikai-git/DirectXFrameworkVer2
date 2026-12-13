import bpy
import bmesh
import math
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
TEXTURE = OUT / "crt_television_albedo_v03.png"
assert TEXTURE.is_file(), "Run build_texture.py first"

old_scenes = list(bpy.data.scenes)
scene = bpy.data.scenes.new("CRT_Television_v03")
bpy.context.window.scene = scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

geo_collection = bpy.data.collections.new("GEO_CRTTelevision_v03")
col_collection = bpy.data.collections.new("COL_CRTTelevision_v03")
preview_collection = bpy.data.collections.new("PREVIEW_Only")
for collection in (geo_collection, col_collection, preview_collection):
    scene.collection.children.link(collection)

image = bpy.data.images.load(str(TEXTURE))
image.filepath = str(TEXTURE)


def image_material(name, roughness, metallic):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    texture = material.node_tree.nodes.new("ShaderNodeTexImage")
    texture.image = image
    texture.extension = 'EXTEND'
    texture.interpolation = 'Linear'
    material.node_tree.nodes.active = texture
    material.node_tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    return material


case_material = image_material("MAT_CRTTelevision_Case_003", .88, .0)
glass_material = image_material("MAT_CRTTelevision_Glass_003", .56, .0)
screen_image = bpy.data.images.load(str(OUT / "tv_screen_off_v03.png"))
for node in glass_material.node_tree.nodes:
    if node.type == 'TEX_IMAGE':
        node.image = screen_image
CASE = (18, 18, 493, 493)
SCREEN = (529, 17, 1007, 495)
DARK = (20, 531, 491, 1005)
CONTROL = (531, 531, 1003, 1005)


def uv_pixels(x, y):
    return (x / 1024.0, 1.0 - y / 1024.0)


def quad_uv(region):
    left, top, right, bottom = region
    return [uv_pixels(left, bottom), uv_pixels(right, bottom),
            uv_pixels(right, top), uv_pixels(left, top)]


class MeshBuilder:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.uvs = []
        self.materials = []

    def vertex(self, point):
        self.vertices.append(tuple(point))
        return len(self.vertices) - 1

    def face(self, indices, uv, material=0):
        self.faces.append(tuple(indices))
        self.uvs.append(tuple(uv))
        self.materials.append(material)

    def box(self, center, size, region=CASE):
        cx, cy, cz = center
        hx, hy, hz = (axis * .5 for axis in size)
        corners = [
            (cx-hx, cy-hy, cz-hz), (cx+hx, cy-hy, cz-hz),
            (cx+hx, cy-hy, cz+hz), (cx-hx, cy-hy, cz+hz),
            (cx-hx, cy+hy, cz-hz), (cx+hx, cy+hy, cz-hz),
            (cx+hx, cy+hy, cz+hz), (cx-hx, cy+hy, cz+hz),
        ]
        ids = [self.vertex(point) for point in corners]
        for order in ((0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7),
                      (1, 5, 6, 2), (4, 5, 1, 0), (3, 2, 6, 7)):
            self.face([ids[index] for index in order], quad_uv(region))


builder = MeshBuilder()


def rounded_outline(xmin, xmax, zmin, zmax, radius):
    points = []
    for cx,cz,start in ((xmax-radius,zmin+radius,-90),
                        (xmax-radius,zmax-radius,0),
                        (xmin+radius,zmax-radius,90),
                        (xmin+radius,zmin+radius,180)):
        for step in range(4):
            angle = math.radians(start+step*30)
            points.append((cx+radius*math.cos(angle),cz+radius*math.sin(angle)))
    return points


def planar_uv(point, bounds, region):
    x, z = point
    xmin, xmax, zmin, zmax = bounds
    left, top, right, bottom = region
    px = left + (x - xmin) / (xmax - xmin) * (right - left)
    py = bottom - (z - zmin) / (zmax - zmin) * (bottom - top)
    return uv_pixels(px, py)


# 小さな丸角と継ぎ目だけで、家庭用テレビらしい一体成型の樹脂筐体を作る。
front_bounds = (-.36,.36,.052,.590)
rear_bounds = (-.265,.265,.096,.532)
front_shape = rounded_outline(*front_bounds,.030)
rear_shape = rounded_outline(*rear_bounds,.034)
rings=[]
for shape,depth in ((front_shape,-.270),(front_shape,-.165),(rear_shape,.260)):
    rings.append([builder.vertex((x,depth,z)) for x,z in shape])
builder.face(rings[0],[planar_uv(p,front_bounds,CASE) for p in front_shape])
builder.face(list(reversed(rings[-1])),[planar_uv(p,rear_bounds,CASE) for p in reversed(rear_shape)])
for front_ring,back_ring in zip(rings,rings[1:]):
    for i in range(16):
        j=(i+1)%16
        builder.face((front_ring[i],back_ring[i],back_ring[j],front_ring[j]),quad_uv(CASE))

# 張り出しを抑えた細い枠にし、大きな斜面や左右の装甲のような造形を避ける。
outer_bounds=(-.319,.319,.140,.558)
inner_bounds=(-.296,.296,.160,.538)
glass_bounds=(-.288,.288,.168,.530)
shapes=[rounded_outline(*outer_bounds,.033),rounded_outline(*inner_bounds,.029),rounded_outline(*glass_bounds,.025)]
frame_rings=[[builder.vertex((x,depth,z)) for x,z in shape] for shape,depth in zip(shapes,(-.271,-.282,-.285))]
for n in range(2):
    for i in range(16):
        j=(i+1)%16
        region=CASE if n==0 else DARK
        builder.face((frame_rings[n][i],frame_rings[n][j],frame_rings[n+1][j],frame_rings[n+1][i]),quad_uv(region))

# 画面だけ独立した画像を全面に割り当て、実行中の差し替えで筐体に影響させない。
center_z=(.168+.530)*.5
screen_rings=[]
for ratio,depth in ((1.0,-.286),(.68,-.290)):
    screen_rings.append([builder.vertex((x*ratio,depth,center_z+(z-center_z)*ratio)) for x,z in shapes[-1]])
center=builder.vertex((0,-.292,center_z))
def screen_uv(index):
    x,y,z=builder.vertices[index]
    return ((x+.288)/.576,(z-.168)/.362)
for i in range(16):
    j=(i+1)%16
    ids=(screen_rings[0][i],screen_rings[0][j],screen_rings[1][j],screen_rings[1][i])
    builder.face(ids,[screen_uv(v) for v in ids],1)
    ids=(screen_rings[1][i],screen_rings[1][j],center)
    builder.face(ids,[screen_uv(v) for v in ids],1)


def front_panel(xmin,xmax,zmin,zmax,region,depth=-.271):
    ids=[builder.vertex(p) for p in ((xmin,depth,zmin),(xmax,depth,zmin),(xmax,depth,zmax),(xmin,depth,zmax))]
    builder.face(ids,quad_uv(region))


# スピーカーは下部の控えめな横長グリルとし、右側に小さな操作ボタンをまとめる。
front_panel(-.298,.064,.077,.113,(530,530,750,750))
front_panel(.101,.298,.118,.133,(530,780,1003,840))
for x,size in ((.135,.022),(.180,.022),(.263,.034)):
    builder.box((x,-.275,.092),(size,.011,.019),(772,532,848,608))
front_panel(.300,.306,.088,.094,(879,548,929,598),-.272)
ids=[builder.vertex(p) for p in ((.210,.262,.220),(-.210,.262,.220),(-.210,.262,.460),(.210,.262,.460))]
builder.face(ids,quad_uv((530,865,1003,993)))
for x in (-.250,.250):
    builder.box((x,.010,.037),(.105,.362,.042),DARK)


def make_mesh(material_index, name):
    mesh=bpy.data.meshes.new(name+"_Mesh")
    entries=[(face,uv) for face,uv,mat in zip(builder.faces,builder.uvs,builder.materials) if mat==material_index]
    mesh.from_pydata(builder.vertices,[],[face for face,uv in entries])
    mesh.materials.append(case_material if material_index==0 else glass_material)
    uv_layer=mesh.uv_layers.new(name="UVMap")
    for polygon,(face,face_uv) in zip(mesh.polygons,entries):
        for loop_index,coord in zip(polygon.loop_indices,face_uv):
            uv_layer.data[loop_index].uv=coord
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bmesh.ops.triangulate(bm,faces=bm.faces[:])
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    return mesh


display_mesh=make_mesh(0,"GEO_CRTTelevisionBody_003")
screen_mesh=make_mesh(1,"GEO_CRTTelevisionScreen_003")
display=bpy.data.objects.new("GEO_CRTTelevisionBody_003",display_mesh)
screen_object=bpy.data.objects.new("GEO_CRTTelevisionScreen_003",screen_mesh)
geo_collection.objects.link(display)
geo_collection.objects.link(screen_object)
screen_object['Usage']='Switch only this mesh texture between tv_screen_off_v03.png and tv_screen_on_v03.png'
assert len(display_mesh.vertices)+len(screen_mesh.vertices)<=1000

# プレイヤーの移動を細部に引っ掛けないため、当たり判定は筐体を覆う箱一つにする。
collider_mesh = bpy.data.meshes.new("COL_CRTTelevision_003_Mesh")
collider_mesh.from_pydata(
    [(-.36, -.270, .015), (.36, -.270, .015), (.36, -.270, .590), (-.36, -.270, .590),
     (-.36, .260, .015), (.36, .260, .015), (.36, .260, .590), (-.36, .260, .590)],
    [],
    [(0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7),
     (1, 5, 6, 2), (4, 5, 1, 0), (3, 2, 6, 7)],
)
collider_mesh.update()
collider = bpy.data.objects.new("COL_CRTTelevision_003", collider_mesh)
col_collection.objects.link(collider)
collider.hide_render = True


def export_object(objects, filename):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=str(OUT / filename), use_selection=True, object_types={'MESH'},
        axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', path_mode='RELATIVE',
        embed_textures=False, add_leaf_bones=False, bake_anim=False,
    )
    for obj in objects:
        obj.select_set(False)


export_object([display,screen_object], "crt_television_v03_GEO.fbx")
export_object([display], "crt_television_v03_BODY.fbx")
export_object([screen_object], "crt_television_v03_SCREEN.fbx")
export_object([collider], "crt_television_v03_COL.fbx")
collider.hide_set(True)
col_collection.hide_viewport = True


def preview_material(name, color, roughness):
    material = bpy.data.materials.new(name)
    material.diffuse_color = (*color, 1.0)
    material.use_nodes = True
    shader = material.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1.0)
    shader.inputs["Roughness"].default_value = roughness
    return material


# 作業用の床と照明は専用コレクションに置き、ゲーム向けのFBXには含めない。
bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.016))
floor = bpy.context.object
floor.name = "PREVIEW_Floor"
for collection in list(floor.users_collection):
    collection.objects.unlink(floor)
preview_collection.objects.link(floor)
floor.data.materials.append(preview_material("PREVIEW_DarkFloor", (.075, .065, .057), .9))

camera_data = bpy.data.cameras.new("PREVIEW_Camera")
camera = bpy.data.objects.new("PREVIEW_Camera", camera_data)
preview_collection.objects.link(camera)
camera.location = (1.36, -2.55, 1.23)
target = Vector((0, 0, .350))
camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera_data.type = 'ORTHO'
camera_data.ortho_scale = 1.12
scene.camera = camera

for name, location, power, size, color in (
    ("PREVIEW_Key", (-1.25, -1.6, 2.7), 310, 2.0, (1.0, .75, .53)),
    ("PREVIEW_Fill", (1.8, -.1, 1.7), 185, 2.0, (.46, .64, 1.0)),
    ("PREVIEW_Rim", (.1, 1.0, 2.1), 235, 1.4, (1.0, .64, .35)),
):
    lamp_data = bpy.data.lights.new(name, 'AREA')
    lamp = bpy.data.objects.new(name, lamp_data)
    preview_collection.objects.link(lamp)
    lamp.location = location
    lamp.rotation_euler = (target - lamp.location).to_track_quat('-Z', 'Y').to_euler()
    lamp_data.energy = power
    lamp_data.shape = 'DISK'
    lamp_data.size = size
    lamp_data.color = color

scene.render.engine = 'CYCLES'
scene.cycles.samples = 40
scene.render.resolution_x = 900
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = str(OUT / "crt_television_preview_v03.png")
scene.world = bpy.data.worlds.new("PREVIEW_World")
scene.world.color = (.08, .08, .08)

bpy.ops.render.render(write_still=True)
image.filepath = "//crt_television_albedo_v03.png"
screen_image.filepath = "//tv_screen_off_v03.png"

# 開いた直後にテレビが見えるよう、プレビュー備品を隠して視点を筐体の前へ寄せる。
preview_collection.hide_viewport = True
view_rotation = (target - camera.location).to_track_quat('-Z', 'Y')
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.region_3d.view_location = target
            space.region_3d.view_rotation = view_rotation
            space.region_3d.view_distance = 1.45
            space.shading.type = 'MATERIAL'

bpy.ops.object.select_all(action='DESELECT')
display.select_set(True)
bpy.context.view_layer.objects.active = display
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / "crt_television_v03.blend"))
print(f"GEO vertices={len(display_mesh.vertices)+len(screen_mesh.vertices)} triangles={len(display_mesh.polygons)+len(screen_mesh.polygons)}")
print(f"COL vertices={len(collider_mesh.vertices)} faces={len(collider_mesh.polygons)}")
