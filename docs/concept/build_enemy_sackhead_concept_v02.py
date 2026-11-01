"""敵キャラクター「袋頭」のデザイン確認用コンセプトモデル v02 を組み、キービジュアルと3面図を描き出す。

ゲームで使う完成モデルではなく、形・比率・質感・雰囲気を確認するための見本。
体はSkin（骨格の線に太さを与えて1つの体として生やす）で作り、袋は回転体を変形して作る。

実行: blender.exe --background --factory-startup --python build_enemy_sackhead_concept_v02.py -- [preview]
  preview を付けると、低解像度・低サンプルで素早く確認用に描き出す。
"""
import math
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector, noise

OUT_DIR = Path(__file__).resolve().parent
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
PREVIEW = "preview" in ARGS
SUFFIX = "_preview" if PREVIEW else ""
random.seed(11)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
character = bpy.data.collections.new("Character")
scene.collection.children.link(character)
stage = bpy.data.collections.new("Stage")
scene.collection.children.link(stage)


def link(obj, collection=character):
    collection.objects.link(obj)
    return obj


def evaluated_copy(obj):
    """モディファイアを反映した形を新しいメッシュとして取り出し、元の物体へ差し替える。"""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    depsgraph.update()
    mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(depsgraph), preserve_all_data_layers=True,
                                           depsgraph=depsgraph)
    obj.modifiers.clear()
    obj.data = mesh
    return obj


def smooth(obj):
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj


# ================================================================ マテリアル

def new_material(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    return mat, nodes, links, nodes["Principled BSDF"]


def noise_mask(nodes, links, coord, scale, threshold, softness=0.08, w=0.0, detail=8.0, stretch=None):
    """オブジェクト座標のノイズから、まだらな汚れの範囲（0〜1）を作る。

    stretch で座標の倍率を軸ごとに変えると、縦に垂れた筋のような汚れになる。
    """
    tex = nodes.new("ShaderNodeTexNoise")
    tex.noise_dimensions = "4D"
    tex.inputs["Scale"].default_value = scale
    tex.inputs["Detail"].default_value = detail
    tex.inputs["W"].default_value = w
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = threshold
    ramp.color_ramp.elements[1].position = min(threshold + softness, 1.0)
    if stretch:
        mapping = nodes.new("ShaderNodeMapping")
        mapping.inputs["Scale"].default_value = stretch
        links.new(coord.outputs["Object"], mapping.inputs["Vector"])
        links.new(mapping.outputs["Vector"], tex.inputs["Vector"])
    else:
        links.new(coord.outputs["Object"], tex.inputs["Vector"])
    links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
    return ramp.outputs["Color"]


def mix(nodes, links, fac, a, b, blend="MIX"):
    node = nodes.new("ShaderNodeMixRGB")
    node.blend_type = blend
    if isinstance(fac, float):
        node.inputs["Fac"].default_value = fac
    else:
        links.new(fac, node.inputs["Fac"])
    for socket, value in ((node.inputs["Color1"], a), (node.inputs["Color2"], b)):
        if isinstance(value, tuple):
            socket.default_value = (*value, 1)
        else:
            links.new(value, socket)
    return node.outputs["Color"]


def bump_from(nodes, links, height, strength, bsdf):
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    links.new(height, bump.inputs["Height"])
    links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])


BLOOD_DRY = (0.045, 0.006, 0.005)
BLOOD_WET = (0.15, 0.01, 0.008)
MUD = (0.075, 0.058, 0.04)


def burlap_material():
    """麻袋。粗い織り目の凹凸、まだらな汚れ、頂点色で塗った血と目の周りの汚れを重ねる。"""
    mat, nodes, links, bsdf = new_material("MAT_Burlap")
    coord = nodes.new("ShaderNodeTexCoord")
    weave = nodes.new("ShaderNodeMath")
    weave.operation = "MULTIPLY"
    for socket, direction in enumerate(("X", "Z")):
        wave = nodes.new("ShaderNodeTexWave")
        wave.bands_direction = direction
        wave.inputs["Scale"].default_value = 220.0
        wave.inputs["Distortion"].default_value = 7.0
        wave.inputs["Detail"].default_value = 1.0
        links.new(coord.outputs["Object"], wave.inputs["Vector"])
        links.new(wave.outputs["Fac"], weave.inputs[socket])
    color = (0.23, 0.18, 0.12)
    color = mix(nodes, links, noise_mask(nodes, links, coord, 3.0, 0.42, w=1), color, (0.13, 0.095, 0.06))
    color = mix(nodes, links, noise_mask(nodes, links, coord, 9.0, 0.55, w=2), color, MUD)
    color = mix(nodes, links, 0.25, color, weave.outputs["Value"], blend="MULTIPLY")
    stain = nodes.new("ShaderNodeAttribute")
    stain.attribute_name = "Stain"
    split = nodes.new("ShaderNodeSeparateColor")
    links.new(stain.outputs["Color"], split.inputs["Color"])
    breakup = noise_mask(nodes, links, coord, 40.0, 0.15, softness=0.4, w=3)
    blood_fac = nodes.new("ShaderNodeMath")
    blood_fac.operation = "MULTIPLY"
    links.new(split.outputs["Red"], blood_fac.inputs[0])
    links.new(breakup, blood_fac.inputs[1])
    color = mix(nodes, links, blood_fac.outputs["Value"], color, BLOOD_DRY)
    dirt = nodes.new("ShaderNodeMath")
    dirt.operation = "MULTIPLY"
    dirt.inputs[1].default_value = 0.8
    links.new(split.outputs["Green"], dirt.inputs[0])
    color = mix(nodes, links, dirt.outputs["Value"], color, (0.03, 0.02, 0.014))
    links.new(color, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.96
    bump_from(nodes, links, weave.outputs["Value"], 0.3, bsdf)
    return mat


def flannel_material():
    """色あせた暗い赤のネルシャツ。細かい格子に、汗じみ・泥・血の染みを重ねる。"""
    mat, nodes, links, bsdf = new_material("MAT_Flannel")
    coord = nodes.new("ShaderNodeTexCoord")
    total = None
    for direction in ("X", "Z"):
        wave = nodes.new("ShaderNodeTexWave")
        wave.bands_direction = direction
        wave.wave_profile = "SAW"
        wave.inputs["Scale"].default_value = 17.0
        links.new(coord.outputs["Object"], wave.inputs["Vector"])
        step = nodes.new("ShaderNodeMath")
        step.operation = "GREATER_THAN"
        step.inputs[1].default_value = 0.55
        links.new(wave.outputs["Fac"], step.inputs[0])
        if total is None:
            total = step
        else:
            add = nodes.new("ShaderNodeMath")
            add.operation = "ADD"
            links.new(total.outputs["Value"], add.inputs[0])
            links.new(step.outputs["Value"], add.inputs[1])
            total = add
    half = nodes.new("ShaderNodeMath")
    half.operation = "MULTIPLY"
    half.inputs[1].default_value = 0.5
    links.new(total.outputs["Value"], half.inputs[0])
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "CONSTANT"
    ramp.color_ramp.elements[0].color = (0.10, 0.02, 0.018, 1)
    ramp.color_ramp.elements[1].position = 0.45
    ramp.color_ramp.elements[1].color = (0.048, 0.012, 0.011, 1)
    ramp.color_ramp.elements.new(0.9).color = (0.016, 0.012, 0.011, 1)
    links.new(half.outputs["Value"], ramp.inputs["Fac"])
    color = ramp.outputs["Color"]
    color = mix(nodes, links, noise_mask(nodes, links, coord, 4.0, 0.55, w=4), color, (0.09, 0.07, 0.05))
    color = mix(nodes, links, noise_mask(nodes, links, coord, 7.0, 0.66, w=5), color, BLOOD_DRY)
    links.new(color, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.93
    fuzz = nodes.new("ShaderNodeTexNoise")
    fuzz.inputs["Scale"].default_value = 300.0
    links.new(coord.outputs["Object"], fuzz.inputs["Vector"])
    bump_from(nodes, links, fuzz.outputs["Fac"], 0.15, bsdf)
    return mat


def mottled(name, base, layers, roughness=0.8, metallic=0.0, bump=0.0, bump_scale=20.0):
    """基本色に、(色, 細かさ, しきい値[, 軸ごとの倍率]) の汚れを順に重ねた汎用の素材。"""
    mat, nodes, links, bsdf = new_material(name)
    coord = nodes.new("ShaderNodeTexCoord")
    color = base
    for index, layer in enumerate(layers):
        layer_color, scale, threshold = layer[:3]
        stretch = layer[3] if len(layer) > 3 else None
        mask = noise_mask(nodes, links, coord, scale, threshold, w=10 + index, stretch=stretch)
        color = mix(nodes, links, mask, color, layer_color)
    if isinstance(color, tuple):
        bsdf.inputs["Base Color"].default_value = (*color, 1)
    else:
        links.new(color, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if bump > 0.0:
        grain = nodes.new("ShaderNodeTexNoise")
        grain.inputs["Scale"].default_value = bump_scale
        links.new(coord.outputs["Object"], grain.inputs["Vector"])
        bump_from(nodes, links, grain.outputs["Fac"], bump, bsdf)
    return mat


def plain(name, color, roughness=0.9, metallic=0.0, emission=0.0):
    mat, nodes, links, bsdf = new_material(name)
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if emission > 0.0:
        bsdf.inputs["Emission Color"].default_value = (*color, 1)
        bsdf.inputs["Emission Strength"].default_value = emission
    return mat


MAT_BURLAP = burlap_material()
MAT_FLANNEL = flannel_material()
MAT_PANTS = mottled("MAT_Pants", (0.042, 0.052, 0.037),
                    [(MUD, 5.0, 0.52), ((0.022, 0.026, 0.019), 11.0, 0.58), (BLOOD_DRY, 6.0, 0.7)], bump=0.1, bump_scale=200)
MAT_GLOVE = mottled("MAT_Glove", (0.02, 0.018, 0.017), [(BLOOD_WET, 6.0, 0.62), ((0.05, 0.04, 0.035), 15.0, 0.6)],
                    roughness=0.5, bump=0.35, bump_scale=45)
MAT_BOOT = mottled("MAT_Boot", (0.028, 0.022, 0.019), [(MUD, 5.0, 0.45), ((0.12, 0.09, 0.06), 12.0, 0.62)],
                   roughness=0.6, bump=0.2, bump_scale=40)
MAT_APRON = mottled("MAT_Apron", (0.06, 0.04, 0.028),
                    [((0.05, 0.032, 0.022), 5.0, 0.45), (BLOOD_DRY, 2.4, 0.46, (1.0, 1.0, 0.3)),
                     (BLOOD_WET, 6.0, 0.52, (1.0, 1.0, 0.15)), ((0.10, 0.07, 0.05), 30.0, 0.7)],
                    roughness=0.62, bump=0.3, bump_scale=35)
MAT_ROPE = mottled("MAT_Rope", (0.15, 0.115, 0.072), [((0.12, 0.09, 0.055), 30.0, 0.45), (BLOOD_DRY, 6.0, 0.68)],
                   bump=0.6, bump_scale=120)
MAT_THREAD = plain("MAT_Thread", (0.02, 0.014, 0.011), roughness=0.8)
MAT_VOID = plain("MAT_Void", (0.0, 0.0, 0.0), roughness=1.0)
MAT_WET_EYE = plain("MAT_WetEye", (0.02, 0.012, 0.01), roughness=0.05)
MAT_BLADE = mottled("MAT_Blade", (0.32, 0.31, 0.3),
                    [((0.15, 0.06, 0.025), 10.0, 0.48), ((0.07, 0.035, 0.02), 25.0, 0.55), (BLOOD_WET, 3.5, 0.5),
                     (BLOOD_DRY, 9.0, 0.55)], roughness=0.32, metallic=0.9, bump=0.2, bump_scale=60)
MAT_HANDLE = mottled("MAT_Handle", (0.05, 0.032, 0.022), [((0.02, 0.012, 0.008), 20.0, 0.5)], roughness=0.6)
MAT_RIVET = plain("MAT_Rivet", (0.35, 0.3, 0.25), roughness=0.4, metallic=1.0)


# ================================================================ 体（Skinで1つにつながった体を生やす）

LEFT, RIGHT = 1.0, -1.0  # 正面（-Y）を向いた人物の左は+X、右は-X
J = {
    "Pelvis": ((0, 0.0, 1.00), (0.155, 0.11)),
    "Spine1": ((0, -0.005, 1.14), (0.13, 0.095)),
    "Spine2": ((0, -0.04, 1.28), (0.145, 0.10)),
    "Chest": ((0, -0.10, 1.40), (0.16, 0.115)),
    "NeckBase": ((0, -0.18, 1.50), (0.068, 0.064)),
    "NeckTop": ((0, -0.268, 1.585), (0.05, 0.05)),
}
for side, tag in ((LEFT, "L"), (RIGHT, "R")):
    J.update({
        f"Clavicle{tag}": ((0.09 * side, -0.12, 1.455), (0.07, 0.06)),
        f"Shoulder{tag}": ((0.19 * side, -0.125, 1.435), (0.064, 0.06)),
        f"Elbow{tag}": ((0.245 * side, -0.085, 1.10), (0.05, 0.048)),
        f"Wrist{tag}": ((0.272 * side, -0.17, 0.79), (0.04, 0.038)),
        f"Hip{tag}": ((0.10 * side, 0.0, 0.96), (0.09, 0.09)),
        f"Knee{tag}": ((0.118 * side, -0.065, 0.53), (0.064, 0.064)),
        f"Ankle{tag}": ((0.12 * side, -0.015, 0.10), (0.052, 0.05)),
        # ブーツ: かかとと甲を分けて作り、靴下のような細い足先に見えないようにする
        f"Heel{tag}": ((0.12 * side, 0.03, 0.045), (0.05, 0.042)),
        f"Ball{tag}": ((0.122 * side, -0.15, 0.05), (0.06, 0.045)),
        f"Toe{tag}": ((0.124 * side, -0.215, 0.045), (0.055, 0.04)),
    })
BONES = [("Pelvis", "Spine1"), ("Spine1", "Spine2"), ("Spine2", "Chest"), ("Chest", "NeckBase"),
         ("NeckBase", "NeckTop")]
for tag in ("L", "R"):
    BONES += [("Chest", f"Clavicle{tag}"), (f"Clavicle{tag}", f"Shoulder{tag}"), (f"Shoulder{tag}", f"Elbow{tag}"),
              (f"Elbow{tag}", f"Wrist{tag}"), ("Pelvis", f"Hip{tag}"), (f"Hip{tag}", f"Knee{tag}"),
              (f"Knee{tag}", f"Ankle{tag}"), (f"Ankle{tag}", f"Ball{tag}"), (f"Ball{tag}", f"Toe{tag}"),
              (f"Ankle{tag}", f"Heel{tag}")]


def skin_object(name, joints, bones, root, material, levels=2):
    """関節の位置と太さから、Skin + 細分化でなめらかにつながった形を作る。"""
    names = list(joints)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([joints[n][0] for n in names], [(names.index(a), names.index(b)) for a, b in bones], [])
    obj = link(bpy.data.objects.new(name, mesh))
    skin = obj.modifiers.new("Skin", "SKIN")
    skin.branch_smoothing = 0.6
    if not obj.data.skin_vertices:
        obj.data.skin_vertices.new()
    for index, n in enumerate(names):
        radius = joints[n][1]
        obj.data.skin_vertices[0].data[index].radius = radius if isinstance(radius, tuple) else (radius, radius)
    obj.data.skin_vertices[0].data[names.index(root)].use_root = True
    obj.modifiers.new("Subdivision", "SUBSURF").levels = levels
    obj.data.materials.append(material)
    return smooth(evaluated_copy(obj))


body = skin_object("Body", J, BONES, "Pelvis", MAT_FLANNEL)
for material in (MAT_PANTS, MAT_GLOVE, MAT_BOOT):
    body.data.materials.append(material)

SPINE = [J[n][0] for n in ("Pelvis", "Spine1", "Spine2", "Chest", "NeckBase")]


def spine_y(z):
    """高さzにおける背骨の前後位置。胴の厚みを背骨基準で潰すために使う。"""
    for (_, y0, z0), (_, y1, z1) in zip(SPINE, SPINE[1:]):
        if z0 <= z <= z1:
            return y0 + (y1 - y0) * (z - z0) / (z1 - z0)
    return SPINE[0][1] if z < SPINE[0][2] else SPINE[-1][1]


# 胴は前後に薄い楕円にする（Skinの太さは円に近いため、後から背骨基準で前後方向だけ縮める）
for vertex in body.data.vertices:
    co = vertex.co
    if abs(co.x) < 0.2 and 0.95 < co.z < 1.5:
        center = spine_y(co.z)
        co.y = center + (co.y - center) * 0.78

SLEEVE_END = Vector(J["ElbowL"][0]).lerp(Vector(J["WristL"][0]), 0.85)
for poly in body.data.polygons:
    c = poly.center
    if c.z < 0.15 and abs(c.x) > 0.04:
        poly.material_index = 3  # ブーツ
    elif abs(c.x) > 0.19 and c.z < SLEEVE_END.z:
        poly.material_index = 2  # 手首の革手袋
    elif c.z < 1.08 and abs(c.x) < 0.205:
        poly.material_index = 1  # 作業ズボン
    else:
        poly.material_index = 0  # ネルシャツ

# 布のたるみ: 体全体に細かい起伏を足して、つるっとした人形の肌に見えないようにする
for vertex in body.data.vertices:
    vertex.co += vertex.normal * noise.noise(vertex.co * 14.0) * 0.006


def ring(name, center, direction, radius_top, radius_bottom, depth, material, tear=0.03, verts=18):
    """袖口や裾の、端を不揃いに破いた筒。"""
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=radius_bottom, radius2=radius_top, depth=depth,
                                    end_fill_type="NOTHING")
    obj = bpy.context.active_object
    obj.name = name
    for vertex in obj.data.vertices:
        if vertex.co.z < 0:
            vertex.co.z -= random.uniform(0.0, tear)
            vertex.co.x *= random.uniform(0.95, 1.12)
    obj.matrix_world = Matrix.Translation(center) @ Vector((0, 0, 1)).rotation_difference(direction).to_matrix().to_4x4()
    obj.modifiers.new("Thickness", "SOLIDIFY").thickness = 0.005
    obj.data.materials.append(material)
    bpy.context.collection.objects.unlink(obj)
    link(obj)
    return smooth(evaluated_copy(obj))


for tag in ("L", "R"):
    elbow, wrist = Vector(J[f"Elbow{tag}"][0]), Vector(J[f"Wrist{tag}"][0])
    ring(f"Cuff{tag}", elbow.lerp(wrist, 0.83), (elbow - wrist).normalized(), 0.046, 0.054, 0.05, MAT_FLANNEL, tear=0.04)

# ---------------------------------------------------------------- 手

def hand(tag, joints, bones):
    obj = skin_object(f"Hand{tag}", joints, bones, "Wrist", MAT_GLOVE, levels=2)
    return obj


wrist_l = Vector(J["WristL"][0])
left_joints = {"Wrist": (wrist_l, 0.038), "Palm": (wrist_l + Vector((0.006, -0.012, -0.075)), (0.04, 0.02))}
left_bones = [("Wrist", "Palm")]
# 左手: 長い指を力なく垂らす（人間より長く細い指で、比率の違和感を出す）
# 指ごとに曲がり具合と開きを変え、フォークのように平行に並んで見えないようにする
for index, (offset, curl, spread) in enumerate(((-0.03, 1.3, -0.012), (-0.01, 0.8, -0.004), (0.01, 1.1, 0.004),
                                                (0.028, 1.6, 0.012))):
    length = 0.075 + 0.015 * (1 - abs(index - 1.5) / 1.5)
    base = wrist_l + Vector((0.008, -0.012 + offset, -0.115))
    middle = base + Vector((-0.006 * curl, spread, -length))
    distal = middle + Vector((-0.012 * curl, spread * 0.6 - 0.004, -length * 0.8))
    tip = distal + Vector((-0.016 * curl, -0.006, -length * 0.5))
    left_joints.update({f"F{index}a": (base, 0.0135), f"F{index}b": (middle, 0.0115), f"F{index}c": (distal, 0.0095),
                        f"F{index}d": (tip, 0.0065)})
    left_bones += [("Palm", f"F{index}a"), (f"F{index}a", f"F{index}b"), (f"F{index}b", f"F{index}c"),
                   (f"F{index}c", f"F{index}d")]
left_joints.update({"Ta": (wrist_l + Vector((-0.012, -0.04, -0.06)), 0.013),
                    "Tb": (wrist_l + Vector((-0.02, -0.07, -0.11)), 0.011),
                    "Tc": (wrist_l + Vector((-0.025, -0.08, -0.15)), 0.008)})
left_bones += [("Palm", "Ta"), ("Ta", "Tb"), ("Tb", "Tc")]
hand("L", left_joints, left_bones)

wrist_r = Vector(J["WristR"][0])
fist = wrist_r + Vector((-0.005, -0.02, -0.08))
right_joints = {"Wrist": (wrist_r, 0.038), "Palm": (fist, (0.042, 0.03))}
right_bones = [("Wrist", "Palm")]
# 右手: 包丁の柄を握り込んだ拳。指を柄の前へ巻き付ける。
HANDLE_AXIS_X, HANDLE_AXIS_Y = fist.x, fist.y - 0.03
for index in range(4):
    z = fist.z + 0.03 - index * 0.022
    knuckle = Vector((fist.x - 0.022, fist.y - 0.03, z))
    middle = Vector((HANDLE_AXIS_X - 0.012, HANDLE_AXIS_Y - 0.03, z - 0.004))
    tip = Vector((HANDLE_AXIS_X + 0.018, HANDLE_AXIS_Y - 0.022, z - 0.006))
    right_joints.update({f"F{index}a": (knuckle, 0.013), f"F{index}b": (middle, 0.012), f"F{index}c": (tip, 0.01)})
    right_bones += [("Palm", f"F{index}a"), (f"F{index}a", f"F{index}b"), (f"F{index}b", f"F{index}c")]
right_joints.update({"Ta": (fist + Vector((0.02, -0.03, 0.035)), 0.014),
                     "Tb": (Vector((HANDLE_AXIS_X + 0.02, HANDLE_AXIS_Y - 0.02, fist.z + 0.05)), 0.012)})
right_bones += [("Palm", "Ta"), ("Ta", "Tb")]
hand("R", right_joints, right_bones)

# ---------------------------------------------------------------- 肉切り包丁

KNIFE_GRIP = Vector((HANDLE_AXIS_X, HANDLE_AXIS_Y, fist.z))
BLADE_TOP = KNIFE_GRIP + Vector((0, 0.035, -0.045))
OUTLINE = [(0.0, 0.0), (-0.13, 0.0), (-0.134, -0.10), (-0.114, -0.112), (-0.134, -0.126), (-0.138, -0.235),
           (-0.112, -0.252), (-0.133, -0.268), (-0.13, -0.345), (-0.03, -0.355), (0.0, -0.32)]


def build_blade(bm):
    front = [bm.verts.new((-0.0035, y, z)) for y, z in OUTLINE]
    back = [bm.verts.new((0.0035, y, z)) for y, z in OUTLINE]
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    for i in range(len(OUTLINE)):
        j = (i + 1) % len(OUTLINE)
        bm.faces.new((front[i], front[j], back[j], back[i]))


blade_mesh = bpy.data.meshes.new("Blade")
bm = bmesh.new()
build_blade(bm)
bm.to_mesh(blade_mesh)
bm.free()
blade = link(bpy.data.objects.new("Blade", blade_mesh))
blade.data.materials.append(MAT_BLADE)
blade.modifiers.new("Bevel", "BEVEL").width = 0.0015
blade.location = BLADE_TOP
evaluated_copy(blade)

# 柄は拳の上へ突き出し、鋲の付いた柄尻が見えるようにする
bpy.ops.mesh.primitive_cube_add(size=1.0, location=KNIFE_GRIP + Vector((0, 0, 0.03)))
handle = bpy.context.active_object
handle.name = "Handle"
for vertex in handle.data.vertices:
    vertex.co = Vector((vertex.co.x * 0.022, vertex.co.y * 0.03, vertex.co.z * 0.15))
handle.modifiers.new("Bevel", "BEVEL").width = 0.005
handle.data.materials.append(MAT_HANDLE)
bpy.context.collection.objects.unlink(handle)
link(handle)
evaluated_copy(handle)
knife_parts = [blade, handle]
for z in (0.08, 0.045):
    bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=0.0045, depth=0.026, location=KNIFE_GRIP + Vector((0, 0, z)),
                                        rotation=(0, math.radians(90), 0))
    rivet = bpy.context.active_object
    rivet.data.materials.append(MAT_RIVET)
    bpy.context.collection.objects.unlink(rivet)
    knife_parts.append(link(rivet))
# 握りを軸に包丁全体をひねって前へ傾け、斜め前から刃の面が見えるようにする
knife_pivot = link(bpy.data.objects.new("KnifePivot", None))
knife_pivot.location = KNIFE_GRIP
for part in knife_parts:
    part.parent = knife_pivot
    part.matrix_parent_inverse = Matrix.Translation(KNIFE_GRIP).inverted()
knife_pivot.rotation_euler = (math.radians(-10), 0, math.radians(28))

# ---------------------------------------------------------------- 革のエプロン

def build_apron():
    rows, cols = 18, 11
    mesh = bpy.data.meshes.new("Apron")
    bm = bmesh.new()
    grid = []
    for r in range(rows):
        t = r / (rows - 1)
        z = 1.38 - t * 0.96
        if z > 1.10:
            k = (1.38 - z) / 0.28
            y_center = -0.20 + 0.08 * k
            half = 0.12 + 0.04 * k
        else:
            k = (1.10 - z) / 0.68
            y_center = -0.12 - 0.065 * k
            half = 0.16 + 0.05 * k
        row = []
        for c in range(cols):
            s = c / (cols - 1) * 2 - 1
            y = y_center + 0.06 * s * s
            if z < 1.10:
                # 腰ひもから下は、ゆるい縦のひだを作って革の重さで垂れた感じにする
                y += (0.022 * math.sin(s * math.pi * 2.5 + 0.7) + 0.008 * math.sin(s * math.pi * 6.0 + 1.9)) * min(1.0, (1.10 - z) / 0.25)
            vz = z - (random.uniform(0.0, 0.05) if r == rows - 1 else 0.0)
            row.append(bm.verts.new((s * half, y, vz)))
        grid.append(row)
    for r in range(rows - 1):
        for c in range(cols - 1):
            bm.faces.new((grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]))
    bm.to_mesh(mesh)
    bm.free()
    obj = link(bpy.data.objects.new("Apron", mesh))
    obj.modifiers.new("Thickness", "SOLIDIFY").thickness = 0.007
    obj.modifiers.new("Subdivision", "SUBSURF").levels = 2
    obj.data.materials.append(MAT_APRON)
    return smooth(evaluated_copy(obj))


build_apron()

# 胸ポケット: のっぺりした革の面に、使い込まれた道具らしい手がかりを足す
bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.035, -0.188, 1.25), rotation=(math.radians(-17), 0, 0))
pocket = bpy.context.active_object
pocket.name = "ApronPocket"
for vertex in pocket.data.vertices:
    vertex.co = Vector((vertex.co.x * 0.13, vertex.co.y * 0.008, vertex.co.z * 0.10))
pocket.modifiers.new("Bevel", "BEVEL").width = 0.003
pocket.data.materials.append(MAT_APRON)
bpy.context.collection.objects.unlink(pocket)
link(pocket)


def tube(name, points, radius, material, resolution=4):
    """点列に沿った丸い紐（ロープ・縫い糸・エプロンのひも）。"""
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius
    curve.bevel_resolution = resolution
    curve.use_fill_caps = True
    spline = curve.splines.new("NURBS")
    spline.points.add(len(points) - 1)
    for point, co in zip(spline.points, points):
        point.co = (*co, 1.0)
    spline.use_endpoint_u = True
    spline.order_u = min(3, len(points))
    obj = link(bpy.data.objects.new(name, curve))
    obj.data.materials.append(material)
    return obj


for side in (LEFT, RIGHT):
    tube(f"ApronStrap{side}", [(0.115 * side, -0.19, 1.38), (0.09 * side, -0.19, 1.47), (0.06 * side, -0.16, 1.53)],
         0.006, MAT_APRON)
bpy.ops.mesh.primitive_torus_add(major_radius=0.14, minor_radius=0.007, major_segments=32, minor_segments=6,
                                 location=(0, -0.005, 1.10))
tie = bpy.context.active_object
tie.scale = (1.0, 0.76, 1.0)
tie.data.materials.append(MAT_APRON)
bpy.context.collection.objects.unlink(tie)
link(tie)
tube("ApronTieEnd0", [(0.02, 0.09, 1.10), (0.05, 0.11, 1.0), (0.04, 0.115, 0.9)], 0.006, MAT_APRON)
tube("ApronTieEnd1", [(-0.02, 0.09, 1.10), (-0.045, 0.105, 1.02), (-0.06, 0.11, 0.95)], 0.006, MAT_APRON)

# ================================================================ 袋の頭

parts_before_head = set(character.objects)
HC = Vector((0, -0.275, 1.735))  # 袋の中心
SY = 0.92                         # 袋の前後の潰れ
CINCH_Z = -0.165                  # ロープで絞る高さ（袋の中心基準）
PROFILE = [(0.185, -0.255), (0.135, -0.225), (0.08, -0.19), (0.056, CINCH_Z), (0.10, -0.135), (0.14, -0.08),
           (0.155, -0.01), (0.152, 0.06), (0.132, 0.125), (0.09, 0.17), (0.0, 0.192)]


def profile_radius(z):
    upper = [p for p in PROFILE if p[1] >= CINCH_Z]
    for (r0, z0), (r1, z1) in zip(upper, upper[1:]):
        if z0 <= z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return 0.0


def sack_surface(x, z, lift=0.0):
    """袋の前面上の点（顔の部品を袋に沿わせて置くために使う）。"""
    r = profile_radius(z)
    depth = math.sqrt(max(r * r - x * x, 0.0)) * SY
    return HC + Vector((x, -depth - lift, z))


EYES = [  # (x, z, 横半径, 縦半径, 傾き) 左右で大きさと高さを変え、雑に切った穴にする
    (0.06, 0.025, 0.038, 0.03, 0.25),
    (-0.055, 0.05, 0.026, 0.016, -0.2),
]
MOUTH_Z = -0.07
DRIPS = [(-0.035, 0.07, 0.007), (-0.008, 0.11, 0.008), (0.02, 0.055, 0.006), (0.045, 0.085, 0.007)]


def stain_at(x, z, front):
    """頂点ごとの汚れ（赤=血、緑=黒ずみ）。口から垂れた血と、目の穴まわりの黒ずみを描く。"""
    if not front:
        return 0.0, 0.0
    blood = math.exp(-((z - MOUTH_Z) / 0.016) ** 2) * math.exp(-(x / 0.075) ** 6)
    for dx, length, width in DRIPS:
        drop = MOUTH_Z - z
        if 0.0 < drop < length:
            taper = width * (1.0 - 0.6 * drop / length)
            blood = max(blood, math.exp(-((x - dx) / taper) ** 2))
    dirt = 0.0
    for ex, ez, rx, rz, _ in EYES:
        d = math.hypot((x - ex) / rx, (z - ez) / rz)
        dirt = max(dirt, 0.75 * math.exp(-((d - 1.05) / 0.22) ** 2))
    tear_x, tear_z = EYES[0][0] - 0.01, EYES[0][1] - EYES[0][3]
    if z < tear_z and z > tear_z - 0.09:
        dirt = max(dirt, 0.8 * math.exp(-((x - tear_x) / 0.008) ** 2))
    return min(blood, 1.0), min(dirt, 1.0)


def build_sack():
    segments = 72
    mesh = bpy.data.meshes.new("Sack")
    bm = bmesh.new()
    stain_layer = []
    rings = []
    for r, z in PROFILE:
        ring_verts = []
        if r == 0.0:
            top = bm.verts.new(HC + Vector((0, 0, z)))
            stain_layer.append(stain_at(0, z, True))
            rings.append([top] * segments)
            continue
        for i in range(segments):
            a = i / segments * math.tau
            # 絞った首元から上下へ放射状のしわを寄せる。首元から離れるほど浅くする。
            fold = 0.13 * math.sin(a * 11 + 0.4) * math.exp(-((z - CINCH_Z) / 0.06) ** 2)
            p = Vector((math.sin(a), -math.cos(a) * SY, 0.0)) * r
            lump = 1.0 + fold + 0.05 * noise.noise(Vector((p.x * 9, p.y * 9, z * 9)))
            x, y = p.x * lump, p.y * lump
            zz = z
            if z > 0.08:
                # 袋の角: 片方は横へ折れ、もう片方は垂れる。立てると猫の耳に見えるため高さを抑える。
                corner = abs(math.sin(a)) ** 8 * (z - 0.08) / 0.11
                zz += corner * (0.03 if math.sin(a) > 0 else -0.01)
                x *= 1.0 + corner * (0.35 if math.sin(a) > 0 else 0.22)
            if r == PROFILE[0][0]:
                zz -= random.uniform(0.0, 0.035)  # 裾を不揃いに破る
            ring_verts.append(bm.verts.new(HC + Vector((x, y, zz))))
            stain_layer.append(stain_at(x, zz, y < 0))
        rings.append(ring_verts)
    for lower, upper in zip(rings, rings[1:]):
        for i in range(segments):
            j = (i + 1) % segments
            quad = [lower[i], lower[j], upper[j], upper[i]]
            unique = list(dict.fromkeys(quad))
            if len(unique) >= 3:
                bm.faces.new(unique)
    # 厚み付けとくり抜きが外側へ正しく働くよう、面の向きを外向きにそろえる
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    attr = mesh.color_attributes.new("Stain", "FLOAT_COLOR", "POINT")
    for item, (blood, dirt) in zip(attr.data, stain_layer):
        item.color = (blood, dirt, 0.0, 1.0)
    obj = link(bpy.data.objects.new("Sack", mesh))
    obj.data.materials.append(MAT_BURLAP)
    obj.modifiers.new("Thickness", "SOLIDIFY").thickness = 0.006
    return smooth(obj)


def jagged(cx, cz, rx, rz, tilt, count=13, roughness=0.3):
    points = []
    for i in range(count):
        angle = i / count * math.tau
        scale = 1.0 + random.uniform(-roughness, roughness)
        x, z = math.cos(angle) * rx * scale, math.sin(angle) * rz * scale
        points.append((cx + x * math.cos(tilt) - z * math.sin(tilt), cz + x * math.sin(tilt) + z * math.cos(tilt)))
    return points


def cutter(name, outline):
    """袋の前面だけを前後に貫く、くり抜き用の柱。"""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    front = [bm.verts.new(HC + Vector((x, -0.4, z))) for x, z in outline]
    back = [bm.verts.new(HC + Vector((x, -0.02, z))) for x, z in outline]
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    for i in range(len(outline)):
        j = (i + 1) % len(outline)
        bm.faces.new((front[i], front[j], back[j], back[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    return link(bpy.data.objects.new(name, mesh))


sack = build_sack()
cutters = [cutter(f"Cut{i}", jagged(ex, ez, rx, rz, tilt)) for i, (ex, ez, rx, rz, tilt) in enumerate(EYES)]
# 口の裂け目: 笑顔に見えないよう、右へ行くほど下がる歪んだ切り口にする
def mouth_line(x):
    return MOUTH_Z - 4.0 * max(x, 0.0) ** 2 + 0.003 * math.sin(x * 90)


slit = [(x, mouth_line(x) + 0.004 + random.uniform(-0.002, 0.003)) for x in (-0.065 + i * 0.013 for i in range(11))]
slit += [(x, mouth_line(x) - 0.005 + random.uniform(-0.003, 0.001)) for x, _ in reversed(slit)]
cutters.append(cutter("CutMouth", slit))
for index, cut in enumerate(cutters):
    boolean = sack.modifiers.new(f"Hole{index}", "BOOLEAN")
    boolean.operation = "DIFFERENCE"
    boolean.solver = "EXACT"
    boolean.object = cut
evaluated_copy(sack)
for cut in cutters:
    bpy.data.objects.remove(cut)

# 袋の中は真っ黒にし、目の穴と口の裂け目から何も見えないようにする。大きい方の穴の奥にだけ濡れた目を置く。
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=0.135, location=HC)
inner = bpy.context.active_object
inner.name = "SackInside"
inner.scale = (0.98, 0.88, 1.12)
inner.data.materials.append(MAT_VOID)
bpy.context.collection.objects.unlink(inner)
link(inner)
eye_point = sack_surface(EYES[0][0] + 0.004, EYES[0][1] - 0.004) + Vector((0, 0.03, 0))
bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.016, location=eye_point)
wet_eye = bpy.context.active_object
wet_eye.name = "WetEye"
wet_eye.data.materials.append(MAT_WET_EYE)
smooth(wet_eye)
bpy.context.collection.objects.unlink(wet_eye)
link(wet_eye)

# 口: 裂け目を太い糸で雑にバツ印に縫い合わせる。間隔と長さを不揃いにし、一部は切れて垂れている。
x = -0.058
index = 0
while x < 0.06:
    center_z = mouth_line(x)
    half = random.uniform(0.014, 0.026)
    slant = random.uniform(0.008, 0.016)
    for sign in (1.0, -1.0):
        points = [sack_surface(x - slant * sign, center_z + half, 0.002), sack_surface(x, center_z, 0.006),
                  sack_surface(x + slant * sign, center_z - half, 0.002)]
        tube(f"Stitch{index}", points, random.uniform(0.0018, 0.0026), MAT_THREAD, resolution=2)
        index += 1
    x += random.uniform(0.017, 0.028)
for loose_x, length in ((0.045, 0.06), (-0.04, 0.04)):
    start = sack_surface(loose_x, mouth_line(loose_x) - 0.015, 0.003)
    tube(f"LooseThread{loose_x}", [start, start + Vector((0.004, -0.012, -length * 0.5)),
                                   start + Vector((0.002, -0.016, -length))], 0.0018, MAT_THREAD, resolution=2)
# 頭頂の縫い目: 袋の角から角へ渡る粗い縫い目
def top_z(x):
    """袋の中央断面で、横位置xの表面の高さ（頭頂の縫い目を表面に沿わせるため）。"""
    z = PROFILE[-1][1]
    while z > 0.0 and profile_radius(z) < abs(x):
        z -= 0.002
    return z


seam = [HC + Vector((x, 0.0, top_z(x) + 0.003)) for x in (-0.13, -0.09, -0.045, 0.0, 0.045, 0.09, 0.13)]
tube("TopSeam", seam, 0.004, MAT_ROPE, resolution=2)

# ロープ: 首元をきつく縛り、前で結んで端を垂らす
rope_points = []
for i in range(25):
    a = i / 24 * math.tau
    rope_points.append(HC + Vector((math.sin(a) * 0.064, -math.cos(a) * 0.064 * SY, CINCH_Z + 0.004 * math.sin(a * 3))))
tube("Rope", rope_points, 0.012, MAT_ROPE, resolution=3)
knot = HC + Vector((0.02, -0.07, CINCH_Z - 0.005))
bpy.ops.mesh.primitive_torus_add(major_radius=0.018, minor_radius=0.011, major_segments=12, minor_segments=6,
                                 location=knot, rotation=(math.radians(80), math.radians(20), 0))
knot_obj = bpy.context.active_object
knot_obj.data.materials.append(MAT_ROPE)
bpy.context.collection.objects.unlink(knot_obj)
link(knot_obj)
tube("RopeEnd0", [knot, knot + Vector((0.03, -0.04, -0.1)), knot + Vector((0.035, -0.035, -0.22))], 0.011, MAT_ROPE)
tube("RopeEnd1", [knot, knot + Vector((-0.02, -0.05, -0.08)), knot + Vector((-0.03, -0.045, -0.16))], 0.011, MAT_ROPE)

# 頭をうつむかせて横へ傾け、左右対称のマネキンのような硬さを崩す
head_pivot = link(bpy.data.objects.new("HeadPivot", None))
head_pivot.location = HC + Vector((0, 0.02, CINCH_Z))
pivot_inverse = Matrix.Translation(head_pivot.location).inverted()
for part in set(character.objects) - parts_before_head - {head_pivot}:
    part.parent = head_pivot
    part.matrix_parent_inverse = pivot_inverse
head_pivot.rotation_euler = (math.radians(10), math.radians(-13), 0)


# ================================================================ 描画

def setup_cycles(samples):
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for device_type in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = device_type
            prefs.get_devices()
        except TypeError:
            continue
        devices = [d for d in prefs.devices if d.type == device_type]
        if devices:
            for d in prefs.devices:
                d.use = d.type == device_type
            scene.cycles.device = "GPU"
            break
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"


def area_light(name, location, target, energy, color, size, collection=stage):
    light = bpy.data.lights.new(name, "AREA")
    light.energy = energy
    light.color = color
    light.size = size
    obj = link(bpy.data.objects.new(name, light), collection)
    obj.location = location
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = (Vector(target) - Vector(location)).to_track_quat("-Z", "Y")
    return obj


def camera_at(name, location, target, lens=50.0, ortho_scale=None):
    data = bpy.data.cameras.new(name)
    if ortho_scale:
        data.type = "ORTHO"
        data.ortho_scale = ortho_scale
    else:
        data.lens = lens
    obj = link(bpy.data.objects.new(name, data), stage)
    obj.location = location
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = (Vector(target) - Vector(location)).to_track_quat("-Z", "Y")
    return obj


def world(color, strength=1.0):
    w = bpy.data.worlds.new("World")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (*color, 1)
    w.node_tree.nodes["Background"].inputs["Strength"].default_value = strength
    scene.world = w


# ---------------------------------------------------------------- キービジュアル（洋館の暗がり）

key_set = bpy.data.collections.new("KeySet")
scene.collection.children.link(key_set)
floor_mat = mottled("MAT_Floor", (0.03, 0.022, 0.016), [((0.015, 0.011, 0.008), 3.0, 0.45), ((0.05, 0.04, 0.03), 40.0, 0.6)],
                    roughness=0.55, bump=0.15, bump_scale=15)
bpy.ops.mesh.primitive_plane_add(size=12, location=(0, 0, 0))
floor = bpy.context.active_object
floor.data.materials.append(floor_mat)
bpy.context.collection.objects.unlink(floor)
link(floor, key_set)
wall_mat = mottled("MAT_Wall", (0.025, 0.028, 0.03), [((0.012, 0.013, 0.014), 2.0, 0.45), ((0.04, 0.035, 0.03), 8.0, 0.6)],
                   roughness=0.9, bump=0.2, bump_scale=6)
bpy.ops.mesh.primitive_plane_add(size=12, location=(0, 1.6, 3), rotation=(math.radians(90), 0, 0))
wall = bpy.context.active_object
wall.data.materials.append(wall_mat)
bpy.context.collection.objects.unlink(wall)
link(wall, key_set)

world((0.002, 0.0025, 0.004))
# 下から当たる暖かい小さな明かり（手持ちの灯りに照らされたような不気味な下からの光）
area_light("KeyWarm", (-0.65, -1.05, 0.55), (0, -0.2, 1.55), 6.0, (1.0, 0.5, 0.28), 0.2, key_set)
# 窓から差す冷たい月明かりを斜め上から顔へ当て、暖色の下からの光だけでかぼちゃのように見えるのを防ぐ
area_light("MoonFace", (-0.9, -1.1, 3.0), (0, -0.3, 1.7), 22.0, (0.6, 0.7, 1.0), 0.5, key_set)
# 背後上方からの冷たい月明かり。輪郭を浮かせ、袋の角と猫背のシルエットを読ませる。
area_light("RimMoon", (0.9, 1.2, 2.6), (0, -0.2, 1.4), 85.0, (0.55, 0.65, 1.0), 1.0, key_set)
area_light("RimMoon2", (-1.0, 1.0, 2.2), (0, -0.2, 1.2), 25.0, (0.5, 0.6, 1.0), 1.0, key_set)
area_light("Fill", (0.8, -2.0, 1.5), (0, -0.2, 1.2), 2.0, (0.6, 0.7, 1.0), 2.0, key_set)
# 壁にだけ当たる淡い光で、人物の後ろをわずかに明るくして輪郭を分離する
area_light("WallGlow", (0.3, 0.6, 0.4), (0.3, 1.6, 1.6), 30.0, (0.4, 0.5, 0.8), 1.5, key_set)

key_camera = camera_at("KeyCamera", (-1.0, -2.3, 0.82), (-0.02, -0.2, 1.2), lens=42)
scene.camera = key_camera
key_camera.data.dof.use_dof = True
key_camera.data.dof.focus_distance = (Vector((-1.0, -2.3, 0.82)) - Vector((0, -0.32, 1.7))).length
key_camera.data.dof.aperture_fstop = 4.0

setup_cycles(32 if PREVIEW else 256)
scene.render.resolution_x = 600 if PREVIEW else 1400
scene.render.resolution_y = 900 if PREVIEW else 2100
scene.render.filepath = str(OUT_DIR / f"EnemySackHead_key_v02{SUFFIX}.png")
bpy.ops.render.render(write_still=True)
print("SAVED", scene.render.filepath)

# ---------------------------------------------------------------- 顔の寄り

face_camera = camera_at("FaceCamera", (-0.42, -1.25, 1.62), (0.0, -0.33, 1.71), lens=85)
face_camera.data.dof.use_dof = True
face_camera.data.dof.focus_distance = (Vector((-0.42, -1.25, 1.62)) - Vector((0.0, -0.40, 1.73))).length
face_camera.data.dof.aperture_fstop = 5.6
scene.camera = face_camera
scene.render.resolution_x = 600 if PREVIEW else 1400
scene.render.resolution_y = 600 if PREVIEW else 1400
scene.render.filepath = str(OUT_DIR / f"EnemySackHead_face_v02{SUFFIX}.png")
bpy.ops.render.render(write_still=True)
print("SAVED", scene.render.filepath)

# ---------------------------------------------------------------- 3面図（正面・右側面・背面）

bpy.context.view_layer.layer_collection.children[key_set.name].exclude = True
bpy.context.view_layer.layer_collection.children[character.name].exclude = True
sheet = bpy.data.collections.new("Sheet")
scene.collection.children.link(sheet)
VIEWS = (("FRONT", -1.75, 0.0), ("SIDE  (R)", 0.0, 90.0), ("BACK", 1.75, 180.0))
for label, x, angle in VIEWS:
    instance = link(bpy.data.objects.new(f"View_{label}", None), sheet)
    instance.instance_type = "COLLECTION"
    instance.instance_collection = character
    instance.location = (x, 0, 0)
    # 1台の正投影カメラで描くため、人物の側を回して正面・右側面・背面をカメラへ向ける
    instance.rotation_euler = (0, 0, math.radians(angle))

MAT_TEXT = plain("MAT_Text", (0.8, 0.76, 0.7), emission=1.5)
MAT_GUIDE = plain("MAT_Guide", (0.3, 0.3, 0.33), emission=0.6)


def text(body, location, size, align="CENTER"):
    curve = bpy.data.curves.new(body, "FONT")
    curve.body = body
    curve.size = size
    curve.align_x = align
    obj = link(bpy.data.objects.new(body, curve), sheet)
    obj.location = location
    obj.rotation_euler = (math.radians(90), 0, 0)
    obj.data.materials.append(MAT_TEXT)


for label, x, _ in VIEWS:
    text(label, (x, -0.8, -0.2), 0.1)
for height in (0.5, 1.0, 1.5, 2.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.25, 0.8, height))
    guide = bpy.context.active_object
    guide.scale = (5.3, 0.002, 0.003)
    guide.data.materials.append(MAT_GUIDE)
    bpy.context.collection.objects.unlink(guide)
    link(guide, sheet)
    text(f"{height:.1f} m", (-2.52, -0.8, height + 0.02), 0.055, align="LEFT")
text("ENEMY CONCEPT  -  SACK HEAD  v02", (-2.52, -0.8, 2.33), 0.1, align="LEFT")

world((0.03, 0.03, 0.035), 1.0)
for name, location in (("SheetKey", (-2.0, -4.0, 4.0)), ("SheetFill", (3.0, -4.0, 2.0)), ("SheetTop", (0, -1.0, 5.0))):
    light = bpy.data.lights.new(name, "SUN")
    light.energy = {"SheetKey": 3.0, "SheetFill": 1.0, "SheetTop": 1.2}[name]
    obj = link(bpy.data.objects.new(name, light), sheet)
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = (Vector((0, 0, 1)) - Vector(location)).to_track_quat("-Z", "Y")
sheet_camera = camera_at("SheetCamera", (0.25, -10.0, 1.08), (0.25, 0.0, 1.08), ortho_scale=5.5)
scene.camera = sheet_camera
scene.view_settings.look = "AgX - Base Contrast"
scene.cycles.samples = 24 if PREVIEW else 128
scene.render.resolution_x = 1200 if PREVIEW else 2400
scene.render.resolution_y = 620 if PREVIEW else 1240
scene.render.filepath = str(OUT_DIR / f"EnemySackHead_3view_v02{SUFFIX}.png")
bpy.ops.render.render(write_still=True)
print("SAVED", scene.render.filepath)
