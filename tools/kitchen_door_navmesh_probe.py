"""Compare unsplit and pre-split navigation at the AlphaScene kitchen door."""
import argparse
from collections import deque
from itertools import combinations
import json
import math
from pathlib import Path
import struct

EPS = 1e-5
HINGE = "975ed0c5-cf38e57d-2730250d-c93ce83e"
ANGLES = (-150, -120, -90, -60, -30, 0, 30, 60, 90, 120, 150)


def read_floor(path, height):
    data = path.read_bytes()
    if struct.unpack_from("<3i", data) != (0x4D534554, 1, 1):
        raise ValueError("Expected the project's single-tile MSET v1 file")
    header = struct.unpack_from("<15i", data, 48)
    if header[:2] != (0x444E4156, 7):
        raise ValueError("Expected Detour v7")
    poly_count, vert_count = header[6:8]
    vertices = list(struct.iter_unpack("<3f", data[148:148 + vert_count * 12]))
    offset = 148 + vert_count * 12
    floor = {}
    for index in range(poly_count):
        poly = struct.unpack_from("<I6H6HHBB", data, offset + 32 * index)
        count, area_type = poly[-2:]
        points = [vertices[i] for i in poly[1:1 + count]]
        if area_type >> 6 or not poly[-3] & 1 or any(abs(y - height) > 4 for x, y, z in points):
            continue
        floor[index] = ([(x, z) for x, _, z in points],
                        {neighbor - 1 for neighbor in poly[7:7 + count] if 0 < neighbor < 0x8000})
    return floor


def rectangle(position, center, half, degrees):
    angle = math.radians(degrees)
    u = (math.cos(angle), -math.sin(angle))
    v = (math.sin(angle), math.cos(angle))
    return [(axis, sum(p * n for p, n in zip(position, axis)) + shift)
            for basis, c, h in zip((u, v), center, half)
            for axis, shift in ((basis, c + h), (tuple(-n for n in basis), h - c))]


def signed(point, line):
    axis, offset = line
    return sum(a * b for a, b in zip(point, axis)) - offset


def clip(points, line, sign=1):
    result = []
    for a, b in zip(points, points[1:] + points[:1]):
        da, db = sign * signed(a, line), sign * signed(b, line)
        if da <= EPS:
            result.append(a)
        if (da < -EPS and db > EPS) or (db < -EPS and da > EPS):
            t = da / (da - db)
            result.append(tuple(x + t * (y - x) for x, y in zip(a, b)))
    return result


def area(points):
    return abs(sum(ax * bz - az * bx for (ax, az), (bx, bz)
                   in zip(points, points[1:] + points[:1]))) / 2


def intersection(points, lines):
    for line in lines:
        points = clip(points, line)
    return area(points) > EPS


def split(points, rectangles):
    cells = [points]
    for lines in rectangles:
        result = []
        for cell in cells:
            if not intersection(cell, lines):
                result.append(cell)
                continue
            for line in lines:
                outside = clip(cell, line, -1)
                if area(outside) > EPS:
                    result.append(outside)
                cell = clip(cell, line)
            if area(cell) > EPS:
                result.append(cell)
        cells = result
    return cells


def shared_edge(first, second):
    for a, b in zip(first, first[1:] + first[:1]):
        length = math.dist(a, b)
        if length < EPS:
            continue
        ux, uz = ((end - start) / length for start, end in zip(a, b))
        for c, d in zip(second, second[1:] + second[:1]):
            if any(abs(ux * (p[1] - a[1]) - uz * (p[0] - a[0])) > EPS for p in (c, d)):
                continue
            t, s = ((p[0] - a[0]) * ux + (p[1] - a[1]) * uz for p in (c, d))
            if min(length, max(t, s)) - max(0, min(t, s)) > EPS:
                return True
    return False


def graph(floor, rectangles):
    cells, groups = [], {}
    for parent, (points, _) in floor.items():
        groups[parent] = []
        for cell in split(points, rectangles):
            groups[parent].append(len(cells))
            cells.append(cell)
    links = [set() for _ in cells]
    for parent, (_, neighbors) in floor.items():
        pairs = list(combinations(groups[parent], 2))
        pairs.extend((a, b) for neighbor in neighbors if neighbor > parent and neighbor in groups
                     for a in groups[parent] for b in groups[neighbor])
        for a, b in pairs:
            if shared_edge(cells[a], cells[b]):
                links[a].add(b)
                links[b].add(a)
    return cells, links


def reachable(links, blocked, start):
    seen = {start}
    queue = deque(seen)
    while queue:
        for next_cell in links[queue.popleft()] - seen - blocked:
            seen.add(next_cell)
            queue.append(next_cell)
    return seen


def contains(poly, point):
    signs = [(bx - ax) * (point[1] - az) - (bz - az) * (point[0] - ax)
             for (ax, az), (bx, bz) in zip(poly, poly[1:] + poly[:1])]
    return min(signs) >= -EPS or max(signs) <= EPS


def connection(cells, links, blocked, endpoints, local):
    allowed = {i for i, polygon in enumerate(cells)
               if intersection(polygon, local)} - blocked
    matches = [{i for i in allowed if contains(cells[i], point)} for point in endpoints]
    return any(reachable(links, set(range(len(cells))) - allowed, start) & matches[1]
               for start in matches[0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    root = Path(__file__).resolve().parents[1] / "DirectXFrameworkVer2"
    parser.add_argument("--scene", type=Path, default=root / "Json/AlphaScene.json")
    parser.add_argument("--mesh", type=Path, default=root / "assets/NavMesh/Alpha_Kitchen_v13.navmesh")
    args = parser.parse_args()
    objects = json.loads(args.scene.read_text(encoding="utf-8-sig"))["Objects"]
    door = next(obj for obj in objects if any(c.get("HingeObject") == HINGE for c in obj["Components"]))
    components = {c["Type"]: c for c in door["Components"]}
    transform, collider = components["Transform"], components["BoxCollider"]
    settings = next(c for obj in objects for c in obj["Components"] if c["Type"] == "NavMeshSurface")
    position = tuple(transform["Position"][axis] for axis in "xz")
    y = transform["Position"]["y"]
    radius = settings["AgentRadius"]
    center = tuple(collider["Center"][axis] * transform["Scale"][axis] for axis in "xz")
    half = tuple(collider["Size"][axis] * transform["Scale"][axis] / 2 + radius for axis in "xz")
    shapes = [rectangle(position, center, half, angle) for angle in ANGLES]
    floor = read_floor(args.mesh, y)
    assert floor, "No polygons on the kitchen floor"
    original, original_links = graph(floor, [])
    cells, links = graph(floor, shapes)
    assert len(cells) > len(original), "Door sweep did not split the navmesh"
    print(f"Kitchen floor polygons: {len(original)} -> {len(cells)}")
    print("angle | whole polygon area blocked | pre-split area blocked")
    masks = {}
    for angle, shape in zip(ANGLES, shapes):
        original_mask = {i for i, cell in enumerate(original) if intersection(cell, shape)}
        mask = {i for i, cell in enumerate(cells) if intersection(cell, shape)}
        masks[angle] = original_mask, mask
        unsplit_area = sum(area(original[i]) for i in original_mask)
        split_area = sum(area(cells[i]) for i in mask)
        assert split_area <= unsplit_area + 0.01
        print(f"{angle:5} | {unsplit_area:26.2f} | {split_area:22.2f}")

    x, z = position
    # Limit the route probe to the immediate kitchen/landing. Other entrances
    # could otherwise make the two sides reachable even with the door closed.
    local = rectangle(position, (10, 0), (35, 33), 0)
    cases = (
        ("door, +90", 90, ((x + 6, z - 27), (x + 6, z + 3))),
        ("same side, +90", 90, ((x - 12, z + 6), (x + 3, z + 6))),
        ("door, -90", -90, ((x + 6, z - 27), (x + 6, z + 3))),
        ("same side, -90", -90, ((x - 12, z + 6), (x + 6, z + 6))),
    )
    for name, angle, endpoints in cases:
        before, after = masks[angle]
        baseline = connection(original, original_links, before, endpoints, local)
        experimental = connection(cells, links, after, endpoints, local)
        assert not baseline and experimental, name
        if name.startswith("door"):
            assert not connection(cells, links, masks[0][1], endpoints, local), name
        print(f"{name}: whole-polygon blocked, pre-split reachable")


if __name__ == "__main__":
    main()
