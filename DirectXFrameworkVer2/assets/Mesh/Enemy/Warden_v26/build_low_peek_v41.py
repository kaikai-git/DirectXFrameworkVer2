"""Blender 2.93: blender -b --python-exit-code 1 --python build_low_peek_v41.py"""

from math import radians, sqrt, sin, pi
from pathlib import Path

import bpy
from mathutils import Matrix, Quaternion, Vector


FOLDER = Path(__file__).resolve().parent
CLIP_FOLDER = FOLDER.parents[2] / "Animation" / "Enemy" / FOLDER.name
CLIP = "Warden_Low_Peek_v41"
WRIST = Vector((0.16, -0.46, 0.847))
TOP = 0.81
FRONT = WRIST.y + 0.08
RIGHT_EDGE = WRIST.x - 0.24


def ramp(frame, start, end):
    t = min(1.0, max(0.0, (frame - start) / (end - start)))
    return t * t * (3.0 - 2.0 * t)


def turn(axis, angle):
    return Quaternion(axis, radians(angle))


class Pose:
    """v40 の同一フレームからの差を親から子へ伝え、必要な FK キーだけを記録する。"""

    def __init__(self, rig):
        self.bones = rig.pose.bones
        self.source = {b.name: b.matrix.copy() for b in self.bones}
        self.changed = {}
        self.keys = {}

    def matrix(self, name):
        if name in self.changed:
            return self.changed[name]
        parent = self.bones[name].parent
        if parent is None:
            return self.source[name]
        return self.matrix(parent.name) @ self.source[parent.name].inverted() @ self.source[name]

    def rotate(self, name, orientation):
        inherited = self.matrix(name)
        delta = inherited.to_quaternion().inverted() @ orientation
        self.keys[name, "rotation_quaternion"] = self.bones[name].rotation_quaternion @ delta
        self.changed[name] = Matrix.Translation(inherited.translation) @ orientation.to_matrix().to_4x4()

    def move_pelvis(self, offset):
        bone = self.bones["pelvis"]
        before_basis = self.source["pelvis"] @ bone.matrix_basis.inverted()
        self.keys["pelvis", "location"] = bone.location + before_basis.inverted().to_3x3() @ offset
        self.changed["pelvis"] = Matrix.Translation(offset) @ self.source["pelvis"]

    def chain(self, upper, lower, end, goal, pole):
        # 余弦定理で関節の位置を決め、元の骨のひねりを保つ最短回転で各節を向ける。
        a, b, c = [self.matrix(n).translation for n in (upper, lower, end)]
        first, second = (b - a).length, (c - b).length
        axis = (goal - a).normalized()
        distance = min(first + second - 1e-7, max(abs(first - second) + 1e-7, (goal - a).length))
        along = (first * first - second * second + distance * distance) / (2 * distance)
        bend = (pole - axis * pole.dot(axis)).normalized()
        joint = a + along * axis + sqrt(max(0, first * first - along * along)) * bend
        self.rotate(upper, (b - a).rotation_difference(joint - a) @ self.matrix(upper).to_quaternion())
        b, c = [self.matrix(n).translation for n in (lower, end)]
        self.rotate(lower, (c - b).rotation_difference(goal - b) @ self.matrix(lower).to_quaternion())

    def source_bend(self, upper, lower, end):
        a, b, c = [self.source[n].translation for n in (upper, lower, end)]
        axis = (c - a).normalized()
        return ((b - a) - axis * (b - a).dot(axis)).normalized()


def pose_frame(rig, standing, frame, right_foot):
    pose = Pose(rig)
    # 接触の境界をまたぐ小数フレームにも同じ支持姿勢が補間されるようにする。
    weight = ramp(frame, 17.5, 41) * (1 - ramp(frame, 119, 140.5))
    lean = ramp(frame, 39, 65) * (1 - ramp(frame, 108, 138))
    if weight:
        pelvis = pose.source["pelvis"].translation
        breath = sin(2 * pi * (frame - 60) / 66) * lean
        seated = Vector((-0.09 - 0.155 * lean, 0.08 - 0.203 * lean,
                         0.765 - 0.036 * lean + 0.005 * breath))
        pose.move_pelvis((seated - pelvis) * weight)

        # 接触のあとで右へ体重を預ける。腰から頭までに屈曲を配分する。
        for name, pitch in (("pelvis", 13), ("spine", 34), ("spine_mid", 38),
                            ("chest", 43), ("neck", 41)):
            tilt = turn((0, 1, 0), -6 - 17 * lean) @ turn((1, 0, 0), pitch - 6 + 16 * lean)
            goal = tilt @ standing[name].to_quaternion()
            pose.rotate(name, pose.source[name].to_quaternion().slerp(goal, weight))

        head = pose.matrix("head")
        scan = ramp(frame, 66, 96)
        # 右端を回り込んでから家具裏の床へ視線を振る。接触時点ではまだ手元に視線を残す。
        floor_target = Vector((RIGHT_EDGE + 0.07 + 0.045 * scan, FRONT - 0.86 - 0.08 * scan, 0))
        gaze = WRIST.lerp(floor_target, lean) - head.translation
        orientation = head.to_quaternion()
        aimed = head.col[2].xyz.rotation_difference(gaze) @ orientation
        pose.rotate("head", orientation.slerp(aimed, weight))


        # 支持手は縁を上から越える弧を描き、指腹を下に向けて開く。
        hand = "hand.L"
        target = pose.source[hand].translation.lerp(WRIST, weight)
        target.z += 0.045 * sin(pi * weight)
        pole = pose.source_bend("upper_arm.L", "forearm.L", hand)
        pose.chain("upper_arm.L", "forearm.L", hand, target,
                   pole.lerp(Vector((0.9, 0.65, 0.05)), weight))
        flat = turn((1, 0, 0), 190)
        pose.rotate(hand, pose.source[hand].to_quaternion().slerp(flat, weight))
        for bone in rig.pose.bones[hand].children_recursive:
            # 指腹を天板へ下ろし、第2関節から先は水平へ戻す。親指は外側へ開く。
            digit = pose.matrix(bone.name)
            if bone.name.startswith("thumb"):
                direction = Vector((-0.67, -0.70, -0.28))
            else:
                slope = 0.39 if ".01." in bone.name else 0.10
                spread = {"index": -0.055, "middle": 0.0, "ring": 0.05, "pinky": 0.115}
                direction = Vector((spread[bone.name.split(".")[0]], -1, -slope))
            aligned = digit.col[1].xyz.rotation_difference(direction) @ digit.to_quaternion()
            pose.rotate(bone.name, digit.to_quaternion().slerp(aligned, weight))

        # 右腕は鉈の重さで下がる。胸の前屈をそのまま鉈に伝えると刃が天板へ振り込まれる。
        # 腰を落とす間は肘を後ろに引き、長い刃の先端を床から浮かせる。
        for part, pitch in (("upper_arm.R", 35), ("forearm.R", 19), ("hand.R", 52)):
            goal = turn((1, 0, 0), pitch) @ standing[part].to_quaternion()
            pose.rotate(part, pose.matrix(part).to_quaternion().slerp(goal, weight))

    for side, sign in (("L", 1), ("R", -1)):
        if not weight and (side == "L" or not 12 <= frame <= 80):
            continue
        upper, lower, foot = [f"{part}.{side}" for part in ("thigh", "shin", "foot")]
        goal = right_foot if side == "R" else pose.source[foot]
        pole = pose.source_bend(upper, lower, foot).lerp(Vector((0.74 * sign, -1, 0)), weight)
        pose.chain(upper, lower, foot, goal.translation, pole)
        pose.rotate(foot, goal.to_quaternion())

    for side in ("L", "R"):
        source = f"forearm.{side}"
        rotation = pose.keys.get((source, "rotation_quaternion"), rig.pose.bones[source].rotation_quaternion)
        pose.keys[f"forearm_twist.{side}", "rotation_quaternion"] = rotation.copy()
    return pose.keys


def bake(scene, rig):
    scene.frame_set(1)
    standing = {b.name: b.matrix.copy() for b in rig.pose.bones}
    frames = []
    for frame in range(1, 146):
        # 右足の一歩目だけを手の接地後へ遅らせる。着地後と戻り足はv40の軌跡に合流する。
        foot_frame = max(1, frame - 29) if 12 <= frame <= 80 else frame
        scene.frame_set(foot_frame)
        right_foot = rig.pose.bones["foot.R"].matrix.copy()
        scene.frame_set(frame)
        changes = pose_frame(rig, standing, frame, right_foot)
        # 区間外のキーも元クリップから採り、最初と最後の姿勢を厳密に引き継ぐ。
        original = {(b.name, prop): getattr(b, prop).copy() for b in rig.pose.bones
                    for prop in ("rotation_quaternion", "location")}
        frames.append((changes, original))

    action = rig.animation_data.action
    channels = sorted(set().union(*(changes.keys() for changes, _ in frames)))
    for name, prop in channels:
        path = rig.pose.bones[name].path_from_id(prop)
        values = []
        for changes, original in frames:
            value = changes.get((name, prop), original[name, prop])
            if values and prop == "rotation_quaternion":
                value.make_compatible(values[-1])
            values.append(value)
        for index in range(len(values[0])):
            curve = action.fcurves.find(path, index=index)
            if curve:
                action.fcurves.remove(curve)
            curve = action.fcurves.new(path, index=index, action_group=name)
            curve.keyframe_points.add(len(values))
            for frame, (key, value) in enumerate(zip(curve.keyframe_points, values), 1):
                key.co = (frame, value[index])
                key.interpolation = "LINEAR"
            curve.update()


def main():
    bpy.ops.wm.open_mainfile(filepath=str(FOLDER / "Warden_Ledge_Peek_v40_preview.blend"))
    scene = bpy.context.scene
    rig = scene.objects["WARDEN_RIG"]
    rig.animation_data.action.name = CLIP
    bake(scene, rig)

    ledge = scene.objects["Preview | ledge"]
    material = ledge.active_material
    bpy.data.objects.remove(ledge, do_unlink=True)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(RIGHT_EDGE + 0.60, FRONT - 0.30, TOP / 2))
    box = bpy.context.object
    box.name = "Preview | low furniture"
    box.dimensions = (1.20, 0.60, TOP)
    if material:
        box.data.materials.append(material)
    scene.frame_set(1)
    bpy.ops.object.select_all(action="DESELECT")
    rig.hide_set(False)
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(FOLDER / f"{CLIP}_preview.blend"), compress=True)
    bpy.ops.export_scene.fbx(
        filepath=str(CLIP_FOLDER / f"{CLIP}.fbx"), use_selection=True, object_types={"ARMATURE"},
        add_leaf_bones=False, bake_anim=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
    )


if __name__ == "__main__":
    main()
