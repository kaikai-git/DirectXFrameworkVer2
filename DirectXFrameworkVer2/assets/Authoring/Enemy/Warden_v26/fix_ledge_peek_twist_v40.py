"""Blender 2.93.4 のバックグラウンドモードで実行し、v39 から v40 を生成する。"""

from pathlib import Path

import bpy


def main():
    folder = Path(__file__).resolve().parent
    clip_folder = folder.parents[2] / "Animation" / "Enemy" / folder.name
    source_name = "Warden_Ledge_Peek_v39"
    output_name = "Warden_Ledge_Peek_v40"
    bpy.ops.wm.open_mainfile(filepath=str(folder / f"{source_name}_preview.blend"))
    scene = bpy.context.scene
    rig = bpy.data.objects["WARDEN_RIG"]
    action = rig.animation_data.action
    assert action.name == source_name
    assert (scene.frame_start, scene.frame_end) == (1, 145)
    assert (scene.render.fps, scene.render.fps_base) == (30, 1.0)

    # 元の .blend は1～145だが、FBXを既定のオフセットで読み直すと2～146になる。
    # 前腕とねじれボーンは同じ上腕の子なので、ローカル回転だけをそろえる。
    pairs = [
        (rig.pose.bones[f"forearm.{side}"], rig.pose.bones[f"forearm_twist.{side}"])
        for side in ("L", "R")
    ]
    rotation_paths = {twist.path_from_id("rotation_quaternion") for _, twist in pairs}
    assert not any(curve.data_path in rotation_paths for curve in action.fcurves)
    for forearm, twist in pairs:
        assert forearm.parent == twist.parent
        assert forearm.rotation_mode == twist.rotation_mode == "QUATERNION"
        assert not twist.constraints

    for frame in range(scene.frame_start, scene.frame_end + 1):
        scene.frame_set(frame)
        for forearm, twist in pairs:
            twist.rotation_quaternion = forearm.rotation_quaternion
            twist.keyframe_insert("rotation_quaternion", frame=frame, group=twist.name)

    # 新しい回転キーの補間だけを設定し、v39の曲線とハンドルは残す。
    for curve in action.fcurves:
        if curve.data_path in rotation_paths:
            for key in curve.keyframe_points:
                key.interpolation = "LINEAR"

    action.name = output_name
    scene.frame_set(scene.frame_start)
    bpy.ops.object.select_all(action="DESELECT")
    rig.hide_set(False)
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(folder / f"{output_name}_preview.blend"), compress=True
    )

    # v39の再書き出しで全フレームの姿勢が一致した設定。プレビューのメッシュと台は対象外。
    bpy.ops.export_scene.fbx(
        filepath=str(clip_folder / f"{output_name}.fbx"),
        use_selection=True,
        object_types={"ARMATURE"},
        add_leaf_bones=False,
        bake_anim=True,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False,
        bake_anim_step=1.0,
        bake_anim_simplify_factor=0.0,
    )


if __name__ == "__main__":
    main()
