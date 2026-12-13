"""Captive の指を3節に分け、既存クリップで使う骨の付け根を保ったまま書き出す。

Blender 4.5 を使用し、Captive_v01.blend を開いてから --python で実行する。
-- --output-dir <フォルダ> を付けると、元のファイルとは別の場所で書き出しを確認できる。
"""

import argparse
from pathlib import Path
import sys

import bpy


FINGER_NAMES = ("Thumb", "Index", "Middle", "Ring", "Pinky")
SIDES = ("L", "R")
ORIGINAL_BONE_COUNT = 31
OUTPUT_BONE_COUNT = ORIGINAL_BONE_COUNT + len(FINGER_NAMES) * len(SIDES) * 2
MAX_BONE_INFLUENCES = 4
JOINT_BLEND_WIDTH = 0.09


def finger_chain(finger, side):
    return (f"{finger}.{side}", f"{finger}2.{side}", f"{finger}3.{side}")


def add_bones(rig, chains):
    """元の骨の付け根と軸を維持し、元の長さの1/3ごとに新しい節を接続する。"""
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    try:
        edit_bones = rig.data.edit_bones
        for names in chains:
            root = edit_bones[names[0]]
            origin = root.head.copy()
            step = (root.tail - origin) / len(names)
            root.tail = origin + step

            previous = root
            for index, name in enumerate(names[1:], start=2):
                segment = edit_bones.new(name)
                segment.head = previous.tail
                segment.tail = origin + step * index
                segment.roll = root.roll
                segment.parent = previous
                segment.use_connect = True
                for collection in root.collections:
                    collection.assign(segment)
                previous = segment
    finally:
        bpy.ops.object.mode_set(mode="OBJECT")


def measure_finger_weight(fraction, groups, weight):
    """指の長さに沿って、関節の近くでは隣り合う節へ滑らかに重みを配る。"""
    for index in range(len(groups) - 1):
        boundary = (index + 1) / len(groups)
        start = boundary - JOINT_BLEND_WIDTH
        end = boundary + JOINT_BLEND_WIDTH
        if fraction <= start:
            return groups[index], None, 0.0
        if fraction < end:
            ratio = (fraction - start) / (end - start)
            ratio = ratio * ratio * (3.0 - 2.0 * ratio)
            if ratio <= 0.5:
                return groups[index], groups[index + 1], weight * ratio
            return groups[index + 1], groups[index], weight * (1.0 - ratio)
    return groups[-1], None, 0.0


def redistribute_weights(mesh, mesh_to_rig, bone_names, regions):
    """手や他の骨の重みと、元の指ごとの重みの合計を保って3節へ配り直す。"""
    groups = mesh.vertex_groups
    weighted_groups = {
        entry.group for vertex in mesh.data.vertices for entry in vertex.groups if entry.weight > 0.0
    }
    finger_groups = {}
    for names, (origin, axis) in regions.items():
        root = groups.get(names[0])
        if root is None or root.index not in weighted_groups:
            continue
        segment_groups = (root,) + tuple(groups.new(name=name) for name in names[1:])
        finger_groups[root.index] = (origin, axis, segment_groups)

    bone_indices = {group.index for group in groups if group.name in bone_names}
    for vertex in mesh.data.vertices:
        original = [(entry.group, entry.weight) for entry in vertex.groups if entry.weight > 0.0]
        if not any(group in finger_groups for group, _ in original):
            continue

        position = mesh_to_rig @ vertex.co
        changes = []
        for group, weight in original:
            if group not in finger_groups:
                continue
            origin, axis, segment_groups = finger_groups[group]
            fraction = (position - origin).dot(axis) / axis.length_squared
            primary, secondary, secondary_weight = measure_finger_weight(fraction, segment_groups, weight)
            changes.append((secondary_weight, group, weight, primary, secondary))

        # Assimp が5本目以降の重みを落とすと手などの重みも変わる。
        # 空きがある頂点だけ、重みの大きい方から隣の節にも配る。
        available = MAX_BONE_INFLUENCES - sum(group in bone_indices for group, _ in original)
        if available < 0:
            raise ValueError(f"{mesh.name} の頂点 {vertex.index} は元から骨の上限を超えている。")
        changes.sort(key=lambda change: change[0], reverse=True)
        for index, (secondary_weight, group, weight, primary, secondary) in enumerate(changes):
            vertex_indices = [vertex.index]
            groups[group].remove(vertex_indices)
            if index < available and secondary is not None:
                secondary.add(vertex_indices, secondary_weight, "REPLACE")
                weight -= secondary_weight
            primary.add(vertex_indices, weight, "REPLACE")


def split_fingers(rig, meshes, chains):
    """元の指の軸とバインド姿勢を控え、節とスキンの重みを更新する。"""
    bones = rig.data.bones
    if len(bones) == OUTPUT_BONE_COUNT:
        if all(bones[child].parent == bones[parent] for names in chains
               for parent, child in zip(names, names[1:])):
            return
        raise ValueError("追加済みの指の親子関係が仕様と異なる。")
    if len(bones) != ORIGINAL_BONE_COUNT:
        raise ValueError(f"Captive の骨が {ORIGINAL_BONE_COUNT} 本ではない。")

    bind_matrices = {bone.name: bone.matrix_local.copy() for bone in bones}
    regions = {}
    for names in chains:
        bone = bones[names[0]]
        if bone.parent is None or bone.parent.name != "Hand" + names[0][-2:]:
            raise ValueError(f"{bone.name} が対応する手の骨の直下にない。")
        regions[names] = (bone.head_local.copy(), bone.tail_local - bone.head_local)

    original_bone_names = bind_matrices.keys()
    rig_from_world = rig.matrix_world.inverted()
    for mesh in meshes:
        redistribute_weights(mesh, rig_from_world @ mesh.matrix_world, original_bone_names, regions)
    add_bones(rig, chains)

    # 既存クリップを同じ付け根と軸で再生するため、元の各骨のバインド行列を照合する。
    for name, before in bind_matrices.items():
        after = bones[name].matrix_local
        if any(abs(before[row][column] - after[row][column]) > 1e-5
               for row in range(4) for column in range(4)):
            raise ValueError(f"{name} のバインド姿勢が変わった。")


def write_assets(rig, meshes, output_dir, blend_dir):
    """メッシュ用の FBX と編集用の .blend をそれぞれの出力先に保存する。"""
    output_dir.mkdir(parents=True, exist_ok=True)
    previous_selection = tuple(bpy.context.selected_objects)
    previous_pose = rig.data.pose_position
    original_paths = []
    try:
        # .blend で最後に表示していたアニメーションではなく、バインド姿勢を公開用 FBX に使う。
        rig.data.pose_position = "REST"
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action="DESELECT")
        for obj in (rig, *meshes):
            obj.select_set(True)
        # FBX が制作フォルダの画像に依存しないよう、書き出し中だけゲーム用の画像を参照する。
        for image in bpy.data.images:
            if image.filepath.startswith("//"):
                texture = output_dir / image.filepath[2:].replace("_v01.png", ".png")
                if texture.is_file():
                    original_paths.append((image, image.filepath))
                    image.filepath = str(texture.resolve())
        result = bpy.ops.export_scene.fbx(
            filepath=str(output_dir / "Captive_Mesh.fbx"),
            use_selection=True,
            object_types={"MESH", "ARMATURE"},
            apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_UNITS",
            axis_forward="-Z",
            axis_up="Y",
            use_triangles=True,
            add_leaf_bones=False,
            bake_anim=False,
            path_mode="RELATIVE",
            embed_textures=False,
        )
        if "FINISHED" not in result:
            raise RuntimeError("Captive の FBX を書き出せなかった。")
    finally:
        for image, path in original_paths:
            image.filepath = path
        rig.data.pose_position = previous_pose
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action="DESELECT")
        for obj in previous_selection:
            obj.select_set(True)

    # 書き出しの確認先を変えても、元の作品内にある相対テクスチャ参照を保つ。
    result = bpy.ops.wm.save_as_mainfile(
        filepath=str(blend_dir / "Captive_v01.blend"), relative_remap=False, copy=True,
    )
    if "FINISHED" not in result:
        raise RuntimeError("Captive の Blender ファイルを保存できなかった。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path)
    flags = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    args = parser.parse_args(flags)

    source = Path(bpy.data.filepath)
    if source.name != "Captive_v01.blend":
        raise ValueError("Captive_v01.blend を開いてから実行する。")
    rig = bpy.context.scene.objects["CaptiveRig"]
    meshes = tuple(
        obj for obj in bpy.context.scene.objects
        if obj.type == "MESH" and any(
            modifier.type == "ARMATURE" and modifier.object == rig for modifier in obj.modifiers
        )
    )
    if not meshes:
        raise ValueError("CaptiveRig を使うメッシュが見つからない。")
    chains = tuple(finger_chain(finger, side) for side in SIDES for finger in FINGER_NAMES)
    split_fingers(rig, meshes, chains)
    # 確認用の出力では、ゲーム用のモデルも制作中のファイルも上書きしない。
    mesh_dir = Path(__file__).resolve().parents[3] / "Mesh" / "Player" / "Captive"
    write_assets(rig, meshes, args.output_dir or mesh_dir, args.output_dir or source.parent)


if __name__ == "__main__":
    main()
