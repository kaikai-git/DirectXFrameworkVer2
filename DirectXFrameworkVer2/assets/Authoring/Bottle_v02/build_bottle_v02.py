"""空き瓶の底にだけテクスチャを割り当てたv02を作成する。元のBottle/bottle.fbxは読み込むだけで変更しない。

元のモデルは底の面にテクスチャの無いマテリアルが割り当てられており、エンジンはそれをエラー画像（マゼンタ）で描いていた。
底の面を前面の写真のマテリアルへ移し、写真のうち瓶の底付近の緑のガラスをUVで割り当てる。

元のFBXはノードに回転と軸ごとに異なる拡大を持ち、BlenderとAssimpで解釈が一致しない。
Blenderで読み込んで書き出し直すとエンジン上の大きさや向きが変わるため、
エンジンと同じAssimpで読んだ頂点の位置・法線・UVをそのまま使ってメッシュを組み直し、エンジン上の形・寸法・向きを保つ。
"""
import bpy
import ctypes as C
import json
import math
import shutil
from pathlib import Path

assert bpy.app.background
AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'Bottle'
PROJECT = OUT.parents[2]
SOURCE_DIR = OUT.parent / 'Bottle'
SOURCE = SOURCE_DIR / 'bottle.fbx'
NAME = 'GEO_Bottle_002'

# 元のテクスチャを他の版と共有しないよう、この版のフォルダへ複製してFBXから相対参照する。
FRONT_TEXTURE = 'T_Bottle_Front.png'
BACK_TEXTURE = 'T_Bottle_Back.jpg'
TEXTURE_SOURCES = {'botle.png': FRONT_TEXTURE, 'botle_back.jpg': BACK_TEXTURE}

# 前面の写真（582x900）で、ラベルの下にある瓶の底付近の緑のガラスの範囲。底面の円をこの範囲へ割り当てる。
FRONT_IMAGE_SIZE_PX = (582.0, 900.0)
BOTTOM_SAMPLE_CENTER_PX = (291.0, 745.0)
BOTTOM_SAMPLE_RADIUS_PX = 45.0


class Vec(C.Structure):
    _fields_ = [('x', C.c_float), ('y', C.c_float), ('z', C.c_float)]


class Face(C.Structure):
    _fields_ = [('count', C.c_uint), ('indices', C.POINTER(C.c_uint))]


class Mesh(C.Structure):
    _fields_ = [
        ('primitive', C.c_uint), ('nv', C.c_uint), ('nf', C.c_uint),
        ('v', C.POINTER(Vec)), ('n', C.POINTER(Vec)), ('t', C.POINTER(Vec)),
        ('bt', C.POINTER(Vec)), ('colors', C.c_void_p * 8),
        ('uv', C.POINTER(Vec) * 8), ('uvc', C.c_uint * 8),
        ('faces', C.POINTER(Face)), ('nb', C.c_uint),
        ('bones', C.c_void_p), ('material', C.c_uint),
    ]


class Scene(C.Structure):
    _fields_ = [
        ('flags', C.c_uint), ('root', C.c_void_p), ('nm', C.c_uint),
        ('meshes', C.POINTER(C.POINTER(Mesh))), ('nmat', C.c_uint),
        ('materials', C.POINTER(C.c_void_p)),
    ]


class AiString(C.Structure):
    _fields_ = [('length', C.c_uint32), ('data', C.c_char * 1024)]


dll = C.CDLL(str(PROJECT / 'assimp-vc143-mtd.dll'))
dll.aiImportFile.argtypes = [C.c_char_p, C.c_uint]
dll.aiImportFile.restype = C.POINTER(Scene)
dll.aiReleaseImport.argtypes = [C.POINTER(Scene)]
dll.aiGetMaterialTextureCount.argtypes = [C.c_void_p, C.c_int]
dll.aiGetMaterialTextureCount.restype = C.c_uint
dll.aiGetMaterialTexture.argtypes = [
    C.c_void_p, C.c_int, C.c_uint, C.POINTER(AiString),
    C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p,
]

# ノード変換の焼き込みだけを行う。エンジンが読み込み時に行う左手系への変換・三角形化・UV反転・巻き順反転は、
# 書き出したFBXを読むときにも同じく行われるため、ここでは右手系の元の多角形のまま取り出す。
# Assimpは面の角ごとに頂点を作るので、三角形に分けてから組み直すと角が増え、頂点数の上限を超えてしまう。
AI_PROCESS_PRE_TRANSFORM_VERTICES = 0x100
AI_TEXTURE_TYPE_DIFFUSE = 1
imported = dll.aiImportFile(str(SOURCE).encode(), AI_PROCESS_PRE_TRANSFORM_VERTICES)
assert imported, SOURCE

positions, normals, uvs, polygons, polygon_materials = [], [], [], [], []
source_materials = []
try:
    scene_data = imported.contents
    for material_index in range(scene_data.nmat):
        material = scene_data.materials[material_index]
        texture = None
        if dll.aiGetMaterialTextureCount(material, AI_TEXTURE_TYPE_DIFFUSE) > 0:
            name = AiString()
            dll.aiGetMaterialTexture(material, AI_TEXTURE_TYPE_DIFFUSE, 0, C.byref(name), None, None, None, None, None, None)
            texture = TEXTURE_SOURCES[Path(name.data.decode().replace('\\', '/')).name]
        source_materials.append(texture)

    for mesh_index in range(scene_data.nm):
        mesh = scene_data.meshes[mesh_index].contents
        assert mesh.n and mesh.uv[0], mesh_index
        base = len(positions)
        for vertex in range(mesh.nv):
            positions.append((mesh.v[vertex].x, mesh.v[vertex].y, mesh.v[vertex].z))
            normals.append((mesh.n[vertex].x, mesh.n[vertex].y, mesh.n[vertex].z))
            uvs.append((mesh.uv[0][vertex].x, mesh.uv[0][vertex].y))
        for face in range(mesh.nf):
            corner_count = mesh.faces[face].count
            assert corner_count >= 3
            polygons.append(tuple(base + mesh.faces[face].indices[corner] for corner in range(corner_count)))
            polygon_materials.append(mesh.material)
finally:
    dll.aiReleaseImport(imported)

assert source_materials.count(None) == 1, source_materials
bottom_material = source_materials.index(None)
front_material = source_materials.index(FRONT_TEXTURE)
back_material = source_materials.index(BACK_TEXTURE)

# 底の三角形は、写真の底付近のガラスの円へ投影する。底は水平な円なので、中心からの水平位置を半径で割って円の中の位置にする。
# 写真の行は上から数えるが、FBXのUVは下が0なので上下を反転する。
bottom_vertices = sorted({index for polygon, material in zip(polygons, polygon_materials) if material == bottom_material for index in polygon})
bottom_radius = max(math.hypot(positions[index][0], positions[index][2]) for index in bottom_vertices)
assert bottom_radius > 0.0
center_u = BOTTOM_SAMPLE_CENTER_PX[0] / FRONT_IMAGE_SIZE_PX[0]
center_v = 1.0 - BOTTOM_SAMPLE_CENTER_PX[1] / FRONT_IMAGE_SIZE_PX[1]
radius_u = BOTTOM_SAMPLE_RADIUS_PX / FRONT_IMAGE_SIZE_PX[0]
radius_v = BOTTOM_SAMPLE_RADIUS_PX / FRONT_IMAGE_SIZE_PX[1]
for index in bottom_vertices:
    x, _, z = positions[index]
    uvs[index] = (center_u + x / bottom_radius * radius_u, center_v + z / bottom_radius * radius_v)
polygon_materials = [front_material if material == bottom_material else material for material in polygon_materials]

# FBXのY上の右手系をBlenderのZ上へ直す。書き出し時のaxis_forward='-Z', axis_up='Y'でこの逆変換がかかり、元の座標へ戻る。
def to_blender(vector):
    return (vector[0], -vector[2], vector[1])


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'Bottle_v02'
scene.unit_settings.system = 'METRIC'

# 頂点はAssimpが法線・UVの境界で分けた単位のまま持ち、法線とUVを元のデータどおりに保つ。
mesh = bpy.data.meshes.new(NAME)
mesh.from_pydata([to_blender(position) for position in positions], [], polygons)
mesh.update()
uv_layer = mesh.uv_layers.new(name='UVMap').data
for polygon in mesh.polygons:
    for loop_index in polygon.loop_indices:
        uv_layer[loop_index].uv = uvs[mesh.loops[loop_index].vertex_index]
mesh.use_auto_smooth = True
mesh.normals_split_custom_set([to_blender(normals[mesh.loops[loop_index].vertex_index]) for loop_index in range(len(mesh.loops))])

(OUT / 'textures').mkdir(exist_ok=True)
for source_name, copied_name in TEXTURE_SOURCES.items():
    shutil.copyfile(SOURCE_DIR / source_name, OUT / 'textures' / copied_name)


def make_material(name, texture_name):
    """写真をそのまま色に使うマテリアルを作る"""
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes['Principled BSDF']
    texture = material.node_tree.nodes.new('ShaderNodeTexImage')
    texture.image = bpy.data.images.load(str(OUT / 'textures' / texture_name))
    material.node_tree.links.new(texture.outputs['Color'], shader.inputs['Base Color'])
    return material


# 元のマテリアル番号の順で作り、底の分を除いた2つだけを並べる。
slot_of = {}
for source_index, texture_name in enumerate(source_materials):
    if texture_name is None:
        continue
    material_name = 'MAT_Bottle_Front_002' if texture_name == FRONT_TEXTURE else 'MAT_Bottle_Back_002'
    slot_of[source_index] = len(mesh.materials)
    mesh.materials.append(make_material(material_name, texture_name))
for polygon, material in zip(mesh.polygons, polygon_materials):
    polygon.material_index = slot_of[material]

obj = bpy.data.objects.new(NAME, mesh)
scene.collection.objects.link(obj)
obj.select_set(True)
bpy.context.view_layer.objects.active = obj

# 元の多角形のまま書き出し、三角形化はエンジン側の読み込みに任せる。
bpy.ops.export_scene.fbx(filepath=str(OUT / 'GEO_Bottle.fbx'), use_selection=True, object_types={'MESH'},
    axis_forward='-Z', axis_up='Y', apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
    path_mode='RELATIVE', embed_textures=False, bake_anim=False, add_leaf_bones=False)

# 制作データは、テクスチャを相対参照にしてから保存する。
for image in bpy.data.images:
    image.filepath = '//textures/' + Path(image.filepath).name.replace('.', '_002.')
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'bottle_v02.blend'))

stats = {
    NAME: {
        'vertices': len(mesh.vertices),
        'polygon_corners': len(mesh.loops),
        'polygons': len(mesh.polygons),
        'triangles': sum(len(polygon.vertices) - 2 for polygon in mesh.polygons),
        'materials': [material.name for material in mesh.materials],
    }
}
(OUT / 'bottle_manifest.json').write_text(json.dumps({
    'source': 'Bottle/bottle.fbx',
    'bottom_sample_center_px': BOTTOM_SAMPLE_CENTER_PX,
    'bottom_sample_radius_px': BOTTOM_SAMPLE_RADIUS_PX,
    'stats': stats,
}, indent=2, ensure_ascii=False), encoding='utf8')
print(json.dumps(stats, indent=2, ensure_ascii=False))
