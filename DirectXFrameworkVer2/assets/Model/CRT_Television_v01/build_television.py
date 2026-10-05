import bpy
import bmesh
import math
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
TEXTURE = OUT / "crt_television_albedo_v01.png"
assert TEXTURE.is_file(), "Run build_texture.py first"

old_scenes = list(bpy.data.scenes)
scene = bpy.data.scenes.new("CRT_Television_v01")
bpy.context.window.scene = scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

geo_collection = bpy.data.collections.new("GEO_CRTTelevision_v01")
col_collection = bpy.data.collections.new("COL_CRTTelevision_v01")
preview_collection = bpy.data.collections.new("PREVIEW_Only")
for collection in (geo_collection, col_collection, preview_collection):
    scene.collection.children.link(collection)

image = bpy.data.images.load(str(TEXTURE))
image.filepath = "//crt_television_albedo_v01.png"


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


case_material = image_material("MAT_CRTTelevision_Case_001", .82, .08)
glass_material = image_material("MAT_CRTTelevision_Glass_001", .30, .03)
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


def octagon(xmin, xmax, zmin, zmax, bevel):
    return [(xmin+bevel, zmin), (xmax-bevel, zmin),
            (xmax, zmin+bevel), (xmax, zmax-bevel),
            (xmax-bevel, zmax), (xmin+bevel, zmax),
            (xmin, zmax-bevel), (xmin, zmin+bevel)]


def planar_uv(point, bounds, region):
    x, z = point
    xmin, xmax, zmin, zmax = bounds
    left, top, right, bottom = region
    px = left + (x - xmin) / (xmax - xmin) * (right - left)
    py = bottom - (z - zmin) / (zmax - zmin) * (bottom - top)
    return uv_pixels(px, py)


# 面取りした筐体を前後の八角形と側面で構成し、幅と奥行きでブラウン管らしい量感を残す。
body_bounds = (-.37, .37, .065, .555)
body_outline = octagon(*body_bounds, .037)
front = [builder.vertex((x, -.270, z)) for x, z in body_outline]
back = [builder.vertex((x, .265, z)) for x, z in body_outline]
builder.face(front, [planar_uv(p, body_bounds, CASE) for p in body_outline])
builder.face(list(reversed(back)), [planar_uv(p, body_bounds, CASE)
                                   for p in reversed(body_outline)])
for i in range(8):
    j = (i + 1) % 8
    builder.face((front[i], back[i], back[j], front[j]), quad_uv(CASE))

# 画面枠は暗い面として前へ張り出し、画面との境界を遠距離でも読めるようにする。
outer_bounds = (-.306, .153, .159, .514)
inner_bounds = (-.271, .120, .188, .483)
outer_outline = octagon(*outer_bounds, .026)
inner_outline = octagon(*inner_bounds, .018)
outer = [builder.vertex((x, -.275, z)) for x, z in outer_outline]
inner = [builder.vertex((x, -.302, z)) for x, z in inner_outline]
for i in range(8):
    j = (i + 1) % 8
    builder.face((outer[i], outer[j], inner[j], inner[i]),
                 [planar_uv(outer_outline[i], outer_bounds, DARK),
                  planar_uv(outer_outline[j], outer_bounds, DARK),
                  planar_uv(inner_outline[j], outer_bounds, DARK),
                  planar_uv(inner_outline[i], outer_bounds, DARK)])

# 少ない分割で中央だけ張り出すガラス面を作り、ひび・汚れ・走査線は画像側で表現する。
columns, rows = 6, 5
screen_x0, screen_x1 = -.270, .119
screen_z0, screen_z1 = .188, .482
screen_grid = []
for row in range(rows + 1):
    line = []
    v = row / rows
    for col in range(columns + 1):
        u = col / columns
        bulge = (1.0 - (2*u - 1)**2) * (1.0 - (2*v - 1)**2)
        x = screen_x0 + (screen_x1-screen_x0) * u
        z = screen_z0 + (screen_z1-screen_z0) * v
        line.append(builder.vertex((x, -.307 - .016*bulge, z)))
    screen_grid.append(line)
for row in range(rows):
    for col in range(columns):
        ids = (screen_grid[row][col], screen_grid[row][col+1],
               screen_grid[row+1][col+1], screen_grid[row+1][col])
        uv = [uv_pixels(SCREEN[0] + (SCREEN[2]-SCREEN[0])*u,
                        SCREEN[3] - (SCREEN[3]-SCREEN[1])*v)
              for u, v in ((col/columns, row/rows), ((col+1)/columns, row/rows),
                           ((col+1)/columns, (row+1)/rows), (col/columns, (row+1)/rows))]
        builder.face(ids, uv, 1)

# 黄ばんだ操作盤、二つの出っ張ったつまみ、グリルの溝。
builder.box((.244, -.277, .335), (.172, .014, .335), CONTROL)


def knob(cx, cz, radius):
    count = 10
    front_ids = []
    back_ids = []
    for index in range(count):
        angle = 2 * math.pi * index / count
        x = cx + radius * math.cos(angle)
        z = cz + radius * math.sin(angle)
        front_ids.append(builder.vertex((x, -.307, z)))
        back_ids.append(builder.vertex((x, -.285, z)))
    cap_uv = [uv_pixels(260 + 90*math.cos(2*math.pi*i/count),
                        765 - 90*math.sin(2*math.pi*i/count)) for i in range(count)]
    builder.face(front_ids, cap_uv)
    for i in range(count):
        j = (i + 1) % count
        builder.face((front_ids[i], back_ids[i], back_ids[j], front_ids[j]), quad_uv(DARK))


knob(.257, .407, .038)
knob(.257, .319, .032)
for height in (.260, .246, .232, .218):
    builder.box((.246, -.290, height), (.120, .009, .005), DARK)
builder.box((.323, -.289, .185), (.017, .009, .012), (413, 875, 473, 936))

# 床に触れる二つの脚と、古い室内アンテナを低面数で加える。
for x in (-.265, .265):
    builder.box((x, .014, .041), (.120, .400, .052), DARK)


def antenna(start, end, radius=.006):
    a, b = Vector(start), Vector(end)
    axis = (b-a).normalized()
    tangent = Vector((0, 1, 0))
    side = axis.cross(tangent).normalized()
    count = 5
    base, tip = [], []
    for i in range(count):
        angle = 2*math.pi*i/count
        offset = radius * (tangent*math.cos(angle) + side*math.sin(angle))
        base.append(builder.vertex(a+offset))
        tip.append(builder.vertex(b+offset))
    builder.face(list(reversed(base)), [uv_pixels(110+35*math.cos(2*math.pi*i/count),
                                                750-35*math.sin(2*math.pi*i/count))
                                       for i in reversed(range(count))])
    builder.face(tip, [uv_pixels(110+35*math.cos(2*math.pi*i/count),
                                 750-35*math.sin(2*math.pi*i/count)) for i in range(count)])
    for i in range(count):
        j = (i+1) % count
        builder.face((base[i], base[j], tip[j], tip[i]), quad_uv(DARK))


antenna((-.060, .053, .550), (-.207, .050, .757))
antenna((.060, .053, .550), (.207, .050, .757))


def make_mesh():
    mesh = bpy.data.meshes.new("GEO_CRTTelevision_001_Mesh")
    mesh.from_pydata(builder.vertices, [], builder.faces)
    mesh.materials.append(case_material)
    mesh.materials.append(glass_material)
    uv_layer = mesh.uv_layers.new(name="UVMap")
    for polygon, face_uv, material_index in zip(mesh.polygons, builder.uvs, builder.materials):
        polygon.material_index = material_index
        for loop_index, coordinates in zip(polygon.loop_indices, face_uv):
            uv_layer.data[loop_index].uv = coordinates

    triangulated = bmesh.new()
    triangulated.from_mesh(mesh)
    bmesh.ops.triangulate(triangulated, faces=triangulated.faces[:])
    bmesh.ops.recalc_face_normals(triangulated, faces=triangulated.faces[:])
    triangulated.to_mesh(mesh)
    triangulated.free()
    mesh.update()
    return mesh


display_mesh = make_mesh()
assert len(display_mesh.vertices) <= 1000, "The display mesh exceeds the vertex budget"
display = bpy.data.objects.new("GEO_CRTTelevision_001", display_mesh)
geo_collection.objects.link(display)

# プレイヤーの移動を細部に引っ掛けないため、当たり判定は筐体を覆う箱一つにする。
collider_mesh = bpy.data.meshes.new("COL_CRTTelevision_001_Mesh")
collider_mesh.from_pydata(
    [(-.37, -.270, .015), (.37, -.270, .015), (.37, -.270, .555), (-.37, -.270, .555),
     (-.37, .265, .015), (.37, .265, .015), (.37, .265, .555), (-.37, .265, .555)],
    [],
    [(0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7),
     (1, 5, 6, 2), (4, 5, 1, 0), (3, 2, 6, 7)],
)
collider_mesh.update()
collider = bpy.data.objects.new("COL_CRTTelevision_001", collider_mesh)
col_collection.objects.link(collider)
collider.hide_render = True


def export_object(obj, filename):
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=str(OUT / filename), use_selection=True, object_types={'MESH'},
        axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', path_mode='RELATIVE',
        embed_textures=False, add_leaf_bones=False, bake_anim=False,
    )
    obj.select_set(False)


export_object(display, "crt_television_v01_GEO.fbx")
export_object(collider, "crt_television_v01_COL.fbx")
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
camera_data.ortho_scale = 1.32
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
scene.render.filepath = str(OUT / "crt_television_preview_v01.png")
scene.world = bpy.data.worlds.new("PREVIEW_World")
scene.world.color = (.08, .08, .08)

bpy.ops.render.render(write_still=True)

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
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "crt_television_v01.blend"))
print(f"GEO vertices={len(display_mesh.vertices)} triangles={len(display_mesh.polygons)}")
print(f"COL vertices={len(collider_mesh.vertices)} faces={len(collider_mesh.polygons)}")
