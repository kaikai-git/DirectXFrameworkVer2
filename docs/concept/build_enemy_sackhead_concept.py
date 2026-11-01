"""敵キャラクター「袋頭」のデザイン確認用コンセプトモデルを組み、3面図を描き出す。

ゲームで使う完成モデルではなく、形・比率・色・雰囲気を確認するための見本。
実行: blender.exe --background --factory-startup --python build_enemy_sackhead_concept.py
"""
import math
import random
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT_DIR = Path(__file__).resolve().parent
OUTPUT = OUT_DIR / "EnemySackHead_3view_v01.png"
random.seed(7)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

character = bpy.data.collections.new("Character")
scene.collection.children.link(character)
sheet = bpy.data.collections.new("Sheet")
scene.collection.children.link(sheet)


def use_collection(collection):
    """以降の追加先を指定したコレクションにする。"""
    layer = bpy.context.view_layer.layer_collection.children[collection.name]
    bpy.context.view_layer.active_layer_collection = layer


# ---------------------------------------------------------------- マテリアル

def principled(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    return mat, nodes, mat.node_tree.links, nodes["Principled BSDF"]


def layered_material(name, base, layers, roughness=0.85, metallic=0.0, weave_scale=0.0):
    """基本色の上に、ノイズで決めたまだらな汚れ（泥・錆・乾いた血）を順に重ねる。

    layers は (色, ノイズの細かさ, しきい値) の並び。しきい値が低いほど汚れが広がる。
    weave_scale を指定すると、縦横の帯を掛け合わせた織り目を色と凹凸に加える（麻袋用）。
    """
    mat, nodes, links, bsdf = principled(name)
    coord = nodes.new("ShaderNodeTexCoord")
    color_socket = None
    base_rgb = nodes.new("ShaderNodeRGB")
    base_rgb.outputs[0].default_value = (*base, 1)
    color_socket = base_rgb.outputs[0]
    for index, (color, scale, threshold) in enumerate(layers):
        noise = nodes.new("ShaderNodeTexNoise")
        # 層ごとに4次元目をずらし、同じ位置に汚れが重ならないようにする。
        noise.noise_dimensions = "4D"
        noise.inputs["Scale"].default_value = scale
        noise.inputs["Detail"].default_value = 8.0
        noise.inputs["W"].default_value = index * 3.7
        ramp = nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position = threshold
        ramp.color_ramp.elements[1].position = min(threshold + 0.08, 1.0)
        mix = nodes.new("ShaderNodeMixRGB")
        mix.inputs["Color2"].default_value = (*color, 1)
        links.new(coord.outputs["Object"], noise.inputs["Vector"])
        links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
        links.new(ramp.outputs["Color"], mix.inputs["Fac"])
        links.new(color_socket, mix.inputs["Color1"])
        color_socket = mix.outputs["Color"]
    if weave_scale > 0.0:
        # 寄りで見たときにプラスチックのような平らな面に見えないよう、粗い織り目を付ける。
        weave = nodes.new("ShaderNodeMath")
        weave.operation = "MULTIPLY"
        for socket, direction in enumerate(("X", "Z")):
            wave = nodes.new("ShaderNodeTexWave")
            wave.bands_direction = direction
            wave.inputs["Scale"].default_value = weave_scale
            wave.inputs["Distortion"].default_value = 2.0
            links.new(coord.outputs["Object"], wave.inputs["Vector"])
            links.new(wave.outputs["Fac"], weave.inputs[socket])
        darken = nodes.new("ShaderNodeMixRGB")
        darken.blend_type = "MULTIPLY"
        darken.inputs["Fac"].default_value = 0.45
        links.new(color_socket, darken.inputs["Color1"])
        links.new(weave.outputs["Value"], darken.inputs["Color2"])
        color_socket = darken.outputs["Color"]
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.6
        links.new(weave.outputs["Value"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    links.new(color_socket, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    return mat


def plaid_material():
    """彩度を落とした暗い赤のネルシャツ。細かい格子に、汚れと血の染みをかぶせる。"""
    mat, nodes, links, bsdf = principled("MAT_Flannel")
    coord = nodes.new("ShaderNodeTexCoord")
    bands = []
    for direction in ("X", "Z"):
        wave = nodes.new("ShaderNodeTexWave")
        wave.wave_type = "BANDS"
        wave.bands_direction = direction
        wave.wave_profile = "SAW"
        wave.inputs["Scale"].default_value = 15.0
        links.new(coord.outputs["Object"], wave.inputs["Vector"])
        step = nodes.new("ShaderNodeMath")
        step.operation = "GREATER_THAN"
        step.inputs[1].default_value = 0.55
        links.new(wave.outputs["Fac"], step.inputs[0])
        bands.append(step)
    both = nodes.new("ShaderNodeMath")
    both.operation = "ADD"
    links.new(bands[0].outputs["Value"], both.inputs[0])
    links.new(bands[1].outputs["Value"], both.inputs[1])
    scaled = nodes.new("ShaderNodeMath")
    scaled.operation = "MULTIPLY"
    scaled.inputs[1].default_value = 0.5
    links.new(both.outputs["Value"], scaled.inputs[0])
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "CONSTANT"
    ramp.color_ramp.elements[0].color = (0.15, 0.035, 0.03, 1)
    ramp.color_ramp.elements[1].position = 0.45
    ramp.color_ramp.elements[1].color = (0.075, 0.02, 0.018, 1)
    ramp.color_ramp.elements.new(0.9).color = (0.018, 0.014, 0.013, 1)
    links.new(scaled.outputs["Value"], ramp.inputs["Fac"])
    color_socket = ramp.outputs["Color"]
    for index, (color, scale, threshold) in enumerate((((0.13, 0.10, 0.07), 4.0, 0.58),
                                                       ((0.05, 0.008, 0.006), 6.0, 0.66))):
        noise = nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = scale
        noise.inputs["Detail"].default_value = 8.0
        noise.noise_dimensions = "4D"
        noise.inputs["W"].default_value = 10 + index
        mask = nodes.new("ShaderNodeValToRGB")
        mask.color_ramp.elements[0].position = threshold
        mask.color_ramp.elements[1].position = threshold + 0.1
        mix = nodes.new("ShaderNodeMixRGB")
        mix.inputs["Color2"].default_value = (*color, 1)
        links.new(coord.outputs["Object"], noise.inputs["Vector"])
        links.new(noise.outputs["Fac"], mask.inputs["Fac"])
        links.new(mask.outputs["Color"], mix.inputs["Fac"])
        links.new(color_socket, mix.inputs["Color1"])
        color_socket = mix.outputs["Color"]
    links.new(color_socket, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.92
    return mat


def flat_material(name, color, roughness=0.9, emission=0.0):
    mat, nodes, links, bsdf = principled(name)
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    if emission > 0.0:
        bsdf.inputs["Emission Color"].default_value = (*color, 1)
        bsdf.inputs["Emission Strength"].default_value = emission
    return mat


BLOOD = (0.055, 0.007, 0.006)
MUD = (0.10, 0.075, 0.05)
MAT_BURLAP = layered_material("MAT_Burlap", (0.25, 0.20, 0.14),
                              [((0.14, 0.105, 0.07), 3.0, 0.45), (MUD, 7.0, 0.55), ((0.07, 0.02, 0.013), 5.0, 0.62)],
                              roughness=0.97, weave_scale=55.0)
MAT_SHIRT = plaid_material()
MAT_PANTS = layered_material("MAT_Pants", (0.05, 0.065, 0.048), [(MUD, 5.0, 0.55), ((0.025, 0.03, 0.022), 9.0, 0.6)])
MAT_APRON = layered_material("MAT_Apron", (0.105, 0.068, 0.045),
                             [((0.06, 0.04, 0.028), 6.0, 0.45), (BLOOD, 2.6, 0.5), (BLOOD, 9.0, 0.62)], roughness=0.5)
MAT_GLOVE = layered_material("MAT_Glove", (0.022, 0.021, 0.021), [(BLOOD, 7.0, 0.6)], roughness=0.42)
MAT_BOOT = layered_material("MAT_Boot", (0.03, 0.026, 0.024), [(MUD, 6.0, 0.5)], roughness=0.75)
MAT_ROPE = layered_material("MAT_Rope", (0.30, 0.235, 0.15), [((0.15, 0.11, 0.07), 25.0, 0.45)])
MAT_VOID = flat_material("MAT_Void", (0.0, 0.0, 0.0), roughness=1.0)
MAT_TORN = flat_material("MAT_TornEdge", (0.07, 0.045, 0.03), roughness=1.0)
MAT_THREAD = flat_material("MAT_Thread", (0.035, 0.022, 0.016), roughness=1.0)
MAT_STAIN = flat_material("MAT_DriedBlood", (0.03, 0.008, 0.006), roughness=0.85)
MAT_CREASE = flat_material("MAT_Crease", (0.11, 0.085, 0.06), roughness=1.0)
MAT_BLADE = layered_material("MAT_Blade", (0.25, 0.245, 0.235),
                             [((0.17, 0.07, 0.03), 9.0, 0.5), (BLOOD, 4.0, 0.52)], roughness=0.45, metallic=0.8)
MAT_HANDLE = flat_material("MAT_Handle", (0.06, 0.04, 0.028), roughness=0.7)
MAT_GUIDE = flat_material("MAT_Guide", (0.30, 0.30, 0.32), roughness=1.0, emission=0.5)
MAT_TEXT = flat_material("MAT_Text", (0.78, 0.74, 0.68), roughness=1.0, emission=1.0)
MAT_GROUND = flat_material("MAT_Ground", (0.05, 0.05, 0.055), roughness=1.0)


# ---------------------------------------------------------------- 形の部品

def finish(obj, material, smooth=True):
    obj.data.materials.append(material)
    if smooth:
        for poly in obj.data.polygons:
            poly.use_smooth = True
    return obj


def segment(name, p0, p1, r0, r1, material, verts=8, scale_y=1.0):
    """2点の間に、根元と先端で太さの違う円柱を置く（手足や胴体）。"""
    p0, p1 = Vector(p0), Vector(p1)
    direction = p1 - p0
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r0, radius2=r1, depth=direction.length,
                                    location=(p0 + p1) / 2)
    obj = bpy.context.active_object
    obj.name = name
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(direction.normalized())
    obj.scale = (1.0, scale_y, 1.0)
    return finish(obj, material)


def box(name, size, location, material, rotation=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location, rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    return finish(obj, material, smooth=False)


def blob(name, radius, location, scale, material, subdivisions=2, jitter=0.0):
    """少しいびつな球。袋の頭・肩・結び目に使う。"""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivisions, radius=radius, location=location)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    if jitter > 0.0:
        for vertex in obj.data.vertices:
            vertex.co += Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-1, 1))) * jitter
    return finish(obj, material)


def ragged_ring(name, center, radius_top, radius_bottom, depth, material, verts=12, tear=0.02, scale_y=1.0):
    """下端を不揃いに破いた筒（袋の裾・袖口）。"""
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=radius_bottom, radius2=radius_top, depth=depth,
                                    location=center, end_fill_type="NOTHING")
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (1.0, scale_y, 1.0)
    for vertex in obj.data.vertices:
        if vertex.co.z < 0:
            vertex.co.z -= random.uniform(0.0, tear)
    obj.modifiers.new("Thickness", "SOLIDIFY").thickness = 0.006
    return finish(obj, material)


def mesh_object(name, build, material, smooth=False):
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    build(bm)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    character.objects.link(obj)
    return finish(obj, material, smooth)


# ---------------------------------------------------------------- 本体

use_collection(character)
LEFT, RIGHT = 1.0, -1.0  # 正面（-Y）を向いたキャラクターの左は+X、右は-X

# 脚: 細く長い作業ズボン。膝を少し曲げ、棒立ちに見えないようにする。
for side in (LEFT, RIGHT):
    hip = (0.11 * side, 0.0, 0.99)
    knee = (0.125 * side, -0.06, 0.54)
    ankle = (0.12 * side, -0.01, 0.10)
    segment(f"Thigh{side}", hip, knee, 0.083, 0.064, MAT_PANTS)
    segment(f"Shin{side}", knee, ankle, 0.062, 0.05, MAT_PANTS)
    blob(f"Knee{side}", 0.064, knee, (1, 1, 1), MAT_PANTS, subdivisions=1)
    box(f"Boot{side}", (0.115, 0.27, 0.11), (0.12 * side, -0.07, 0.055), MAT_BOOT)
    box(f"BootToe{side}", (0.105, 0.09, 0.075), (0.12 * side, -0.205, 0.042), MAT_BOOT,
        rotation=(math.radians(18), 0, 0))

# 腰と胴体: 背骨を大きく前へ倒し、猫背で頭が前に垂れたシルエットにする
segment("Pelvis", (0, 0.0, 0.94), (0, 0.0, 1.13), 0.15, 0.14, MAT_PANTS, verts=10, scale_y=0.68)
segment("Torso", (0, 0.0, 1.10), (0, -0.14, 1.53), 0.135, 0.175, MAT_SHIRT, verts=10, scale_y=0.62)
blob("BackHump", 0.15, (0, 0.005, 1.40), (0.85, 0.5, 0.75), MAT_SHIRT, subdivisions=2)

# 腕: なで肩から前に垂らし、手が膝の近くまで届く長さにする（人間に見えるが比率がおかしい程度）
ARM = {}
for side in (LEFT, RIGHT):
    shoulder = Vector((0.205 * side, -0.115, 1.48))
    elbow = Vector((0.265 * side, -0.07, 1.12))
    wrist = Vector((0.29 * side, -0.16, 0.79))
    middle = elbow.lerp(wrist, 0.45)
    ARM[side] = (shoulder, elbow, wrist)
    blob(f"Shoulder{side}", 0.06, shoulder, (1, 1, 0.9), MAT_SHIRT, subdivisions=1)
    segment(f"UpperArm{side}", shoulder, elbow, 0.058, 0.048, MAT_SHIRT)
    blob(f"Elbow{side}", 0.048, elbow, (1, 1, 1), MAT_SHIRT, subdivisions=1)
    segment(f"Sleeve{side}", elbow, middle, 0.048, 0.047, MAT_SHIRT)
    ragged_ring(f"Cuff{side}", middle + Vector((0, 0, 0.015)), 0.05, 0.056, 0.05, MAT_SHIRT, verts=10, tear=0.04)
    # 肘下までの長い革手袋にし、破れた袖口との境目を見せる
    segment(f"Gauntlet{side}", middle, wrist, 0.044, 0.041, MAT_GLOVE)

# 左手: 長い指を力なく垂らす
shoulder, elbow, wrist = ARM[LEFT]
box("PalmL", (0.032, 0.085, 0.10), wrist + Vector((0.0, -0.005, -0.06)), MAT_GLOVE)
for index, offset in enumerate((-0.035, -0.012, 0.012, 0.034)):
    base = wrist + Vector((-0.004, offset - 0.005, -0.11))
    length = 0.08 + 0.014 * (1 - abs(index - 1.5) / 1.5)
    middle = base + Vector((-0.006, -0.014, -length))
    tip = middle + Vector((-0.012, -0.026, -length * 0.85))
    segment(f"FingerL{index}a", base, middle, 0.012, 0.0105, MAT_GLOVE, verts=6)
    segment(f"FingerL{index}b", middle, tip, 0.0105, 0.007, MAT_GLOVE, verts=6)
segment("ThumbL", wrist + Vector((-0.015, -0.045, -0.07)), wrist + Vector((-0.03, -0.09, -0.14)), 0.012, 0.009,
        MAT_GLOVE, verts=6)

# 右手: 肉切り包丁を握った拳
shoulder, elbow, wrist = ARM[RIGHT]
fist = wrist + Vector((0.0, -0.01, -0.07))
box("FistR", (0.075, 0.09, 0.09), fist, MAT_GLOVE)
for index in range(4):
    box(f"KnuckleR{index}", (0.02, 0.03, 0.022), fist + Vector((0.018, -0.045, 0.03 - index * 0.022)), MAT_GLOVE)

# 包丁: 錆びて刃こぼれした大きな肉切り包丁。正面からも刃の面が見えるよう少しひねる。
segment("KnifeHandle", fist + Vector((0, -0.005, 0.07)), fist + Vector((0, -0.005, -0.06)), 0.018, 0.017,
        MAT_HANDLE, verts=8)
OUTLINE = [(0.0, 0.0), (-0.12, 0.0), (-0.123, -0.09), (-0.106, -0.102), (-0.123, -0.118), (-0.125, -0.215),
           (-0.104, -0.232), (-0.122, -0.248), (-0.12, -0.34), (-0.02, -0.35), (0.0, -0.31)]


def build_blade(bm):
    front = [bm.verts.new((-0.004, y, z)) for y, z in OUTLINE]
    back = [bm.verts.new((0.004, y, z)) for y, z in OUTLINE]
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    for i in range(len(OUTLINE)):
        j = (i + 1) % len(OUTLINE)
        bm.faces.new((front[i], front[j], back[j], back[i]))


blade = mesh_object("KnifeBlade", build_blade, MAT_BLADE)
blade.location = fist + Vector((0.0, 0.035, -0.065))
blade.rotation_euler = Euler((math.radians(-12), 0, math.radians(35)))


# 革のエプロン: 前に出た胸から垂れ、腰ひもで体に寄せ、膝下で裾が破れている
def build_apron(bm):
    rows, cols = 9, 5
    grid = []
    for r in range(rows):
        t = r / (rows - 1)
        z = 1.40 - t * 0.98
        if z > 1.13:
            y = -0.215 + (1.40 - z) / 0.27 * 0.10
            half_width = 0.125 + (1.40 - z) / 0.27 * 0.035
        else:
            y = -0.115 - (1.13 - z) / 0.71 * 0.045
            half_width = 0.16 + (1.13 - z) / 0.71 * 0.045
        row = []
        for c in range(cols):
            s = c / (cols - 1) * 2 - 1
            wrinkle = random.uniform(-0.007, 0.007) if 0 < c < cols - 1 and r > 2 else 0.0
            vz = z - (random.uniform(0.0, 0.06) if r == rows - 1 else 0.0)
            row.append(bm.verts.new((s * half_width, y + 0.045 * s * s + wrinkle, vz)))
        grid.append(row)
    for r in range(rows - 1):
        for c in range(cols - 1):
            bm.faces.new((grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]))


apron = mesh_object("Apron", build_apron, MAT_APRON, smooth=True)
apron.modifiers.new("Thickness", "SOLIDIFY").thickness = 0.01
for side in (LEFT, RIGHT):
    segment(f"ApronStrap{side}", (0.105 * side, -0.215, 1.40), (0.05 * side, -0.17, 1.55), 0.008, 0.008,
            MAT_APRON, verts=4)
bpy.ops.mesh.primitive_torus_add(major_radius=0.14, minor_radius=0.008, major_segments=16, minor_segments=4,
                                 location=(0, -0.01, 1.13))
belt = bpy.context.active_object
belt.name = "ApronTie"
belt.scale = (1.0, 0.68, 1.0)
finish(belt, MAT_APRON)

# 首と袋: 前へ垂れた首に麻袋をかぶせ、首元をロープできつく縛る
segment("Neck", (0, -0.15, 1.52), (0, -0.24, 1.64), 0.055, 0.05, MAT_BURLAP)
ragged_ring("SackSkirt", (0, -0.20, 1.545), 0.08, 0.185, 0.11, MAT_BURLAP, verts=14, tear=0.05, scale_y=0.8)

bpy.ops.mesh.primitive_torus_add(major_radius=0.072, minor_radius=0.013, major_segments=16, minor_segments=6,
                                 location=(0, -0.225, 1.605), rotation=(math.radians(-38), 0, 0))
rope = bpy.context.active_object
rope.name = "Rope"
finish(rope, MAT_ROPE)
knot = Vector((0.025, -0.285, 1.585))
blob("RopeKnot", 0.024, knot, (1.1, 0.9, 1.0), MAT_ROPE, subdivisions=1, jitter=0.004)
segment("RopeEnd0", knot, knot + Vector((0.03, -0.025, -0.21)), 0.011, 0.008, MAT_ROPE, verts=6)
segment("RopeEnd1", knot, knot + Vector((-0.02, -0.03, -0.15)), 0.011, 0.008, MAT_ROPE, verts=6)

# ここから作る頭の部品は、後でまとめて首の付け根を軸に傾ける
parts_before_head = set(character.objects)
HEAD = Vector((0, -0.27, 1.75))
SACK_RADII = Vector((0.15, 0.138, 0.192))
blob("Sack", 0.15, HEAD, (SACK_RADII.x / 0.15, SACK_RADII.y / 0.15, SACK_RADII.z / 0.15), MAT_BURLAP,
     subdivisions=3, jitter=0.005)
# 袋の角: 立てると猫の耳のようにかわいく見えるため、片方は横へ折れ、もう片方は力なく垂らす
segment("SackCornerL", HEAD + Vector((0.10, 0.01, 0.14)), HEAD + Vector((0.17, 0.03, 0.135)), 0.032, 0.008,
        MAT_BURLAP, verts=6, scale_y=0.4)
segment("SackCornerR", HEAD + Vector((-0.10, 0.0, 0.13)), HEAD + Vector((-0.165, -0.01, 0.06)), 0.032, 0.008,
        MAT_BURLAP, verts=6, scale_y=0.4)


def on_sack(x, z, lift):
    """袋の前面（楕円体）の上へ、顔の模様を貼り付ける位置を求める。"""
    u = x / SACK_RADII.x
    v = z / SACK_RADII.z
    depth = SACK_RADII.y * math.sqrt(max(0.0, 1.0 - u * u - v * v))
    return Vector((HEAD.x + x, HEAD.y - depth - lift, HEAD.z + z))


def sack_patch(name, outline, material, lift):
    """袋の表面に沿った不定形の面（目の穴・染み）。"""
    cx = sum(p[0] for p in outline) / len(outline)
    cz = sum(p[1] for p in outline) / len(outline)

    def build(bm):
        center = bm.verts.new(on_sack(cx, cz, lift))
        ring = [bm.verts.new(on_sack(x, z, lift)) for x, z in outline]
        for i in range(len(ring)):
            bm.faces.new((center, ring[(i + 1) % len(ring)], ring[i]))
    return mesh_object(name, build, material)


def sack_line(name, points, width, material, lift):
    """袋の表面に沿った細い帯（縫い糸・しわ）。"""
    def build(bm):
        pairs = []
        for i, (x, z) in enumerate(points):
            nx, nz = points[min(i + 1, len(points) - 1)]
            px, pz = points[max(i - 1, 0)]
            dx, dz = nx - px, nz - pz
            length = math.hypot(dx, dz) or 1.0
            ox, oz = -dz / length * width / 2, dx / length * width / 2
            pairs.append((bm.verts.new(on_sack(x + ox, z + oz, lift)), bm.verts.new(on_sack(x - ox, z - oz, lift))))
        for (a0, b0), (a1, b1) in zip(pairs, pairs[1:]):
            bm.faces.new((a0, a1, b1, b0))
    return mesh_object(name, build, material)


def jagged(cx, cz, rx, rz, count, roughness, tilt):
    """刃物で雑に切り抜いたような、ぎざぎざの輪郭。"""
    points = []
    for i in range(count):
        angle = i / count * math.tau
        scale = 1.0 + random.uniform(-roughness, roughness)
        x = math.cos(angle) * rx * scale
        z = math.sin(angle) * rz * scale
        points.append((cx + x * math.cos(tilt) - z * math.sin(tilt), cz + x * math.sin(tilt) + z * math.cos(tilt)))
    return points


# 目: 左右で大きさと高さが違い、奥は真っ黒で目そのものは見えない
for name, cx, cz, rx, rz, tilt in (("EyeL", 0.058, 0.03, 0.036, 0.028, 0.2), ("EyeR", -0.052, 0.052, 0.024, 0.015, -0.15)):
    outline = jagged(cx, cz, rx, rz, 11, 0.28, tilt)
    sack_patch(f"{name}Rim", [(cx + (x - cx) * 1.35, cz + (z - cz) * 1.4) for x, z in outline], MAT_TORN, 0.007)
    sack_patch(name, outline, MAT_VOID, 0.010)

# 口: 雑に縫い合わせた跡と、そこから垂れて乾いた血
seam = [(-0.075 + i * 0.03, -0.07 - 0.008 * math.sin(i * 1.7)) for i in range(6)]
sack_line("MouthSeam", seam, 0.006, MAT_THREAD, 0.009)
for index, (x, z) in enumerate(seam[:-1]):
    slant = 0.01 if index % 2 else -0.008
    sack_line(f"Stitch{index}", [(x + 0.012 - slant, z + 0.016), (x + 0.012 + slant, z - 0.016)], 0.005,
              MAT_THREAD, 0.010)
sack_patch("MouthBlood", [(-0.05, -0.078), (0.06, -0.084), (0.05, -0.1), (0.032, -0.098), (0.028, -0.15),
                          (0.017, -0.105), (0.002, -0.11), (-0.008, -0.165), (-0.02, -0.108), (-0.04, -0.1)],
           MAT_STAIN, 0.008)

# しわ: ロープで絞った首元から上へ放射状に寄るしわ
for index, x in enumerate((-0.09, -0.045, 0.0, 0.05, 0.095)):
    sack_line(f"Crease{index}", [(x * 0.65, -0.165), (x * 0.85, -0.13), (x, -0.095)], 0.005, MAT_CREASE, 0.007)

# 頭をうつむかせて横へ傾け、左右対称のマネキンのような硬さを崩す。
# 顔の模様は袋の表面に沿って作ってあるため、袋と一緒に首の付け根を軸に回す。
head_pivot = bpy.data.objects.new("HeadPivot", None)
head_pivot.location = (0, -0.245, 1.625)
character.objects.link(head_pivot)
pivot_inverse = Matrix.Translation(head_pivot.location).inverted()
for part in set(character.objects) - parts_before_head - {head_pivot}:
    part.parent = head_pivot
    part.matrix_parent_inverse = pivot_inverse
head_pivot.rotation_euler = (math.radians(9), math.radians(-11), 0)

# ---------------------------------------------------------------- 3面図の台紙

character_layer = bpy.context.view_layer.layer_collection.children[character.name]
use_collection(sheet)
VIEWS = (("FRONT", -1.75, 0.0), ("SIDE  (R)", 0.0, 90.0), ("BACK", 1.75, 180.0))
for label, x, angle in VIEWS:
    instance = bpy.data.objects.new(f"View_{label}", None)
    instance.instance_type = "COLLECTION"
    instance.instance_collection = character
    instance.location = (x, 0, 0)
    # 1台の正投影カメラで描くため、人物の側を回して正面・右側面・背面をカメラへ向ける。
    instance.rotation_euler = (0, 0, math.radians(angle))
    sheet.objects.link(instance)
character_layer.exclude = True


def text(body, location, size, align="CENTER"):
    bpy.ops.object.text_add(location=location, rotation=(math.radians(90), 0, 0))
    obj = bpy.context.active_object
    obj.data.body = body
    obj.data.size = size
    obj.data.align_x = align
    obj.data.materials.append(MAT_TEXT)
    return obj


for label, x, _ in VIEWS:
    text(label, (x, -0.6, -0.2), 0.11)
for height in (0.5, 1.0, 1.5, 2.0):
    box(f"Guide{height}", (5.2, 0.002, 0.004), (0.25, 0.6, height), MAT_GUIDE)
    text(f"{height:.1f} m", (-2.5, -0.6, height + 0.02), 0.06, align="LEFT")
box("Ground", (5.4, 2.0, 0.01), (0.25, 0.3, -0.005), MAT_GROUND)
text("ENEMY CONCEPT  -  SACK HEAD  v01", (-2.5, -0.6, 2.33), 0.11, align="LEFT")
text("Design reference only. Production model is built in T-pose.", (-2.5, -0.6, 2.21), 0.055, align="LEFT")

# ---------------------------------------------------------------- ライトとカメラ

world = bpy.data.worlds.new("World")
scene.world = world
world.use_nodes = True
background = world.node_tree.nodes["Background"]
background.inputs["Color"].default_value = (0.022, 0.022, 0.026, 1)
background.inputs["Strength"].default_value = 1.0
for name, energy, rotation, color in (
        ("Key", 3.4, (52, 0, -35), (1.0, 0.93, 0.85)),
        ("Fill", 0.8, (65, 0, 40), (0.75, 0.82, 1.0)),
        ("Rim", 2.2, (110, 0, 175), (0.85, 0.9, 1.0))):
    light = bpy.data.lights.new(name, "SUN")
    light.energy = energy
    light.color = color
    obj = bpy.data.objects.new(name, light)
    obj.rotation_euler = Euler([math.radians(v) for v in rotation])
    sheet.objects.link(obj)

camera_data = bpy.data.cameras.new("Camera")
camera_data.type = "ORTHO"
camera_data.ortho_scale = 5.5
camera = bpy.data.objects.new("Camera", camera_data)
camera.location = (0.25, -10.0, 1.08)
camera.rotation_euler = (math.radians(90), 0, 0)
sheet.objects.link(camera)
scene.camera = camera

scene.render.engine = "BLENDER_EEVEE_NEXT"
scene.render.resolution_x = 2400
scene.render.resolution_y = 1240
scene.eevee.taa_render_samples = 48
scene.render.filepath = str(OUTPUT)
bpy.ops.render.render(write_still=True)
print("SAVED", OUTPUT)

# 顔の寄り: 3面図の縮尺では目の穴や縫い目が小さく見えないため、正面の人物の頭を斜め前から写す。
for obj in sheet.objects:
    if obj.type in {"FONT", "MESH"}:
        obj.hide_render = True
face_camera_data = bpy.data.cameras.new("FaceCamera")
face_camera_data.lens = 85
face_camera = bpy.data.objects.new("FaceCamera", face_camera_data)
sheet.objects.link(face_camera)
face_target = Vector((-1.75, -0.29, 1.72))
face_camera.location = face_target + Vector((0.42, -1.05, 0.10))
face_camera.rotation_mode = "QUATERNION"
face_camera.rotation_quaternion = (face_target - face_camera.location).to_track_quat("-Z", "Y")
scene.camera = face_camera
scene.render.resolution_x = 1000
scene.render.resolution_y = 1000
face_output = OUT_DIR / "EnemySackHead_face_v01.png"
scene.render.filepath = str(face_output)
bpy.ops.render.render(write_still=True)
print("SAVED", face_output)
