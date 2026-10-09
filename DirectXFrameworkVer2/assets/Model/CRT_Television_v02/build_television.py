import bpy
import bmesh
import math
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parent
TEXTURE = OUT / "crt_television_albedo_v02.png"
assert TEXTURE.is_file(), "Run build_texture.py first"

old_scenes = list(bpy.data.scenes)
scene = bpy.data.scenes.new("CRT_Television_v02")
bpy.context.window.scene = scene
for old in old_scenes:
    bpy.data.scenes.remove(old)
bpy.data.orphans_purge(do_recursive=True)
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

geo_collection = bpy.data.collections.new("GEO_CRTTelevision_v02")
col_collection = bpy.data.collections.new("COL_CRTTelevision_v02")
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


case_material = image_material("MAT_CRTTelevision_Case_002", .76, .02)
glass_material = image_material("MAT_CRTTelevision_Glass_002", .30, .03)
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


# 前面を広く、後部を絞った樹脂筐体で、後期のブラウン管テレビの形にする。
front_bounds = (-.37, .37, .055, .605)
rear_bounds = (-.285, .285, .104, .550)
front_shape = octagon(*front_bounds, .045)
rear_shape = octagon(*rear_bounds, .040)
rings = []
for shape, depth in ((front_shape, -.270), (front_shape, -.168), (rear_shape, .265)):
    rings.append([builder.vertex((x, depth, z)) for x, z in shape])
builder.face(rings[0], [planar_uv(p, front_bounds, CASE) for p in front_shape])
builder.face(list(reversed(rings[-1])), [planar_uv(p, rear_bounds, CASE) for p in reversed(rear_shape)])
for front_ring, back_ring in zip(rings, rings[1:]):
    for i in range(8):
        j = (i+1)%8
        builder.face((front_ring[i], back_ring[i], back_ring[j], front_ring[j]), quad_uv(CASE))

# 面取りの広い銀灰色フレームと細い黒い内周で、ガラスの厚みを読ませる。
outer_bounds = (-.289, .289, .126, .568)
inner_bounds = (-.263, .263, .151, .546)
glass_bounds = (-.253, .253, .162, .535)
frame_shapes = [octagon(*outer_bounds, .035), octagon(*inner_bounds, .021), octagon(*glass_bounds, .016)]
frame_rings = [[builder.vertex((x, depth, z)) for x,z in shape]
               for shape,depth in zip(frame_shapes,(-.272,-.291,-.295))]
for number in range(2):
    region = CASE if number == 0 else DARK
    for i in range(8):
        j = (i+1)%8
        builder.face((frame_rings[number][i],frame_rings[number][j],frame_rings[number+1][j],frame_rings[number+1][i]),quad_uv(region))

# 四隅のセルだけ三角形にし、角を落としたガラスを内枠へ隙間なく収める。
xs = [-.253,-.237,-.1265,0,.1265,.237,.253]
zs = [.162,.178,.280,.417,.519,.535]
screen_grid = []
for z in zs:
    line = []
    for x in xs:
        u,v = (x+.253)/.506,(z-.162)/.373
        bulge = (1-(2*u-1)**2)*(1-(2*v-1)**2)
        line.append(builder.vertex((x,-.296-.012*bulge,z)))
    screen_grid.append(line)
for row in range(len(zs)-1):
    for col in range(len(xs)-1):
        corners=[(row,col),(row,col+1),(row+1,col+1),(row+1,col)]
        cut = {(0,0):0, (0,5):1, (4,0):3, (4,5):2}.get((row,col))
        if cut is not None:
            corners.pop(cut)
        ids=[screen_grid[r][c] for r,c in corners]
        uvs=[uv_pixels(SCREEN[0]+(SCREEN[2]-SCREEN[0])*(xs[c]+.253)/.506,
                       SCREEN[3]-(SCREEN[3]-SCREEN[1])*(zs[r]-.162)/.373) for r,c in corners]
        builder.face(ids,uvs,1)


def front_panel(xmin,xmax,zmin,zmax,region,depth=-.272):
    ids=[builder.vertex(p) for p in ((xmin,depth,zmin),(xmax,depth,zmin),(xmax,depth,zmax),(xmin,depth,zmax))]
    builder.face(ids,quad_uv(region))


# 穿孔や文字は画像に任せ、突き出した操作部だけを小さなボタンにする。
for xmin,xmax in ((-.347,-.303),(.303,.347)):
    front_panel(xmin,xmax,.161,.519,(530,530,750,750))
front_panel(-.221,.231,.076,.103,(530,780,1003,840))
for x in (-.193,-.053,.012,.084,.147):
    builder.box((x,-.275,.113),(.034,.012,.014),(772,532,848,608))
front_panel(.267,.278,.091,.102,(879,548,929,598),-.273)

# 背面の放熱スリットも画像で表現し、ゲーム向けの頂点予算を守る。
ids=[builder.vertex(p) for p in ((.220,.267,.205),(-.220,.267,.205),(-.220,.267,.480),(.220,.267,.480))]
builder.face(ids,quad_uv((530,865,1003,993)))
for x in (-.258,.258):
    builder.box((x,.006,.038),(.112,.378,.046),DARK)


def make_mesh():
    mesh = bpy.data.meshes.new("GEO_CRTTelevision_002_Mesh")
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
display = bpy.data.objects.new("GEO_CRTTelevision_002", display_mesh)
geo_collection.objects.link(display)

# プレイヤーの移動を細部に引っ掛けないため、当たり判定は筐体を覆う箱一つにする。
collider_mesh = bpy.data.meshes.new("COL_CRTTelevision_002_Mesh")
collider_mesh.from_pydata(
    [(-.37, -.270, .015), (.37, -.270, .015), (.37, -.270, .605), (-.37, -.270, .605),
     (-.37, .265, .015), (.37, .265, .015), (.37, .265, .605), (-.37, .265, .605)],
    [],
    [(0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7),
     (1, 5, 6, 2), (4, 5, 1, 0), (3, 2, 6, 7)],
)
collider_mesh.update()
collider = bpy.data.objects.new("COL_CRTTelevision_002", collider_mesh)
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


export_object(display, "crt_television_v02_GEO.fbx")
export_object(collider, "crt_television_v02_COL.fbx")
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
scene.render.filepath = str(OUT / "crt_television_preview_v02.png")
scene.world = bpy.data.worlds.new("PREVIEW_World")
scene.world.color = (.08, .08, .08)

bpy.ops.render.render(write_still=True)
image.filepath = "//crt_television_albedo_v02.png"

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
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "crt_television_v02.blend"))
print(f"GEO vertices={len(display_mesh.vertices)} triangles={len(display_mesh.polygons)}")
print(f"COL vertices={len(collider_mesh.vertices)} faces={len(collider_mesh.polygons)}")
