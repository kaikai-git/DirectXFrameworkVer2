"""窓辺に垂らす片側1枚のカーテンを、頂点シェーダーで揺らせる格子状のローポリとして制作する。"""
import bpy
import bmesh
import json
import math
import numpy as np
from pathlib import Path
from mathutils import Vector

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
S = 2.9806246757507324
assert bpy.app.background, '既存の編集内容を保護するため別プロセスで実行する。'

WIDTH = 0.70           # 上端の幅（m）
HEIGHT = 2.20          # レールから裾までの長さ（m）
COLUMNS = 8            # 横の分割数。偶数にして、両端がどちらもひだの山になるようにそろえる
ROWS = 6               # 縦の分割数。頂点シェーダーで裾ほど大きく曲げるために必要な段数
PLEAT_TOP = 0.045      # 上端のひだの深さ（m）。レールで束ねられて浅くなる
PLEAT_BOTTOM = 0.065   # 裾のひだの深さ（m）。布の重みで広がって深くなる
FLARE = 1.10           # 裾の幅の広がり（上端に対する倍率）
TEXTURE_SIZE = 1254    # 既存家具の画像と同じ解像度
LOGICAL = 209          # 1254 = 209 * 6。既存家具と同じ粗い画素に見せる論理解像度
# Assimpは頂点を共有せず面の角ごとに頂点を作るため、四角形1枚で4頂点を使う。
assert COLUMNS * ROWS * 4 <= 200, '表示用モデルは200頂点以下にする。'

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'Curtain_v01'
scene.unit_settings.system = 'METRIC'
asset = bpy.data.collections.new('Curtain_ASSET')
preview = bpy.data.collections.new('PREVIEW_ONLY')
scene.collection.children.link(asset)
scene.collection.children.link(preview)
rng = np.random.default_rng(20261014)


def smooth_noise(grid_rows, grid_cols):
    """粗い乱数格子を補間し、布の色むらや汚れの濃淡に使う滑らかな値を作る。"""
    grid = rng.random((grid_rows + 1, grid_cols + 1))
    ys = np.linspace(0.0, grid_rows, LOGICAL)
    xs = np.linspace(0.0, grid_cols, LOGICAL)
    y0 = np.clip(np.floor(ys).astype(int), 0, grid_rows - 1)
    x0 = np.clip(np.floor(xs).astype(int), 0, grid_cols - 1)
    fy = (ys - y0)[:, None]
    fx = (xs - x0)[None, :]
    # 補間の重みをsmoothstepにして、格子の継ぎ目が直線の縞として見えるのを防ぐ。
    fy = fy * fy * (3.0 - 2.0 * fy)
    fx = fx * fx * (3.0 - 2.0 * fx)
    a = grid[y0][:, x0]
    b = grid[y0][:, x0 + 1]
    c = grid[y0 + 1][:, x0]
    d = grid[y0 + 1][:, x0 + 1]
    return (a * (1.0 - fx) + b * fx) * (1.0 - fy) + (c * (1.0 - fx) + d * fx) * fy


def build_texture():
    """くすんだワイン色のベルベットを、既存家具と同じ粗いドット調の画像として作る。"""
    u = np.linspace(0.0, 1.0, LOGICAL)[None, :]
    v = np.linspace(0.0, 1.0, LOGICAL)[:, None]   # 0が上端、1が裾
    base = np.array([0.36, 0.11, 0.13])
    color = np.broadcast_to(base, (LOGICAL, LOGICAL, 3)).copy()

    # 頂点の偶数列がひだの山、奇数列が谷になるため、同じ周期で谷を暗くして陰影を補う。
    # 頂点が少なく形状だけでは折り目が浅く見えるので、画像側の陰影をやや強めにする。
    pleat = 1.0 + 0.20 * np.cos(2.0 * math.pi * (COLUMNS / 2) * u)
    # 縦方向にだけゆっくり変化する筋で、毛足の向きによる光沢のむらを表す。
    streak = 0.92 + 0.16 * smooth_noise(5, 70)
    # 1画素ごとの小さなむらで、既存画像と同じ粗い色の固まりを作る。
    grain = 0.95 + 0.10 * rng.random((LOGICAL, LOGICAL))
    color *= (pleat * streak * grain)[..., None]

    # 日の当たる上側ほど色が抜け、くすんだ薄いばら色に近づくようにする。
    fade = smooth_noise(3, 3) * (1.0 - 0.6 * v)
    faded = np.array([0.52, 0.30, 0.30])
    color = color * (1.0 - 0.35 * fade[..., None]) + faded * (0.35 * fade[..., None])

    # 大きさの違うノイズを重ねた広い濃淡で、古びた布のむらを表す。
    # 一つの大きさだけで染みを作ると同じ形の斑点が並び、水玉模様に見えてしまう。
    mottling = (0.50 * smooth_noise(3, 3) + 0.25 * smooth_noise(7, 6) + 0.15 * smooth_noise(15, 12)
                + 0.10 * smooth_noise(31, 25))
    color *= (0.88 + 0.20 * mottling)[..., None]

    # 上端から垂れた雨漏りの筋を、数本だけ細く描く。下へ行くほど薄れて途切れる。
    header_rows, hem_rows = 6, 9
    for _ in range(6):
        x = int(rng.integers(4, LOGICAL - 4))
        width = int(rng.integers(2, 4))
        length = int(rng.integers(25, 95))
        for offset in range(length):
            row = header_rows + offset
            if row >= LOGICAL:
                break
            # 筋の先端ほど薄くし、幅も揺らして一直線の線にならないようにする。
            strength = 0.30 * (1.0 - offset / length)
            sway = int(round(math.sin(offset * 0.21 + x) * 0.8))
            left = max(0, x + sway)
            color[row, left:left + width] *= 1.0 - strength

    # 床に近い裾ほど埃をかぶり、灰褐色へ寄せる。
    grime = np.clip((v - 0.72) / 0.28, 0.0, 1.0) * 0.45
    dust = np.array([0.20, 0.15, 0.13])
    color = color * (1.0 - grime[..., None]) + dust * grime[..., None]
    # 裾の近くに、かびの小さな点を散らす。
    mildew = (rng.random((LOGICAL, LOGICAL)) < 0.015) & (v > 0.80)
    color[mildew] = color[mildew] * 0.55 + np.array([0.16, 0.16, 0.10]) * 0.45

    # 画像は縦に約3倍引き伸ばして貼られるため、帯は行数を1/3程度に抑えて描く。
    color[:header_rows] = color[:header_rows] * 0.55
    stitch = np.arange(LOGICAL) % 3 == 0
    color[header_rows - 1, stitch] = np.array([0.46, 0.24, 0.22])
    hem_top = LOGICAL - hem_rows
    color[hem_top:] = color[hem_top:] * 0.70
    color[hem_top, stitch] = np.array([0.40, 0.21, 0.19])
    # 最下段の2行は列ごとにほつれの長さを変え、裾が不揃いにすり切れて見えるようにする。
    fray = rng.integers(0, 3, LOGICAL)
    for x in range(LOGICAL):
        for row in range(fray[x]):
            color[LOGICAL - 1 - row, x] *= 0.55

    color = np.clip(color, 0.0, 1.0)
    # 論理解像度の画素を6倍に拡大し、補間でぼけない粗い画素のまま保存する。
    large = np.repeat(np.repeat(color, 6, axis=0), 6, axis=1)
    rgba = np.ones((TEXTURE_SIZE, TEXTURE_SIZE, 4), dtype=np.float32)
    # Blenderの画像は下の行から格納されるため、上下を反転して書き込む。
    rgba[..., :3] = large[::-1]
    (OUT / 'textures').mkdir(exist_ok=True)
    image = bpy.data.images.new('T_Curtain_001', TEXTURE_SIZE, TEXTURE_SIZE, alpha=False)
    image.pixels.foreach_set(rgba.ravel())
    image.filepath_raw = str(OUT / 'textures/T_Curtain_001.png')
    image.file_format = 'PNG'
    image.save()
    return image


image = build_texture()
velvet = bpy.data.materials.new('MAT_Curtain_DustyVelvet_001')
velvet.use_nodes = True
shader = velvet.node_tree.nodes['Principled BSDF']
shader.inputs['Roughness'].default_value = 0.95
shader.inputs['Specular IOR Level'].default_value = 0.05
# Blenderの確認画像だけで使う起毛の光沢。エンジンのシェーダーには反映されない。
shader.inputs['Sheen Weight'].default_value = 0.15
texture_node = velvet.node_tree.nodes.new('ShaderNodeTexImage')
texture_node.image = image
texture_node.interpolation = 'Closest'
velvet.node_tree.links.new(texture_node.outputs['Color'], shader.inputs['Base Color'])

# 上端から裾へ向かう行ごとに、幅とひだの深さを少しずつ広げて、布の重みで裾が開く形にする。
vertices, faces, uvs = [], [], []
for row in range(ROWS + 1):
    t = row / ROWS
    width = WIDTH * (1.0 + (FLARE - 1.0) * t)
    depth = PLEAT_TOP + (PLEAT_BOTTOM - PLEAT_TOP) * t
    for column in range(COLUMNS + 1):
        u = column / COLUMNS
        # 偶数列を手前（-Y）の山、奇数列を奥の谷にして、片面の格子だけでひだを作る。
        y = -depth if column % 2 == 0 else depth
        vertices.append(((u - 0.5) * width, y, -HEIGHT * t))
for row in range(ROWS):
    for column in range(COLUMNS):
        a = row * (COLUMNS + 1) + column
        b = a + 1
        c = a + COLUMNS + 1
        d = c + 1
        faces.append((a, c, d, b))
        # 画像の上端を布の上端へ合わせ、横は布の幅全体に1回だけ貼る。
        uvs.append([(column / COLUMNS, 1 - row / ROWS), (column / COLUMNS, 1 - (row + 1) / ROWS),
                    ((column + 1) / COLUMNS, 1 - (row + 1) / ROWS), ((column + 1) / COLUMNS, 1 - row / ROWS)])

mesh = bpy.data.meshes.new('GEO_Curtain_001_Mesh')
mesh.from_pydata([tuple(value * S for value in point) for point in vertices], [], faces)
mesh.materials.append(velvet)
uv_layer = mesh.uv_layers.new(name='UVMap')
for polygon, values in zip(mesh.polygons, uvs):
    for loop, coord in zip(polygon.loop_indices, values):
        uv_layer.data[loop].uv = coord
bm = bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
assert all(face.calc_area() > 1e-12 for face in bm.faces)
# 片面の布なので、法線をそろえた後に正面（-Y）を向いているかを平均で確かめ、逆なら全面を反転する。
average_normal = sum((face.normal for face in bm.faces), Vector()) / len(bm.faces)
if average_normal.dot(Vector((0.0, -1.0, 0.0))) < 0.0:
    bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
for polygon in mesh.polygons:
    # ひだの山と谷で法線をつなぎ、少ない面数でも布の折り目が柔らかく見えるようにする。
    polygon.use_smooth = True
mesh.update()
# 全面スムーズのままだとFBXの法線が頂点単位（ByVertice）で書き出され、
# プロジェクトのAssimpが法線を読み込まず欠落する。同じ滑らかな法線を角単位のカスタム法線として持たせ、
# 照明用ランプと同じByPolygonVertex形式で書き出させる。
mesh.normals_split_custom_set_from_vertices([vertex.normal.copy() for vertex in mesh.vertices])
mesh.update()
assert mesh.normals_domain == 'CORNER'
curtain = bpy.data.objects.new('GEO_Curtain_001', mesh)
asset.objects.link(curtain)
curtain['scale_baked'] = S
curtain['mount_origin_ja'] = '上端のレール中央。Blender -Zへ垂れ下がり、-Yが正面。'
curtain['single_sided_ja'] = '片面のみ。描画側で裏面カリングを無効にして両面表示する。'
assert len(mesh.loops) == COLUMNS * ROWS * 4

# 当たり判定は布全体を覆う薄い箱で近似する。視線や調査Rayを遮るため、通常の配置では使わない想定。
low = [min(point[axis] for point in vertices) for axis in range(3)]
high = [max(point[axis] for point in vertices) for axis in range(3)]
bpy.ops.mesh.primitive_cube_add(size=1, location=tuple((low[a] + high[a]) * 0.5 * S for a in range(3)))
collision = bpy.context.object
collision.name = 'COL_Curtain_001'
collision.dimensions = tuple((high[a] - low[a]) * S for a in range(3))
bpy.ops.object.transform_apply(location=True, rotation=False, scale=True)
for collection in list(collision.users_collection):
    collection.objects.unlink(collision)
asset.objects.link(collision)
collision.hide_render = True
collision.display_type = 'WIRE'


def export_objects(objects, filename):
    """取付原点と相対テクスチャ参照を保ってDirectX用FBXを書き出す。"""
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT / filename), use_selection=True, object_types={'MESH'},
        axis_forward='-Z', axis_up='Y', apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
        use_triangles=False, path_mode='RELATIVE', embed_textures=False, bake_anim=False, add_leaf_bones=False)


export_objects([curtain], 'GEO_Curtain_001.fbx')
export_objects([collision], 'COL_Curtain_001.fbx')
collision.hide_set(True)
stats = {obj.name: {'vertices': len(obj.data.vertices), 'polygon_corners': len(obj.data.loops),
    'triangles': sum(len(p.vertices) - 2 for p in obj.data.polygons)} for obj in (curtain, collision)}

# ここから下は確認用。窓の両側に2枚を吊るし、PREVIEW_ONLYへ分けてFBXには含めない。
# 形状は左右対称なので、エンジンでの推奨配置と同じく反転せずに横へずらすだけにする。
# 負のScaleで反転すると巻き順が逆になり、両面描画での表裏判定と食い違うため避ける。
pair = bpy.data.objects.new('PREVIEW_CurtainPair', mesh)
preview.objects.link(pair)
gap = WIDTH * 1.25 * S
pair.location = (gap, 0.0, 0.0)
window_center = Vector((gap * 0.5, 0.0, -HEIGHT * 0.45 * S))


def preview_plane(name, size, location, color, emission=0.0):
    """確認画像の壁や窓の明かりに使う、正面を向いた板を作る。"""
    half_x, half_z = size[0] * 0.5, size[1] * 0.5
    plane_mesh = bpy.data.meshes.new(name + '_Mesh')
    plane_mesh.from_pydata([(-half_x, 0, -half_z), (half_x, 0, -half_z), (half_x, 0, half_z), (-half_x, 0, half_z)], [], [(0, 1, 2, 3)])
    plane = bpy.data.objects.new(name, plane_mesh)
    plane.location = location
    preview.objects.link(plane)
    plane_material = bpy.data.materials.new(name + '_Material')
    plane_material.use_nodes = True
    principled = plane_material.node_tree.nodes['Principled BSDF']
    principled.inputs['Base Color'].default_value = color
    principled.inputs['Roughness'].default_value = 0.9
    if emission > 0.0:
        principled.inputs['Emission Color'].default_value = color
        principled.inputs['Emission Strength'].default_value = emission
    plane.data.materials.append(plane_material)
    return plane


preview_plane('PREVIEW_Wall', (10.0, 10.0), (window_center.x, 0.30 * S, window_center.z), (0.07, 0.075, 0.07, 1.0))
preview_plane('PREVIEW_WindowGlow', (WIDTH * 1.1 * S, HEIGHT * 0.7 * S), (window_center.x, 0.25 * S, window_center.z),
              (0.32, 0.38, 0.48, 1.0), emission=1.4)
bpy.ops.mesh.primitive_cylinder_add(radius=0.012 * S, depth=(gap + WIDTH * 1.4 * S), location=(gap * 0.5, 0.0, 0.015 * S),
                                    rotation=(0.0, math.pi * 0.5, 0.0), vertices=8)
rail = bpy.context.object
rail.name = 'PREVIEW_CurtainRail'
for collection in list(rail.users_collection):
    collection.objects.unlink(rail)
preview.objects.link(rail)
rail_material = bpy.data.materials.new('PREVIEW_RailMaterial')
rail_material.use_nodes = True
rail_material.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.05, 0.045, 0.04, 1.0)
rail_material.node_tree.nodes['Principled BSDF'].inputs['Metallic'].default_value = 0.6
rail.data.materials.append(rail_material)

scene.world = bpy.data.worlds.new('CurtainPreviewWorld')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (0.085, 0.105, 0.12, 1.0)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = 0.55
target = window_center


def aim(obj):
    """カーテンの正面とひだの陰影が同時に見える方向へ向ける。"""
    obj.rotation_euler = (target - obj.location).to_track_quat('-Z', 'Y').to_euler()


camera = bpy.data.objects.new('PREVIEW_CurtainCamera', bpy.data.cameras.new('PREVIEW_CurtainCamera'))
preview.objects.link(camera)
camera.location = (target.x + 2.6 * S * 0.35, -3.2 * S, target.z + 0.25 * S)
aim(camera)
camera.data.type = 'ORTHO'
camera.data.ortho_scale = HEIGHT * S * 1.25
camera.data.clip_start = 0.001
scene.camera = camera
# 照明までの距離も倍率Sで伸びるため、明るさは距離の2乗を見込んだ値を直接指定する。
# すべて布の手前に置き、壁と布の間から照らして壁に不自然な光の筋が出るのを避ける。
for name, position, energy, size in [('Key', (-1.0, -1.8, 0.4), 520, 2.4), ('Fill', (1.6, -1.4, -0.6), 160, 1.8), ('Top', (0.3, -0.7, 1.3), 180, 1.6)]:
    light = bpy.data.lights.new('PREVIEW_' + name, 'AREA')
    light.energy = energy
    light.size = size * S
    light_object = bpy.data.objects.new(light.name, light)
    preview.objects.link(light_object)
    light_object.location = (target.x + position[0] * S, position[1] * S, target.z + position[2] * S)
    aim(light_object)

scene.render.engine = 'CYCLES'
scene.cycles.samples = 40
scene.cycles.use_denoising = True
scene.render.resolution_x = 1000
scene.render.resolution_y = 1100
scene.render.resolution_percentage = 100
scene.render.filepath = str(OUT / 'preview_curtain_v01.png')
scene.view_settings.view_transform = 'AgX'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.shading.type = 'MATERIAL'
            space.overlay.show_overlays = False
            space.clip_start = 0.001
            space.region_3d.view_location = target
            space.region_3d.view_distance = HEIGHT * S * 1.6
            space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective = 'ORTHO'
bpy.ops.object.select_all(action='DESELECT')
curtain.select_set(True)
bpy.context.view_layer.objects.active = curtain
image.pack()
image.filepath = '//textures/T_Curtain_001.png'
(OUT / 'curtain_manifest_v01.json').write_text(json.dumps({
    'stats': stats,
    'scale_baked': S,
    'design_size_m': {'top_width': WIDTH, 'bottom_width': WIDTH * FLARE, 'height': HEIGHT,
                      'pleat_depth_top': PLEAT_TOP, 'pleat_depth_bottom': PLEAT_BOTTOM},
    'grid': {'columns': COLUMNS, 'rows': ROWS},
    'design_bounds_xyz_m': [low, high],
    'mount_origin_ja': '上端のレール中央。Blender -Zへ垂れ下がり、-Yが正面。',
    'engine_axes_ja': 'Assimp読み込み後はYが上・上端がY=0・裾がY=-HEIGHT*S、正面は-Z。',
    'single_sided': True,
    'texture': 'textures/T_Curtain_001.png'}, ensure_ascii=False, indent=2), encoding='utf8')
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'curtain_v01.blend'))
bpy.ops.render.render(write_still=True)
print('CURTAIN_COMPLETE', json.dumps(stats))
