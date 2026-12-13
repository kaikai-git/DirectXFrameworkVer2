"""Blender 2.93: blender -b --python-exit-code 1 --python verify_low_peek_v41.py
Workbench の15枚も出す場合は末尾に -- --render-dir <保存先> を指定する。
"""

import argparse
from itertools import groupby
from math import atan2, degrees, floor, hypot, sqrt
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Vector


FOLDER = Path(__file__).resolve().parent
CLIP_FOLDER = FOLDER.parents[2] / "Animation" / "Enemy" / FOLDER.name
SOURCE = "Warden_Ledge_Peek_v40"
CLIP = "Warden_Low_Peek_v41"
FRAMES = range(1, 146)
TIMES = (0.55, 1.35, 2.5, 3.5, 4.65)
UP = Vector((0, 0, 1))
FORWARD = Vector((0, -1, 0))
LENGTH = 0.572


def preview(name):
    bpy.ops.wm.open_mainfile(filepath=str(FOLDER / (name + "_preview.blend")))
    scene = bpy.context.scene
    return scene, scene.objects["WARDEN_RIG"]


def set_frame(scene, frame):
    scene.frame_set(floor(frame), subframe=frame - floor(frame))


def diameter(points):
    points = np.array(points)
    return np.linalg.norm(points[:, None] - points, axis=2).max()


def span(values):
    return min(values), max(values)


def matrix_error(a, b):
    return abs(np.array(a) - np.array(b)).max()


def twist_angle(forearm, twist):
    deform = forearm.matrix @ forearm.bone.matrix_local.inverted()
    other = twist.matrix @ twist.bone.matrix_local.inverted()
    q = (deform.inverted() @ other).to_quaternion()
    return degrees(2 * atan2(hypot(q.x, q.y, q.z), abs(q.w)))


def vertical_range(delta):
    # 肩から見た水平距離を固定し、現在位置と連続した到達区間だけを採用する。
    radius = hypot(delta.x, delta.y)
    far = sqrt(max(0, (0.97 * LENGTH) ** 2 - radius ** 2))
    low, high = -far, far
    if radius < 0.40 * LENGTH:
        near = sqrt((0.40 * LENGTH) ** 2 - radius ** 2)
        if delta.z < 0:
            high = -near
        else:
            low = near
    return delta.z - low, high - delta.z


def bounds(obj):
    corners = np.array([obj.matrix_world @ Vector(v) for v in obj.bound_box])
    return corners.min(axis=0), corners.max(axis=0)


def mesh_masks(rig):
    hand = rig.pose.bones["hand.L"]
    excluded = {hand.name, *(bone.name for bone in hand.children_recursive)}
    result = []
    children = list(rig.children)
    while children:
        obj = children.pop()
        children.extend(obj.children)
        if obj.type != "MESH":
            continue
        keep = []
        for vertex in obj.data.vertices:
            group = max(vertex.groups, key=lambda g: g.weight, default=None)
            keep.append(group is None or obj.vertex_groups[group.group].name not in excluded)
        result.append((obj, np.array(keep), np.empty(3 * len(keep), dtype=np.float32)))
    return result


def deepest_vertex(deps, masks, low, high):
    worst = (0, "", -1)
    for obj, keep, buffer in masks:
        evaluated = obj.evaluated_get(deps)
        evaluated.data.vertices.foreach_get("co", buffer)
        m = np.array(evaluated.matrix_world)
        vertices = buffer.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]
        # 内部の点から最寄りの箱の面までの距離。箱の外側は負になる。
        depths = np.minimum(vertices - low, high - vertices).min(axis=1)
        depths[~keep] = -np.inf
        index = int(depths.argmax())
        if depths[index] > worst[0]:
            worst = (depths[index], obj.name, index)
    return worst


def render_views(scene, folder):
    folder.mkdir(parents=True, exist_ok=True)
    camera = scene.camera
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 2.85
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = 840
    scene.render.resolution_y = 840
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.film_transparent = False
    shading = scene.display.shading
    shading.light = "STUDIO"
    shading.color_type = "TEXTURE"
    shading.show_shadows = True
    shading.show_cavity = True
    shading.cavity_type = "WORLD"
    scene.view_settings.exposure = 0.60
    target = Vector((0.10, -0.14, 0.90))
    for view, offset in (("side", (3, 0, 0.78)), ("front", (0, -3, 1.06)),
                         ("rear_oblique", (-2.3, 2.2, 1.03))):
        camera.location = target + Vector(offset)
        camera.rotation_euler = (-Vector(offset)).to_track_quat("-Z", "Y").to_euler()
        for seconds in TIMES:
            set_frame(scene, 1 + 30 * seconds)
            scene.render.filepath = str(folder / f"{view}_{seconds:.2f}s.png")
            bpy.ops.render.render(write_still=True)
    print("Workbench PNGs:", folder)


def measure_reference():
    scene, rig = preview(SOURCE)
    bones = rig.pose.bones
    poses, left, right, wrists, ratio, down = {}, [], [], [], [], []
    for f in FRAMES:
        scene.frame_set(f)
        if f in (1, 145):
            poses[f] = {b.name: b.matrix.copy() for b in bones}
        left.append(bones["foot.L"].head.copy())
        right.append(bones["foot.R"].head.copy())
        if 41 <= f <= 118:
            wrists.append(bones["hand.L"].head.copy())
            delta = wrists[-1] - bones["upper_arm.L"].head
            ratio.append(delta.length / LENGTH)
            down.append(vertical_range(delta)[0])
    print("v40: feet L/start, R/planted", tuple(left[0]), tuple(right[75]),
          "L drift cm", 100 * diameter(left))
    print("v40: contact wrist m", tuple(wrists[35]), "travel cm", 100 * diameter(wrists),
          "reach fraction", span(ratio), "down reserve cm", 100 * min(down))
    print("v40: face Z standing/lean", tuple(poses[1]["head"].col[2].xyz),
          end=" ")
    scene.frame_set(90)
    print(tuple(bones["head"].matrix.col[2].xyz), "arm length m",
          sum(bones[n].length for n in ("upper_arm.L", "forearm.L")))
    assert poses[1]["head"].col[2].xyz.dot(FORWARD) > 0.95
    low, high = bounds(scene.objects["Preview | ledge"])
    print("v40 ledge bounds:", low, high, "f90 head:", tuple(bones["head"].head),
          "head outside right edge cm:", (low[0] - bones["head"].head.x) * 100)
    return poses, left, right


def measure_preview(reference, render_dir):
    endpoints, original_left, original_right = reference
    scene, rig = preview(CLIP)
    bones = rig.pose.bones
    action = rig.animation_data.action
    assert action.name == CLIP and tuple(action.frame_range) == (1, 145)
    assert (scene.frame_start, scene.frame_end, scene.render.fps, scene.render.fps_base) == (1, 145, 30, 1)
    assert len(bones) == 85 and not any(b.constraints for b in bones)
    assert not any(c.data_path.startswith(bones["root"].path_from_id() + ".") for c in action.fcurves)
    for side in ("L", "R"):
        path = bones["forearm_twist." + side].path_from_id("rotation_quaternion")
        for i in range(4):
            keys = action.fcurves.find(path, index=i).keyframe_points
            assert [p.co.x for p in keys] == list(FRAMES)
    assert "Preview | ledge" not in scene.objects
    low, high = bounds(scene.objects["Preview | low furniture"])
    assert np.allclose(high - low, [1.2, 0.6, 0.81]) and abs(low[2]) < 1e-6
    masks = mesh_masks(rig)
    deps = bpy.context.evaluated_depsgraph_get()
    print("collision meshes, vertices:", len(masks), sum(len(mask) for _, mask, _ in masks))
    poses, left, right, root, twist = {}, [], [], [], {"L": [], "R": []}
    worst = (0, "", -1, 1)
    for f in FRAMES:
        scene.frame_set(f)
        poses[f] = {b.name: np.array(b.matrix) for b in bones}
        root.append(matrix_error(poses[f]["root"], endpoints[1]["root"]))
        left.append((rig.matrix_world @ bones["foot.L"].head).copy())
        right.append((rig.matrix_world @ bones["foot.R"].head).copy())
        for side in twist:
            twist[side].append(twist_angle(bones["forearm." + side], bones["forearm_twist." + side]))
        depth, obj, index = deepest_vertex(deps, masks, low, high)
        if depth > worst[0]:
            worst = depth, obj, index, f
    differences = [max(matrix_error(poses[f][n], m) for n, m in endpoints[f].items()) for f in endpoints]
    print("v40 endpoint errors (1,145):", differences, "root error:", max(root))
    print("left foot travel cm:", 100 * diameter(left), "maximum foot path difference from v40 L/R cm:",
          [100 * max((a - b).length for a, b in zip(new, old))
           for new, old in ((left, original_left), (right, original_right))])
    # 右足は接触後に踏み出す。v41自身の足首が立位の高さにある連続区間で滑りを測る。
    stance = []
    for planted, group in groupby(FRAMES, key=lambda f: abs(right[f-1].z - right[0].z) <= 0.001):
        frames = list(group)
        if planted:
            stance.append((frames[0], frames[-1], diameter([right[f-1] for f in frames]) * 100))
    print("right stance first/last frame, drift cm:", stance)
    if worst[0] > 0:
        print("max penetration cm, object, vertex, frame:", worst[0] * 100, *worst[1:])
    else:
        print("max penetration: 0 cm (no penetrating vertex in any frame)")
    print("twist deformation deg L/R:", [max(twist[s]) for s in ("L", "R")])

    wrists, palm, fingers, down, up, ratios_down, ratios_up = [], [], [], [], [], [], []
    # イベント時刻は小数フレーム。境界と整数フレームの両方で検査する。
    for f in [41, *np.arange(41.5, 119, 0.25), 118.9]:
        set_frame(scene, f)
        wrist = rig.matrix_world @ bones["hand.L"].head
        wrists.append(wrist.copy())
        palm.append(degrees(bones["hand.L"].matrix.col[2].xyz.angle(-UP)))
        for finger in ("index", "middle", "ring", "pinky"):
            tip = bones[f"{finger}.03.L"].tail
            base = bones[f"{finger}.01.L"].head
            fingers.append(degrees((tip - base).angle(FORWARD)))
        delta = wrist - (rig.matrix_world @ bones["upper_arm.L"].head)
        d, u = vertical_range(delta)
        down.append(d)
        up.append(u)
        ratios_down.append((delta - 0.14 * UP).length / LENGTH)
        ratios_up.append((delta + 0.14 * UP).length / LENGTH)
    print("contact wrist xyz m:", tuple(wrists[0]), "Z range m:", span([w.z for w in wrists]),
          "travel cm:", 100 * diameter(wrists), "distance from near edge cm:", 100 * (high[1] - wrists[0].y))
    print("max palm from down, fingers from forward deg:", max(palm), max(fingers))
    print("IK arm fraction at -/+14 cm:", span(ratios_down), span(ratios_up),
          "min continuous down/up reserve cm:", min(down) * 100, min(up) * 100)

    inside = []
    for f in np.arange(1, 145.25, 0.25):
        set_frame(scene, f)
        head_xy = np.array(rig.matrix_world @ bones["head"].head)[:2]
        if np.all(low[:2] <= head_xy) and np.all(head_xy <= high[:2]):
            inside.append(f)
    print("frames with head over furniture:", inside, "right edge and hand inset cm:",
          low[0] * 100, (wrists[0].x - low[0]) * 100)
    heads, aim_errors, floor_distances, floor_insets, side_clearance = [], [], [], [], []
    # 指定領域の内側に固定した基準点で角度を測り、実際の視線と床の交点も別に検査する。
    target = Vector((low[0] + 0.10, low[1] - 0.30, 0))
    for f in range(61, 107):
        scene.frame_set(f)
        head = bones["head"].head
        face = bones["head"].matrix.col[2].xyz.normalized()
        assert face.z < 0 and face.x > 0
        aim_errors.append(degrees(face.angle(target - head)))
        floor_hit = head - face * (head.z / face.z)
        floor_distances.append(low[1] - floor_hit.y)
        floor_insets.append(floor_hit.x - low[0])
        # 視線が右側面の平面を横切る時、すでに奥の面を通り過ぎていれば家具に遮られない。
        side_y = head.y + face.y * (low[0] - head.x) / face.x
        side_clearance.append(low[1] - side_y)
        heads.append(tuple(head))
    head_min, head_max = np.min(heads, axis=0), np.max(heads, axis=0)
    print("head xyz min/max m:", head_min, head_max, "min clearance cm:", 100 * (head_min[2] - high[2]),
          "max aim error deg:", max(aim_errors), "floor beyond far edge cm:", np.array(span(floor_distances)) * 100)
    print("head offset ranges (right of side, behind front, above top) cm:",
          (low[0] - np.array([head_max[0], head_min[0]])) * 100,
          (high[1] - np.array([head_max[1], head_min[1]])) * 100,
          (np.array([head_min[2], head_max[2]]) - high[2]) * 100)
    print("gaze floor inset cm:", np.array(span(floor_insets)) * 100,
          "min sightline clearance behind far corner cm:", min(side_clearance) * 100)
    if render_dir:
        render_views(scene, render_dir)
    assert max(differences) <= 1e-4 and max(root) <= 1e-4
    assert diameter(left) < 0.005 and max(v[2] for v in stance) <= 0.5
    assert worst[0] <= 0.01 and max(max(v) for v in twist.values()) <= 1
    assert diameter(wrists) < 0.005 and max(abs(w.z - 0.847) for w in wrists) <= 0.01
    assert all(0.10 <= w.x <= 0.25 and -0.60 <= w.y <= -0.40 for w in wrists)
    assert abs(high[1] - wrists[0].y - 0.08) < 1e-4 and max(palm) <= 15 and max(fingers) <= 25
    assert min(ratios_down + ratios_up) >= 0.40 and max(ratios_down + ratios_up) <= 0.97
    assert 0.20 <= wrists[0].x - low[0] <= 0.35
    assert not inside and head_max[0] <= low[0] - 0.15
    assert head_max[1] <= high[1] - 0.20 and head_min[2] > high[2]
    assert min(side_clearance) >= 0 and 0 <= min(floor_insets) <= max(floor_insets) <= 0.60
    assert max(aim_errors) <= 20 and min(floor_distances) >= 0 and max(floor_distances) <= 0.40
    return poses


def compare_fbx(poses):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(CLIP_FOLDER / (CLIP + ".fbx")))
    scene = bpy.context.scene
    assert [(o.name, o.type) for o in scene.objects] == [("WARDEN_RIG", "ARMATURE")]
    rig = scene.objects["WARDEN_RIG"]
    assert tuple(rig.animation_data.action.frame_range) == (2, 146)
    assert (scene.render.fps, scene.render.fps_base) == (30, 1)
    assert set(rig.pose.bones.keys()) == set(poses[1]) and len(rig.pose.bones) == 85
    errors, head_errors = {}, []
    for f in FRAMES:
        scene.frame_set(f + 1)
        for b in rig.pose.bones:
            error = matrix_error(poses[f][b.name], b.matrix)
            errors[b.name] = max(errors.get(b.name, (0, 0)), (error, f))
            head_errors.append(np.linalg.norm(poses[f][b.name][:3, 3] - np.array(b.head)))
    worst = max((error, name, f) for name, (error, f) in errors.items())
    print("FBX: 85 bones, 2..146, 30 fps. Max matrix error, bone, preview frame:", worst)
    print("FBX max bone head position difference cm:", max(head_errors) * 100)
    print("FBX max matrix error outside apron and coat:",
          max(error for n, (error, _) in errors.items() if not n.startswith(("apron_", "coat_"))))
    print("FBX bones above 1e-4:", sorted(n for n in errors if errors[n][0] > 1e-4))
    assert worst[0] <= 1e-4, worst


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--render-dir", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    compare_fbx(measure_preview(measure_reference(), args.render_dir))
    print("PASS")


if __name__ == "__main__":
    main()
