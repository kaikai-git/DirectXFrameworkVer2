"""Blenderのバックグラウンド実行で、v07の破片の外形・木目を引き継いだ18片を作る。"""
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
SOURCE = OUT.parent / "RusticShelfTableBreak_v07"


def cut_and_cap(mesh, point, normal, keep_positive, is_top):
    # 元の面を切ることで外面のUVを補間し、隣り合う破片の木目を連続させる。
    cut = bmesh.ops.bisect_plane(
        mesh, geom=list(mesh.verts) + list(mesh.edges) + list(mesh.faces),
        dist=1e-6, plane_co=point, plane_no=normal,
        clear_inner=keep_positive, clear_outer=not keep_positive)
    rim = [edge for edge in cut["geom_cut"] if isinstance(edge, bmesh.types.BMEdge)]
    caps = bmesh.ops.holes_fill(mesh, edges=rim)["faces"]
    assert len(caps) == 1
    cap = caps[0]
    cap.material_index = 0
    uv = mesh.loops.layers.uv.active
    for loop in cap.loops:
        x, y, z = loop.vert.co - point
        # 天板の薄い木口と脚の断面に、既存アトラスの横木領域を実寸に合わせて割り当てる。
        loop[uv].uv = (0.25 + x * 0.09, 0.25 + (z if is_top else y) * 0.16)


def split_model(source, is_top, part_number):
    center = sum((v.co for v in source.data.vertices), Vector()) / len(source.data.vertices)
    axis = 1 if is_top else 2
    low = min(v.co[axis] for v in source.data.vertices)
    high = max(v.co[axis] for v in source.data.vertices)
    # 切断面を互いに少し傾け、同じ形の直方体が並ぶのを避ける。
    normals = [(0.13, 1, 0.12), (-0.08, 1, -0.20)] if is_top else [(0.45, -0.25, 1), (-0.35, 0.50, 1)]
    planes = []
    for fraction, normal in zip((0.31, 0.69), normals):
        point = center.copy()
        point[axis] = low + (high - low) * fraction
        planes.append((point, Vector(normal).normalized()))

    for segment in range(3):
        mesh = bmesh.new()
        mesh.from_mesh(source.data)
        if segment > 0:
            cut_and_cap(mesh, *planes[segment - 1], True, is_top)
        if segment < 2:
            cut_and_cap(mesh, *planes[segment], False, is_top)
        assert all(edge.is_manifold for edge in mesh.edges)
        bmesh.ops.recalc_face_normals(mesh, faces=list(mesh.faces))
        kind = "Top" if is_top else "Leg"
        name = f"GEO_RusticShelfTable{kind}{3 * (part_number - 1) + segment + 1}_008"
        data = bpy.data.meshes.new(name)
        mesh.to_mesh(data)
        mesh.free()
        data.materials.append(source.data.materials[0])
        assert len(data.vertices) <= 200
        obj = bpy.data.objects.new(name, data)
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        # ローカル頂点には元の机の寸法が焼き込まれているため、原点と単位を全片で共通にする。
        bpy.ops.export_scene.fbx(
            filepath=str(OUT / (name + ".fbx")), use_selection=True,
            axis_forward="-Z", axis_up="Y", apply_scale_options="FBX_SCALE_UNITS",
            path_mode="RELATIVE", bake_anim=False, add_leaf_bones=False)
        print(f"{name}: {len(data.vertices)} Blender vertices")


assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
for kind, count in (("Top", 2), ("Leg", 4)):
    for index in range(1, count + 1):
        path = SOURCE / f"GEO_RusticShelfTable{kind}{index}_007.fbx"
        bpy.ops.import_scene.fbx(filepath=str(path))
        split_model(bpy.context.selected_objects[0], kind == "Top", index)
