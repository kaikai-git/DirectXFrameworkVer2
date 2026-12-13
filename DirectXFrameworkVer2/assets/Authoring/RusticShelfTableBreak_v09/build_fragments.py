"""Blenderのバックグラウンド実行で、v08の木片を2分割する。"""
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'RusticShelfTableBreak'
SOURCE = AUTHORING.parent / "RusticShelfTableBreak_v08"


def split_model(source, kind, index):
    is_top = kind == "Top"
    axis = 0 if is_top else 2
    position = sum((vertex.co for vertex in source.data.vertices), Vector()) / len(source.data.vertices)
    low = min(vertex.co[axis] for vertex in source.data.vertices)
    high = max(vertex.co[axis] for vertex in source.data.vertices)
    # 天板は幅、脚は長さを縮める。割る位置と傾きを変えて、小片が同じ形ばかりにならないようにする。
    fraction = (0.39, 0.54, 0.61)[(index - 1) % 3]
    position[axis] = low + (high - low) * fraction
    tilt = 0.27 if index % 2 else -0.32
    normal = Vector((1.0, tilt, 0.22) if is_top else (0.48, tilt, 1.0)).normalized()

    for segment in range(2):
        mesh = bmesh.new()
        mesh.from_mesh(source.data)
        # 外側の面を直接切り、継ぎ合わせたときに元の木目がつながるようにする。
        cut = bmesh.ops.bisect_plane(
            mesh, geom=[*mesh.verts, *mesh.edges, *mesh.faces],
            dist=1e-6, plane_co=position, plane_no=normal,
            clear_inner=segment == 1, clear_outer=segment == 0)
        rim = [edge for edge in cut["geom_cut"] if isinstance(edge, bmesh.types.BMEdge)]
        caps = bmesh.ops.holes_fill(mesh, edges=rim)["faces"]
        assert len(caps) == 1 and all(edge.is_manifold for edge in mesh.edges)
        cap = caps[0]
        cap.material_index = 0
        uv = mesh.loops.layers.uv.active
        for loop in cap.loops:
            x, y, z = loop.vert.co - position
            # 切断面には既存アトラスの横木領域を割り当て、表面とは違う木口を見せる。
            u, v = (y, z) if is_top else (x, y)
            loop[uv].uv = (0.25 + u * 0.20, 0.25 + v * 0.35)

        bmesh.ops.recalc_face_normals(mesh, faces=list(mesh.faces))
        name = f"GEO_RusticShelfTable{kind}{2 * (index - 1) + segment + 1}"
        data = bpy.data.meshes.new(name)
        mesh.to_mesh(data)
        mesh.free()
        data.materials.append(source.data.materials[0])
        assert 0 < len(data.vertices) <= 200
        obj = bpy.data.objects.new(name, data)
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        # エンジンで机の姿勢を共有できるよう、全片を机と同じ原点と単位で出力する。
        bpy.ops.export_scene.fbx(
            filepath=str(OUT / (name + ".fbx")), use_selection=True,
            axis_forward="-Z", axis_up="Y", apply_scale_options="FBX_SCALE_UNITS",
            path_mode="RELATIVE", bake_anim=False, add_leaf_bones=False)
        print(f"{name}: {len(data.vertices)} Blender vertices")


assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
for kind, count in (("Top", 6), ("Leg", 12)):
    for index in range(1, count + 1):
        path = SOURCE / f"GEO_RusticShelfTable{kind}{index}_008.fbx"
        bpy.ops.import_scene.fbx(filepath=str(path))
        # 中間モデルの画像は制作側にあるので、書き出す破片はゲーム側の机と同じ画像を参照させる。
        source = bpy.context.selected_objects[0]
        for node in source.active_material.node_tree.nodes:
            if node.type == "TEX_IMAGE" and node.image:
                texture = OUT.parent / "RusticShelfTable" / "textures" / "T_RusticShelfTable.png"
                if not texture.is_file():
                    raise FileNotFoundError(texture)
                node.image.filepath = str(texture)
        split_model(source, kind, index)
