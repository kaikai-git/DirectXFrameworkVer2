"""Blender 2.93.4 で v39 と v40 の FBX を読み直し、全フレームの姿勢を比較する。"""

from math import atan2, degrees, hypot
from pathlib import Path

import bpy


FIRST_FRAME = 2
LAST_FRAME = 146
SIDES = ("L", "R")
TWIST_NAMES = {f"forearm_twist.{side}" for side in SIDES}


def read_poses(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path))
    scene = bpy.context.scene
    assert [(obj.name, obj.type) for obj in scene.objects] == [("WARDEN_RIG", "ARMATURE")]
    rig = scene.objects["WARDEN_RIG"]
    action = rig.animation_data.action
    assert len(bpy.data.actions) == 1 and action.name == "WARDEN_RIG|Scene|Scene"
    assert tuple(action.frame_range) == (FIRST_FRAME, LAST_FRAME)
    assert (scene.render.fps, scene.render.fps_base) == (30, 1.0)

    parents = {bone.name: bone.parent.name if bone.parent else None for bone in rig.data.bones}
    inverse_bind = {bone.name: bone.matrix_local.inverted() for bone in rig.data.bones}
    poses = {}
    angles = {side: [] for side in SIDES}
    for frame in range(FIRST_FRAME, LAST_FRAME + 1):
        scene.frame_set(frame)
        poses[frame] = {bone.name: bone.matrix.copy() for bone in rig.pose.bones}
        for side in SIDES:
            twist = f"forearm_twist.{side}"
            forearm = f"forearm.{side}"
            # バインド姿勢を取り除き、各ボーンがスキンに与える変形の差だけを比べる。
            twist_deformation = poses[frame][twist] @ inverse_bind[twist]
            forearm_deformation = poses[frame][forearm] @ inverse_bind[forearm]
            difference = twist_deformation.inverted() @ forearm_deformation
            rotation = difference.to_quaternion()
            # atan2で微小な角度も測り、四元数の符号にかかわらず短い方の回転角を取る。
            angle = 2 * atan2(hypot(rotation.x, rotation.y, rotation.z), abs(rotation.w))
            angles[side].append((degrees(angle), frame))

    return parents, poses, {side: max(angles[side]) for side in SIDES}


def main():
    folder = Path(__file__).resolve().parents[3] / "Animation" / "Enemy" / "Warden_v26"
    parents_before, before, angles_before = read_poses(folder / "Warden_Ledge_Peek_v39.fbx")
    parents_after, after, angles_after = read_poses(folder / "Warden_Ledge_Peek_v40.fbx")
    assert parents_before == parents_after and len(parents_after) == 85

    maximum = max(
        (abs(a - b), frame, name)
        for frame, bones in before.items()
        for name, matrix in bones.items()
        if name not in TWIST_NAMES
        for old_row, new_row in zip(matrix, after[frame][name])
        for a, b in zip(old_row, new_row)
    )
    delta, frame, name = maximum
    print(f"Other bones: max matrix element difference {delta:.9g} at frame {frame} ({name})")
    for side in SIDES:
        old_angle, old_frame = angles_before[side]
        new_angle, new_frame = angles_after[side]
        print(f"{side}: v39 {old_angle:.6f} deg (frame {old_frame}), "
              f"v40 {new_angle:.6f} deg (frame {new_frame})")
    assert delta <= 1e-4, maximum
    assert max(angle for angle, _ in angles_after.values()) <= 1.0, angles_after
    print("PASS: one armature, 85 bones, 145 frames, 30 fps, 4.8 seconds")


if __name__ == "__main__":
    main()
