"""敵キャラクター「袋頭」の設定画（正面・右側面・背面の3面図）をSVGで描き出す。

3Dモデルは使わず、イラストのデザイン資料として描く。各部位はメートル単位で定義し、
3面図で肩・肘・手首・膝などの高さがそろうようにしている。
実行: python build_enemy_sackhead_sheet.py  （標準ライブラリのみ。Blender同梱のPythonでよい）
"""
import math
import random
from pathlib import Path

OUT = Path(__file__).resolve().parent / "EnemySackHead_design_v01.svg"
random.seed(5)

W, H = 3000, 1520
S = 540.0          # 1m あたりのピクセル数
GROUND = 1300.0    # 地面の高さ（ピクセル）
INK = "#1a120e"
FONT = "'Yu Gothic UI','Yu Gothic','Meiryo',sans-serif"

PAL = {
    "burlap": "#8c7658", "burlap_dark": "#5c4a35", "rope": "#6e5a3b", "rope_dark": "#43351f",
    "shirt": "#5e1a15", "pants": "#323d2c", "pants_dark": "#232b1f", "apron": "#4b2f20", "apron_dark": "#2e1c13",
    "glove": "#1d1817", "boot": "#2b231e", "mud": "#5a4a35", "blood": "#4c0a07", "blood_dry": "#260504",
    "steel": "#8a8781", "steel_dark": "#4d4b47", "rust": "#7a3f1b", "handle": "#3b261a", "void": "#050403",
    "rim": "#3a2a1c", "thread": "#1b120d",
}

out = []


def add(text):
    out.append(text)


# ================================================================ 座標と形の道具

class View:
    """人物ごとの座標変換。x は人物の左が+（正面図では画面右）、y は上が+（メートル）。"""

    def __init__(self, cx, ground=GROUND, scale=S, mirror=1.0):
        self.cx, self.ground, self.scale, self.mirror = cx, ground, scale, mirror
        self.pivot, self.angle = (0.0, 0.0), 0.0

    def p(self, x, y):
        if self.angle:
            px, py = self.pivot
            dx, dy = x - px, y - py
            c, s = math.cos(self.angle), math.sin(self.angle)
            x, y = px + dx * c - dy * s, py + dx * s + dy * c
        return (self.cx + self.mirror * x * self.scale, self.ground - y * self.scale)

    def pts(self, points):
        return [self.p(x, y) for x, y in points]

    def rotated(self, pivot, degrees):
        # 人物の座標で回してから左右反転するため、背面図でも同じ側へ傾く
        self.pivot, self.angle = pivot, math.radians(degrees)
        return self

    def reset(self):
        self.angle = 0.0
        return self


def smooth_d(points, closed=True, tension=1.0):
    """点列を通るなめらかな曲線（Catmull-Rom を3次ベジェへ変換）。"""
    n = len(points)
    d = f"M {points[0][0]:.1f} {points[0][1]:.1f} "
    for i in range(n if closed else n - 1):
        p0 = points[(i - 1) % n] if closed else points[max(i - 1, 0)]
        p1 = points[i]
        p2 = points[(i + 1) % n] if closed else points[min(i + 1, n - 1)]
        p3 = points[(i + 2) % n] if closed else points[min(i + 2, n - 1)]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6 * tension, p1[1] + (p2[1] - p0[1]) / 6 * tension)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6 * tension, p2[1] - (p3[1] - p1[1]) / 6 * tension)
        d += f"C {c1[0]:.1f} {c1[1]:.1f} {c2[0]:.1f} {c2[1]:.1f} {p2[0]:.1f} {p2[1]:.1f} "
    return d + ("Z" if closed else "")


def poly_d(points, closed=True):
    return "M " + " L ".join(f"{x:.1f} {y:.1f}" for x, y in points) + (" Z" if closed else "")


def part(d, fill, texture=None, shade="shade", stroke_width=2.6, extra=""):
    """塗り（質感フィルター付き）→ 陰の重ね → 輪郭線 の順に描く。"""
    filt = f' filter="url(#{texture})"' if texture else ""
    add(f'<path d="{d}" fill="{fill}"{filt} {extra}/>')
    if shade:
        add(f'<path d="{d}" fill="url(#{shade})"/>')
    add(f'<path d="{d}" fill="none" stroke="{INK}" stroke-width="{stroke_width}" stroke-linejoin="round"/>')


def line(d, color=INK, width=2.0, opacity=1.0, dash=None):
    dash_attr = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" stroke-opacity="{opacity}" '
        f'stroke-linecap="round" stroke-linejoin="round"{dash_attr}/>')


def blob(d, fill, opacity=1.0):
    add(f'<path d="{d}" fill="{fill}" fill-opacity="{opacity}"/>')


def limb(chain):
    """(x, y, 太さ) の関節列から、太さの変わる腕・指の輪郭を作る。"""
    left, right = [], []
    for i, (x, y, w) in enumerate(chain):
        a = chain[max(i - 1, 0)]
        b = chain[min(i + 1, len(chain) - 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy) or 1.0
        nx, ny = -dy / length, dx / length
        left.append((x + nx * w / 2, y + ny * w / 2))
        right.append((x - nx * w / 2, y - ny * w / 2))
    return left + right[::-1]


def ragged(x0, y0, x1, y1, count, depth, seed_shift=0.0):
    """布の破れた縁。始点から終点へ、三角にぎざぎざの点列を作る。"""
    points = []
    for i in range(count + 1):
        t = i / count
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        if 0 < i < count:
            y -= depth * (0.35 + random.random() * 0.65) if i % 2 else depth * random.random() * 0.2
            x += random.uniform(-0.004, 0.004)
        points.append((x, y))
    return points


def jagged(cx, cy, rx, ry, tilt_deg, count=13, roughness=0.28):
    tilt = math.radians(tilt_deg)
    points = []
    for i in range(count):
        a = i / count * math.tau
        k = 1.0 + random.uniform(-roughness, roughness)
        x, y = math.cos(a) * rx * k, math.sin(a) * ry * k
        points.append((cx + x * math.cos(tilt) - y * math.sin(tilt), cy + x * math.sin(tilt) + y * math.cos(tilt)))
    return points


def drip(v, x, top, length, width):
    """上から垂れた血の筋（先端が丸くたまる）。"""
    pts = [(x - width, top), (x + width, top), (x + width * 0.7, top - length * 0.6), (x + width * 1.15, top - length),
           (x, top - length - width * 1.1), (x - width * 1.15, top - length), (x - width * 0.7, top - length * 0.6)]
    blob(smooth_d(v.pts(pts)), "url(#bloodGrad)", 0.92)


# ================================================================ 部位（正面・背面で共通）

def legs_front(v, back=False):
    for side in (1, -1):
        leg = [(0.02 * side, 0.97), (0.19 * side, 0.97), (0.185 * side, 0.80), (0.176 * side, 0.62),
               (0.172 * side, 0.54), (0.165 * side, 0.40), (0.158 * side, 0.24), (0.15 * side, 0.12),
               (0.082 * side, 0.12), (0.078 * side, 0.24), (0.074 * side, 0.40), (0.068 * side, 0.54),
               (0.062 * side, 0.62), (0.05 * side, 0.80)]
        part(smooth_d(v.pts(leg), tension=0.6), PAL["pants"], "fabric")
        # 膝のしわと裾の泥
        for k in range(3):
            y = 0.56 + k * 0.025
            line(smooth_d(v.pts([(0.08 * side, y), (0.12 * side, y - 0.012), (0.165 * side, y + 0.004)]), False),
                 INK, 1.4, 0.45)
        blob(smooth_d(v.pts([(0.08 * side, 0.12), (0.15 * side, 0.12), (0.156 * side, 0.22), (0.12 * side, 0.18),
                             (0.08 * side, 0.21)])), PAL["mud"], 0.55)
        if back:
            line(smooth_d(v.pts([(0.12 * side, 0.95), (0.118 * side, 0.6), (0.115 * side, 0.15)]), False),
                 "#1c2318", 1.6, 0.7)
    pelvis = [(-0.17, 1.12), (0.17, 1.12), (0.19, 0.97), (0.04, 0.85), (-0.04, 0.85), (-0.19, 0.97)]
    part(smooth_d(v.pts(pelvis), tension=0.5), PAL["pants"], "fabric")
    if back:
        for side in (1, -1):
            pocket = [(0.04 * side, 1.06), (0.15 * side, 1.06), (0.145 * side, 0.95), (0.05 * side, 0.94)]
            part(poly_d(v.pts(pocket)), "#2b3426", None, None, 1.6)
            line(poly_d(v.pts([(0.05 * side, 1.045), (0.14 * side, 1.045)]), False), "#6b6050", 1.2, 0.6, "4 3")
    else:
        line(smooth_d(v.pts([(0.0, 1.12), (0.0, 0.98), (0.03, 0.88)]), False), INK, 1.5, 0.6)


def boots_front(v):
    for side in (1, -1):
        boot = [(0.168 * side, 0.135), (0.075 * side, 0.135), (0.068 * side, 0.07), (0.058 * side, 0.03),
                (0.07 * side, 0.0), (0.19 * side, 0.0), (0.198 * side, 0.035), (0.182 * side, 0.08)]
        part(smooth_d(v.pts(boot), tension=0.6), PAL["boot"], "leather")
        part(poly_d(v.pts([(0.07 * side, 0.0), (0.19 * side, 0.0), (0.192 * side, 0.018), (0.066 * side, 0.018)])),
             "#161210", None, None, 1.6)
        for k in range(3):
            y = 0.115 - k * 0.022
            line(poly_d(v.pts([(0.095 * side, y), (0.15 * side, y - 0.012)]), False), "#6a5a46", 1.6, 0.8)
            line(poly_d(v.pts([(0.15 * side, y), (0.095 * side, y - 0.012)]), False), "#6a5a46", 1.6, 0.8)
        blob(smooth_d(v.pts([(0.07 * side, 0.02), (0.19 * side, 0.02), (0.185 * side, 0.06), (0.12 * side, 0.045),
                             (0.08 * side, 0.06)])), PAL["mud"], 0.7)


def torso_front(v, back=False):
    torso = [(-0.16, 1.10), (-0.172, 1.24), (-0.186, 1.35), (-0.207, 1.42), (-0.186, 1.468), (-0.10, 1.497),
             (0.0, 1.502), (0.10, 1.497), (0.186, 1.468), (0.207, 1.42), (0.186, 1.35), (0.172, 1.24), (0.16, 1.10)]
    part(smooth_d(v.pts(torso), tension=0.7), "url(#plaid)", "fabric")
    if back:
        # 猫背: 丸い背中の一番高いところに光を当て、肩甲骨の下に陰を作る
        blob(smooth_d(v.pts([(-0.12, 1.43), (0.12, 1.43), (0.13, 1.33), (0.0, 1.30), (-0.13, 1.33)])), "#ffffff", 0.07)
        for side in (1, -1):
            line(smooth_d(v.pts([(0.03 * side, 1.40), (0.10 * side, 1.34), (0.14 * side, 1.26)]), False), INK, 1.6, 0.5)
        line(smooth_d(v.pts([(0.0, 1.47), (0.005, 1.30), (0.0, 1.12)]), False), INK, 1.4, 0.4)
    # 汗じみ・血の染み
    blob(smooth_d(v.pts([(-0.09, 1.30), (-0.03, 1.33), (-0.01, 1.26), (-0.06, 1.22)])), PAL["blood_dry"], 0.35)


def arm_front(v, side, back=False):
    """side=-1: 人物の右腕（包丁を持つ）、+1: 左腕（長い指を垂らす）。"""
    glove = [(0.266 * side, 0.875, 0.068), (0.272 * side, 0.80, 0.062)]
    part(smooth_d(v.pts(limb(glove)), tension=0.6), PAL["glove"], "leather")
    sleeve = [(0.19 * side, 1.448, 0.13), (0.225 * side, 1.27, 0.112), (0.245 * side, 1.10, 0.10),
              (0.257 * side, 0.97, 0.09), (0.265 * side, 0.872, 0.086)]
    part(smooth_d(v.pts(limb(sleeve)), tension=0.6), "url(#plaid)", "fabric")
    # 肘のしわ
    line(smooth_d(v.pts([(0.215 * side, 1.12), (0.245 * side, 1.105), (0.275 * side, 1.115)]), False), INK, 1.4, 0.5)
    # 破れた袖口
    cuff = [(0.222 * side, 0.89), (0.308 * side, 0.89)] + ragged(0.308 * side, 0.858, 0.222 * side, 0.858, 8, 0.03)
    part(poly_d(v.pts(cuff)), "url(#plaid)", "fabric", "shade", 2.0)


def left_hand_front(v):
    """人物の左手: 人間より長く細い指を力なく垂らし、指先を内へ曲げる。"""
    palm = [(0.252, 0.80), (0.292, 0.80), (0.298, 0.75), (0.293, 0.695), (0.262, 0.69), (0.248, 0.74)]
    part(smooth_d(v.pts(palm), tension=0.6), PAL["glove"], "leather")
    for i, (dx, length, curl) in enumerate(((0.0, 0.135, 1.2), (0.012, 0.15, 0.9), (0.024, 0.142, 1.1),
                                           (0.035, 0.118, 1.5))):
        bx = 0.258 + dx
        chain = [(bx, 0.70, 0.0165), (bx + 0.002, 0.70 - length * 0.42, 0.0145),
                 (bx - 0.005 * curl, 0.70 - length * 0.78, 0.0115), (bx - 0.016 * curl, 0.70 - length, 0.0065)]
        part(smooth_d(v.pts(limb(chain)), tension=0.6), PAL["glove"], None, "shade", 1.8)
        for k in (0.42, 0.78):
            y = 0.70 - length * k
            line(poly_d(v.pts([(bx - 0.006, y), (bx + 0.006, y + 0.003)]), False), "#4a3f3a", 1.2, 0.8)
    thumb = [(0.252, 0.74, 0.018), (0.244, 0.69, 0.015), (0.242, 0.655, 0.009)]
    part(smooth_d(v.pts(limb(thumb)), tension=0.6), PAL["glove"], None, "shade", 1.8)
    blob(smooth_d(v.pts([(0.27, 0.78), (0.29, 0.775), (0.285, 0.74)])), "#ffffff", 0.12)


def right_hand_front(v):
    """人物の右手: 肉切り包丁を握った拳。柄尻が拳の上へ突き出る。"""
    handle = [(-0.291, 0.86), (-0.265, 0.86), (-0.265, 0.77), (-0.291, 0.77)]
    part(poly_d(v.pts(handle)), PAL["handle"], "leather", "shade", 2.0)
    for y in (0.84, 0.81):
        cx, cy = v.p(-0.278, y)
        add(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="3.2" fill="#a59b8c" stroke="{INK}" stroke-width="1"/>')
    blade = [(-0.307, 0.687), (-0.247, 0.687), (-0.242, 0.53), (-0.252, 0.517), (-0.241, 0.505), (-0.238, 0.40),
             (-0.25, 0.39), (-0.239, 0.38), (-0.24, 0.355), (-0.262, 0.333), (-0.302, 0.343), (-0.312, 0.36)]
    part(poly_d(v.pts(blade)), "url(#steelGrad)", "metal", None, 2.2)
    blob(smooth_d(v.pts([(-0.30, 0.66), (-0.26, 0.665), (-0.262, 0.60), (-0.29, 0.58)])), PAL["rust"], 0.55)
    blob(smooth_d(v.pts([(-0.295, 0.47), (-0.255, 0.48), (-0.25, 0.40), (-0.27, 0.36), (-0.3, 0.40)])), PAL["blood"], 0.85)
    line(poly_d(v.pts([(-0.296, 0.68), (-0.299, 0.36)]), False), "#c8c3bb", 1.2, 0.5)
    fist = [(-0.306, 0.792), (-0.25, 0.792), (-0.242, 0.752), (-0.244, 0.70), (-0.26, 0.684), (-0.30, 0.684),
            (-0.313, 0.71), (-0.312, 0.762)]
    part(smooth_d(v.pts(fist), tension=0.7), PAL["glove"], "leather")
    for k in range(4):
        y = 0.775 - k * 0.022
        line(smooth_d(v.pts([(-0.252, y), (-0.246, y - 0.01), (-0.252, y - 0.02)]), False), "#4a3f3a", 1.3, 0.9)


def apron_front(v):
    apron = [(-0.12, 1.385), (0.12, 1.385), (0.15, 1.24), (0.16, 1.10), (0.20, 0.80), (0.222, 0.44)]
    apron += ragged(0.222, 0.43, -0.222, 0.43, 14, 0.04)
    apron += [(-0.222, 0.44), (-0.20, 0.80), (-0.16, 1.10), (-0.15, 1.24)]
    part(poly_d(v.pts(apron)), PAL["apron"], "leather")
    # 革の重さで垂れたひだ
    for x0, x1 in ((-0.13, -0.15), (-0.05, -0.06), (0.04, 0.05), (0.12, 0.14)):
        line(smooth_d(v.pts([(x0 * 0.7, 1.10), (x0, 0.90), ((x0 + x1) / 2, 0.68), (x1, 0.46)]), False), INK, 1.6, 0.45)
        line(smooth_d(v.pts([(x0 * 0.7 + 0.012, 1.08), (x0 + 0.012, 0.90), ((x0 + x1) / 2 + 0.012, 0.68),
                             (x1 + 0.012, 0.47)]), False), "#8a6a50", 1.3, 0.35)
    # 胸ポケット（縫い目付き）
    pocket = [(-0.005, 1.31), (0.105, 1.31), (0.10, 1.20), (0.0, 1.20)]
    part(poly_d(v.pts(pocket)), "#432a1c", "leather", "shade", 1.8)
    line(poly_d(v.pts([(0.006, 1.298), (0.094, 1.298), (0.09, 1.212), (0.01, 1.212)])), "#a58460", 1.1, 0.7, "4 3")
    # 縦に垂れた血の筋と飛び散り
    # 拭った跡の広い汚れの上に、細い筋が垂れる。太く鮮やかにするとケチャップのように見えるため控えめにする。
    for pts in ([(-0.13, 1.06), (-0.04, 1.08), (-0.02, 0.98), (-0.09, 0.93), (-0.14, 0.97)],
                [(0.03, 0.80), (0.12, 0.83), (0.15, 0.74), (0.06, 0.70)]):
        blob(smooth_d(v.pts(pts)), PAL["blood_dry"], 0.45)
    for x, top, length, width in ((-0.10, 1.30, 0.40, 0.009), (-0.075, 1.07, 0.48, 0.006), (0.065, 1.12, 0.32, 0.008),
                                  (0.14, 0.95, 0.26, 0.005), (-0.15, 0.95, 0.22, 0.005), (0.09, 0.80, 0.28, 0.007),
                                  (-0.03, 0.98, 0.20, 0.004)):
        drip(v, x, top, length, width)
    for _ in range(14):
        x, y = random.uniform(-0.18, 0.18), random.uniform(0.5, 1.3)
        cx, cy = v.p(x, y)
        add(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="{random.uniform(1.0, 2.6):.1f}" fill="{PAL["blood"]}" '
            f'fill-opacity="0.75"/>')
    # 腰ひも（左右から後ろへ回る）
    for side in (1, -1):
        part(poly_d(v.pts([(0.15 * side, 1.115), (0.178 * side, 1.115), (0.178 * side, 1.095), (0.153 * side, 1.095)])),
             PAL["apron_dark"], None, None, 1.4)
        part(smooth_d(v.pts(limb([(0.115 * side, 1.385, 0.014), (0.09 * side, 1.45, 0.013),
                                  (0.06 * side, 1.50, 0.012)])), tension=0.6), PAL["apron_dark"], None, None, 1.4)


def apron_back(v):
    # 背面からは、エプロンの両脇と、腰で結んだ蝶結びだけが見える
    for side in (1, -1):
        strip = [(0.16 * side, 1.10), (0.205 * side, 0.80), (0.222 * side, 0.44), (0.20 * side, 0.43),
                 (0.185 * side, 0.80), (0.15 * side, 1.10)]
        part(poly_d(v.pts(strip)), PAL["apron_dark"], None, None, 1.8)


def apron_tie_back(v):
    band = [(-0.172, 1.115), (0.172, 1.115), (0.172, 1.095), (-0.172, 1.095)]
    part(poly_d(v.pts(band)), PAL["apron_dark"], "leather", None, 1.6)
    for side in (1, -1):
        loop = [(0.0, 1.105), (0.04 * side, 1.13), (0.07 * side, 1.12), (0.065 * side, 1.09), (0.03 * side, 1.09)]
        part(smooth_d(v.pts(loop), tension=0.8), PAL["apron_dark"], "leather", None, 1.6)
        tail = [(0.005 * side, 1.10, 0.016), (0.03 * side, 1.02, 0.014), (0.022 * side, 0.94, 0.012)]
        part(smooth_d(v.pts(limb(tail)), tension=0.6), PAL["apron_dark"], None, None, 1.6)
    knot = jagged(0.0, 1.103, 0.016, 0.014, 0, 9, 0.1)
    part(smooth_d(v.pts(knot)), PAL["apron"], None, None, 1.6)
    # 首の後ろのひも
    for side in (1, -1):
        part(smooth_d(v.pts(limb([(0.06 * side, 1.50, 0.012), (0.03 * side, 1.53, 0.012)])), tension=0.6),
             PAL["apron_dark"], None, None, 1.4)


def skirt_front(v):
    """袋の裾: 首元から肩へ広がり、端は不揃いに破れている。"""
    random.seed(200)
    top = [(-0.06, 1.58), (-0.11, 1.552), (-0.165, 1.51), (-0.205, 1.476)]
    bottom = ragged(-0.205, 1.468, 0.205, 1.468, 18, 0.035)
    pts = top + bottom + [(0.165, 1.51), (0.11, 1.552), (0.06, 1.58)]
    part(poly_d(v.pts(pts)), PAL["burlap"], "fabric")
    # ロープで絞られて放射状に寄ったしわ
    for x0, x1 in ((-0.03, -0.09), (-0.015, -0.16), (0.0, -0.03), (0.015, 0.13), (0.035, 0.19), (0.045, 0.07)):
        line(smooth_d(v.pts([(x0, 1.565), ((x0 + x1) / 2, 1.52), (x1, 1.48)]), False), PAL["burlap_dark"], 1.8, 0.8)
    blob(smooth_d(v.pts([(-0.15, 1.50), (-0.06, 1.52), (-0.05, 1.48), (-0.16, 1.47)])), PAL["blood_dry"], 0.35)


def rope_front(v, back=False):
    band = [(-0.068, 1.588), (0.0, 1.582), (0.068, 1.588), (0.066, 1.556), (0.0, 1.55), (-0.066, 1.556)]
    part(smooth_d(v.pts(band), tension=0.6), PAL["rope"], "fabric", "shade", 2.2)
    for i in range(9):
        x = -0.06 + i * 0.015
        line(poly_d(v.pts([(x, 1.584), (x + 0.008, 1.553)]), False), PAL["rope_dark"], 1.6, 0.9)
    if back:
        return
    for chain in ([(0.03, 1.56, 0.02), (0.042, 1.48, 0.017), (0.046, 1.395, 0.015)],
                  [(0.012, 1.56, 0.02), (0.0, 1.495, 0.017), (-0.01, 1.435, 0.014)]):
        part(smooth_d(v.pts(limb(chain)), tension=0.6), PAL["rope"], "fabric", "shade", 1.8)
        tip = chain[-1]
        for k in (-1, 0, 1):
            line(poly_d(v.pts([(tip[0] + k * 0.004, tip[1]), (tip[0] + k * 0.008, tip[1] - 0.02)]), False),
                 PAL["rope"], 1.4)
    knot = jagged(0.024, 1.566, 0.024, 0.02, 10, 9, 0.12)
    part(smooth_d(v.pts(knot)), PAL["rope"], "fabric", "shade", 2.0)
    line(smooth_d(v.pts([(0.008, 1.57), (0.025, 1.556), (0.04, 1.572)]), False), PAL["rope_dark"], 1.5)


HEAD_OUTLINE = [(0.05, 1.585), (0.11, 1.612), (0.145, 1.66), (0.158, 1.72), (0.156, 1.785), (0.152, 1.84),
                (0.163, 1.872), (0.172, 1.893), (0.15, 1.91), (0.12, 1.922), (0.05, 1.932), (-0.03, 1.93),
                (-0.10, 1.915), (-0.138, 1.893), (-0.16, 1.865), (-0.17, 1.83), (-0.16, 1.815), (-0.153, 1.79),
                (-0.157, 1.72), (-0.147, 1.66), (-0.115, 1.612), (-0.05, 1.585)]
EYE_BIG = (0.058, 1.755, 0.04, 0.032, 14)
EYE_SMALL = (-0.055, 1.786, 0.027, 0.017, -12)


def mouth_y(x):
    # 笑顔に見えないよう、人物の左側（+x）ほど下がる歪んだ口にする
    return 1.668 - 4.0 * max(x, 0.0) ** 2 + 0.003 * math.sin(x * 90)


def head_front(v, back=False, detail=1.0):
    """袋の頭。頭はロープの位置を軸にして横へ傾ける。"""
    # 正面・背面・拡大図で目や口の形がそろうよう、乱数を毎回同じ状態から始める
    random.seed(100)
    v.rotated((0.0, 1.575), -12)
    part(smooth_d(v.pts(HEAD_OUTLINE), tension=0.8), PAL["burlap"], "fabric")
    # 汚れ: 頭頂の黒ずみ、まだらな泥、首元へ向かう暗がり
    add(f'<path d="{smooth_d(v.pts(HEAD_OUTLINE), tension=0.8)}" fill="url(#headShade)"/>')
    for cx, cy, rx, ry in ((-0.07, 1.88, 0.05, 0.03), (0.09, 1.84, 0.035, 0.025), (-0.11, 1.70, 0.03, 0.04),
                           (0.12, 1.66, 0.025, 0.03)):
        blob(smooth_d(v.pts(jagged(cx, cy, rx, ry, 0, 11, 0.35))), PAL["burlap_dark"], 0.35)
    # 袋の角: 輪郭から突き出すと耳に見えるため、袋の上へ折り返した三角の布として描く
    for flap in ([(0.085, 1.925), (0.16, 1.9), (0.128, 1.852)], [(-0.075, 1.925), (-0.15, 1.888), (-0.125, 1.835)]):
        part(poly_d(v.pts(flap)), PAL["burlap"], "fabric", "shade", 1.8)
        line(poly_d(v.pts([flap[0], flap[2]]), False), PAL["burlap_dark"], 2.2, 0.9)
    # 首元から寄るしわ
    for x0, x1 in ((-0.04, -0.09), (-0.02, -0.05), (0.02, 0.06), (0.04, 0.1)):
        line(smooth_d(v.pts([(x0, 1.59), ((x0 + x1) / 2, 1.615), (x1, 1.64)]), False), PAL["burlap_dark"], 1.7, 0.8)
    if back:
        # 頭頂の縫い目: 袋の角から角へ渡る粗い縫い
        seam = [(-0.19, 1.82), (-0.13, 1.895), (-0.05, 1.92), (0.05, 1.925), (0.13, 1.905), (0.2, 1.89)]
        line(smooth_d(v.pts(seam), False), PAL["burlap_dark"], 2.2, 0.9)
        for i in range(11):
            t = i / 10
            x = -0.18 + 0.37 * t
            y = 1.83 + 0.1 * math.sin(t * math.pi) - 0.01
            line(poly_d(v.pts([(x - 0.008, y + 0.008), (x + 0.008, y - 0.008)]), False), PAL["thread"], 1.8)
        v.reset()
        return
    # 目の穴: 左右で大きさと高さが違う雑な切り口。縁は焦げ茶にほつれ、奥は真っ黒。
    for eye in (EYE_BIG, EYE_SMALL):
        ex, ey, rx, ry, tilt = eye
        outline = jagged(ex, ey, rx, ry, tilt)
        rim = [(ex + (x - ex) * 1.32, ey + (y - ey) * 1.38) for x, y in outline]
        blob(poly_d(v.pts(rim)), PAL["rim"], 0.9)
        part(poly_d(v.pts(outline)), PAL["void"], None, None, 1.6)
        for x, y in outline[::2]:
            dx, dy = x - ex, y - ey
            line(poly_d(v.pts([(ex + dx * 1.05, ey + dy * 1.05), (ex + dx * 1.35, ey + dy * 1.42)]), False),
                 "#2a1c12", 1.2, 0.8)
    # 大きい方の穴の奥にだけ、濡れた目がわずかに光る
    gx, gy = v.p(EYE_BIG[0] + 0.006, EYE_BIG[1] - 0.004)
    add(f'<ellipse cx="{gx:.1f}" cy="{gy:.1f}" rx="{4.5 * detail:.1f}" ry="{3.5 * detail:.1f}" fill="#2a0f0b"/>')
    add(f'<circle cx="{gx - 1.2 * detail:.1f}" cy="{gy - 1.2 * detail:.1f}" r="{1.3 * detail:.1f}" fill="#f4eee6"/>')
    # 目の下へ流れた黒い涙の跡
    line(smooth_d(v.pts([(0.05, 1.725), (0.048, 1.69), (0.052, 1.665)]), False), "#1e130c", 2.4, 0.6)
    # 口: 歪んだ裂け目を太い糸でバツ印に縫い合わせる。一部がほつれて垂れる。
    xs = [-0.066 + i * 0.012 for i in range(12)]
    slit = [(x, mouth_y(x) + 0.004 + random.uniform(-0.001, 0.002)) for x in xs]
    slit += [(x, mouth_y(x) - 0.005 + random.uniform(-0.002, 0.001)) for x in reversed(xs)]
    part(poly_d(v.pts(slit)), PAL["void"], None, None, 1.2)
    for x0 in (-0.058, -0.036, -0.016, 0.006, 0.027, 0.05):
        h = random.uniform(0.015, 0.024)
        s = random.uniform(0.008, 0.014)
        y0 = mouth_y(x0)
        for sign in (1, -1):
            line(poly_d(v.pts([(x0 - s * sign, y0 + h), (x0 + s * sign, y0 - h)]), False), PAL["thread"],
                 3.2 * detail)
    line(smooth_d(v.pts([(0.04, 1.648), (0.046, 1.62), (0.04, 1.6)]), False), PAL["thread"], 2.2 * detail)
    line(smooth_d(v.pts([(-0.04, 1.655), (-0.044, 1.635)]), False), PAL["thread"], 2.2 * detail)
    # 口から垂れて乾いた血
    for x, length, width in ((-0.028, 0.03, 0.004), (-0.004, 0.06, 0.0045), (0.022, 0.025, 0.0035),
                             (0.046, 0.045, 0.004)):
        drip(v, x, mouth_y(x) - 0.004, length, width)
    v.reset()


def figure_front(v, back=False):
    if back:
        apron_back(v)
    legs_front(v, back)
    boots_front(v)
    torso_front(v, back)
    # エプロンはシャツの上に重ねる（胸当てとポケットがシャツに隠れないように）
    if back:
        apron_tie_back(v)
    else:
        apron_front(v)
    for side in (1, -1):
        arm_front(v, side, back)
    left_hand_front(v)
    right_hand_front(v)
    skirt_front(v)
    rope_front(v, back)
    head_front(v, back)


# ================================================================ 右側面

def figure_side(v):
    """右側面: 人物は画面右を向き、猫背で頭が前へ突き出している。xは前方が+。"""
    far = "#000000"
    # 奥の脚と腕（暗く、少し後ろへずらす）
    leg = [(-0.09, 0.97), (-0.085, 0.80), (-0.06, 0.62), (-0.025, 0.54), (-0.035, 0.40), (-0.045, 0.24),
           (-0.04, 0.12), (0.04, 0.12), (0.05, 0.24), (0.06, 0.40), (0.085, 0.53), (0.08, 0.62), (0.10, 0.80),
           (0.11, 0.97)]
    boot = [(-0.055, 0.135), (0.045, 0.135), (0.075, 0.095), (0.19, 0.078), (0.245, 0.055), (0.258, 0.025),
            (0.25, 0.0), (-0.068, 0.0), (-0.072, 0.05)]
    for offset, shade in ((-0.045, "shadeDeep"), (0.0, "shade")):
        moved = [(x + offset, y) for x, y in leg]
        part(smooth_d(v.pts(moved), tension=0.6), PAL["pants"], "fabric", shade)
        moved_boot = [(x + offset, y) for x, y in boot]
        part(smooth_d(v.pts(moved_boot), tension=0.6), PAL["boot"], "leather", shade)
        part(poly_d(v.pts([(-0.068 + offset, 0.0), (0.25 + offset, 0.0), (0.255 + offset, 0.018),
                           (-0.07 + offset, 0.018)])), "#161210", None, None, 1.6)
        blob(smooth_d(v.pts([(-0.06 + offset, 0.02), (0.24 + offset, 0.02), (0.2 + offset, 0.07),
                             (0.05 + offset, 0.05)])), PAL["mud"], 0.65)
        line(smooth_d(v.pts([(0.0 + offset, 0.56), (0.05 + offset, 0.54), (0.08 + offset, 0.55)]), False), INK, 1.4, 0.5)
    far_sleeve = [(0.105, 1.445, 0.11), (0.085, 1.27, 0.10), (0.065, 1.10, 0.09), (0.10, 0.97, 0.084),
                  (0.135, 0.872, 0.08)]
    part(smooth_d(v.pts(limb(far_sleeve)), tension=0.6), "url(#plaid)", "fabric", "shadeDeep")
    far_hand = [(0.135, 0.87, 0.06), (0.15, 0.80, 0.056), (0.16, 0.72, 0.05), (0.168, 0.64, 0.024),
                (0.178, 0.58, 0.015), (0.19, 0.555, 0.007)]
    part(smooth_d(v.pts(limb(far_hand)), tension=0.6), PAL["glove"], "leather", "shadeDeep")

    # 腰と胴: 背中は丸く盛り上がり、胸から首が前へ倒れる
    pelvis = [(-0.10, 0.96), (-0.112, 1.05), (-0.10, 1.12), (0.10, 1.12), (0.112, 1.02), (0.11, 0.94)]
    part(smooth_d(v.pts(pelvis), tension=0.5), PAL["pants"], "fabric")
    torso = [(-0.10, 1.10), (-0.088, 1.22), (-0.055, 1.33), (-0.015, 1.42), (0.035, 1.478), (0.10, 1.515),
             (0.18, 1.53), (0.265, 1.52), (0.245, 1.46), (0.215, 1.38), (0.175, 1.28), (0.13, 1.18), (0.10, 1.10)]
    part(smooth_d(v.pts(torso), tension=0.7), "url(#plaid)", "fabric")
    blob(smooth_d(v.pts([(-0.06, 1.40), (0.02, 1.47), (0.04, 1.42), (-0.03, 1.36)])), "#ffffff", 0.08)

    # エプロン: 前に出た胸から垂れ、腰ひもで体へ寄せる
    front = [(0.222, 1.385), (0.178, 1.26), (0.138, 1.12), (0.128, 1.0), (0.142, 0.80), (0.156, 0.6), (0.166, 0.43)]
    back_edge = [(x - 0.016, y) for x, y in reversed(front)]
    part(smooth_d(v.pts(front + back_edge), tension=0.5), PAL["apron"], "leather")
    drip(v, 0.155, 1.0, 0.25, 0.006)
    tie = [(-0.105, 1.112), (0.135, 1.112), (0.135, 1.093), (-0.105, 1.093)]
    part(poly_d(v.pts(tie)), PAL["apron_dark"], None, None, 1.4)
    for loop in ([(-0.10, 1.103), (-0.135, 1.13), (-0.155, 1.115), (-0.13, 1.09)],
                 [(-0.10, 1.103), (-0.13, 1.06), (-0.12, 1.0), (-0.108, 1.07)]):
        part(smooth_d(v.pts(loop), tension=0.8), PAL["apron_dark"], None, None, 1.5)
    part(smooth_d(v.pts(limb([(0.222, 1.385, 0.012), (0.2, 1.46, 0.012), (0.17, 1.51, 0.012)])), tension=0.6),
         PAL["apron_dark"], None, None, 1.4)

    # 手前の腕と、包丁を握った拳
    glove = [(0.155, 0.875, 0.066), (0.172, 0.80, 0.06)]
    part(smooth_d(v.pts(limb(glove)), tension=0.6), PAL["glove"], "leather")
    sleeve = [(0.125, 1.448, 0.125), (0.105, 1.27, 0.108), (0.085, 1.10, 0.098), (0.12, 0.97, 0.09),
              (0.155, 0.872, 0.085)]
    part(smooth_d(v.pts(limb(sleeve)), tension=0.6), "url(#plaid)", "fabric")
    line(smooth_d(v.pts([(0.06, 1.12), (0.085, 1.10), (0.115, 1.115)]), False), INK, 1.4, 0.5)
    cuff = [(0.112, 0.895), (0.198, 0.885)] + ragged(0.2, 0.853, 0.114, 0.862, 8, 0.03)
    part(poly_d(v.pts(cuff)), "url(#plaid)", "fabric", "shade", 2.0)
    part(poly_d(v.pts([(0.168, 0.86), (0.193, 0.86), (0.193, 0.775), (0.168, 0.775)])), PAL["handle"], "leather",
         "shade", 2.0)
    for y in (0.84, 0.81):
        cx, cy = v.p(0.18, y)
        add(f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="3.2" fill="#a59b8c" stroke="{INK}" stroke-width="1"/>')
    blade = [(0.162, 0.688), (0.30, 0.688), (0.305, 0.57), (0.285, 0.556), (0.306, 0.54), (0.311, 0.43),
             (0.29, 0.415), (0.308, 0.40), (0.302, 0.336), (0.19, 0.326), (0.162, 0.36)]
    part(poly_d(v.pts(blade)), "url(#steelGrad)", "metal", None, 2.2)
    for pts, color, op in (([(0.18, 0.67), (0.25, 0.675), (0.24, 0.6), (0.2, 0.62)], PAL["rust"], 0.6),
                           ([(0.22, 0.52), (0.29, 0.51), (0.3, 0.42), (0.27, 0.36), (0.24, 0.4), (0.21, 0.46)],
                            PAL["blood"], 0.85),
                           ([(0.175, 0.42), (0.21, 0.4), (0.2, 0.35), (0.175, 0.37)], PAL["rust"], 0.5)):
        blob(smooth_d(v.pts(pts)), color, op)
    line(poly_d(v.pts([(0.298, 0.68), (0.303, 0.34)]), False), "#d8d3cb", 1.4, 0.6)
    for x, top, length, width in ((0.27, 0.42, 0.07, 0.006), (0.255, 0.38, 0.05, 0.005)):
        drip(v, x, top, length, width)
    fist = [(0.155, 0.792), (0.205, 0.792), (0.218, 0.752), (0.212, 0.70), (0.192, 0.684), (0.16, 0.688),
            (0.148, 0.73)]
    part(smooth_d(v.pts(fist), tension=0.7), PAL["glove"], "leather")
    for k in range(3):
        y = 0.77 - k * 0.026
        line(smooth_d(v.pts([(0.2, y), (0.212, y - 0.012), (0.2, y - 0.022)]), False), "#4a3f3a", 1.3, 0.9)

    # 袋の裾・ロープ・頭（頭はロープを軸にうつむかせる）
    skirt = [(0.335, 1.582), (0.385, 1.545), (0.42, 1.50), (0.44, 1.468)]
    skirt += ragged(0.44, 1.462, 0.09, 1.47, 16, 0.033)
    skirt += [(0.115, 1.515), (0.17, 1.55), (0.215, 1.582)]
    part(poly_d(v.pts(skirt)), PAL["burlap"], "fabric")
    for x0, x1 in ((0.24, 0.16), (0.27, 0.25), (0.30, 0.36), (0.32, 0.42)):
        line(smooth_d(v.pts([(x0, 1.565), ((x0 + x1) / 2, 1.52), (x1, 1.475)]), False), PAL["burlap_dark"], 1.8, 0.8)
    band = [(0.212, 1.59), (0.275, 1.586), (0.338, 1.59), (0.336, 1.556), (0.275, 1.552), (0.214, 1.556)]
    part(smooth_d(v.pts(band), tension=0.6), PAL["rope"], "fabric", "shade", 2.2)
    for i in range(7):
        x = 0.22 + i * 0.016
        line(poly_d(v.pts([(x, 1.586), (x + 0.008, 1.556)]), False), PAL["rope_dark"], 1.6, 0.9)
    for chain in ([(0.345, 1.562, 0.02), (0.36, 1.48, 0.017), (0.368, 1.395, 0.015)],
                  [(0.34, 1.56, 0.018), (0.335, 1.49, 0.016), (0.33, 1.44, 0.013)]):
        part(smooth_d(v.pts(limb(chain)), tension=0.6), PAL["rope"], "fabric", "shade", 1.8)
    part(smooth_d(v.pts(jagged(0.345, 1.568, 0.02, 0.02, 0, 9, 0.12))), PAL["rope"], "fabric", "shade", 2.0)

    v.rotated((0.275, 1.575), -10)
    head = [(0.33, 1.585), (0.385, 1.618), (0.413, 1.68), (0.42, 1.74), (0.412, 1.81), (0.382, 1.868),
            (0.332, 1.91), (0.27, 1.93), (0.205, 1.92), (0.165, 1.88), (0.14, 1.82), (0.13, 1.75), (0.14, 1.68),
            (0.17, 1.625), (0.22, 1.585)]
    part(smooth_d(v.pts(head), tension=0.8), PAL["burlap"], "fabric")
    add(f'<path d="{smooth_d(v.pts(head), tension=0.8)}" fill="url(#headShadeSide)"/>')
    # 頭頂で折り返した角（横から見ると頭の上に小さく重なる）
    part(poly_d(v.pts([(0.22, 1.925), (0.30, 1.928), (0.25, 1.885)])), PAL["burlap"], "fabric", "shade", 1.8)
    for cx, cy, rx, ry in ((0.2, 1.86, 0.03, 0.03), (0.33, 1.88, 0.04, 0.02), (0.18, 1.7, 0.025, 0.04)):
        blob(smooth_d(v.pts(jagged(cx, cy, rx, ry, 0, 11, 0.35))), PAL["burlap_dark"], 0.35)
    for x0, x1 in ((0.24, 0.2), (0.27, 0.27), (0.3, 0.34)):
        line(smooth_d(v.pts([(x0, 1.59), ((x0 + x1) / 2, 1.615), (x1, 1.64)]), False), PAL["burlap_dark"], 1.7, 0.8)
    # 横から見た顔: 小さい方の目の穴の切り口と、口の縫い目が前の縁に見える
    eye = jagged(0.405, 1.787, 0.01, 0.016, 0, 9, 0.2)
    blob(poly_d(v.pts([(0.405 + (x - 0.405) * 1.4, 1.787 + (y - 1.787) * 1.4) for x, y in eye])), PAL["rim"], 0.9)
    part(poly_d(v.pts(eye)), PAL["void"], None, None, 1.4)
    for y in (1.676, 1.664, 1.652):
        line(poly_d(v.pts([(0.398, y + 0.008), (0.418, y - 0.008)]), False), PAL["thread"], 3.0)
        line(poly_d(v.pts([(0.398, y - 0.008), (0.418, y + 0.008)]), False), PAL["thread"], 3.0)
    drip(v, 0.41, 1.648, 0.05, 0.006)
    v.reset()


# ================================================================ 注釈・台紙

def text_block(x, y, lines, size=21, color="#1d1714", weight_first=True, anchor="start"):
    tspans = []
    for i, body in enumerate(lines):
        weight = "700" if (i == 0 and weight_first) else "400"
        fill = color if i == 0 else "#3d3530"
        tspans.append(f'<tspan x="{x}" dy="{0 if i == 0 else size * 1.35:.1f}" font-weight="{weight}" '
                      f'fill="{fill}">{body}</tspan>')
    add(f'<text x="{x}" y="{y}" font-size="{size}" font-family="{FONT}" text-anchor="{anchor}">{"".join(tspans)}</text>')


def text_width(body, size):
    """表示幅の目安。全角は文字の大きさ、半角はその半分強として数える。"""
    return sum(size if ord(c) > 255 else size * 0.56 for c in body)


def callout(number, x, y, lines, anchor_pt, align="left"):
    """番号付きの注釈。指し示す位置が文字の右にある場合は、説明文を横切らないよう文末から線を引く。"""
    tx = x + 34
    text_block(tx, y, lines)
    ax, ay = anchor_pt
    if ax > tx:
        sx, sy = tx + max(text_width(body, 21) for body in lines) + 10, y - 7
    else:
        sx, sy = x - 14, y - 7
    add(f'<path d="M {sx:.1f} {sy:.1f} L {ax:.1f} {ay:.1f}" stroke="#8b2a1c" stroke-width="1.6" fill="none"/>')
    add(f'<circle cx="{ax:.1f}" cy="{ay:.1f}" r="4.5" fill="#8b2a1c"/>')
    add(f'<circle cx="{x:.1f}" cy="{y - 7:.1f}" r="14" fill="#8b2a1c"/>')
    add(f'<text x="{x:.1f}" y="{y - 1:.1f}" font-size="17" font-weight="700" fill="#f3ece2" text-anchor="middle" '
        f'font-family="{FONT}">{number}</text>')


DEFS = f"""
<defs>
  <pattern id="plaid" width="26" height="26" patternUnits="userSpaceOnUse">
    <rect width="26" height="26" fill="{PAL['shirt']}"/>
    <rect x="0" width="10" height="26" fill="#2c0b09" fill-opacity="0.75"/>
    <rect y="0" width="26" height="10" fill="#2c0b09" fill-opacity="0.75"/>
    <rect x="0" y="0" width="10" height="10" fill="#120505" fill-opacity="0.8"/>
    <rect x="16" width="2" height="26" fill="#8d3a2c" fill-opacity="0.55"/>
    <rect y="16" width="26" height="2" fill="#8d3a2c" fill-opacity="0.55"/>
  </pattern>
  <linearGradient id="shade" x1="0" y1="0" x2="1" y2="0.25">
    <stop offset="0" stop-color="#fff" stop-opacity="0.10"/>
    <stop offset="0.45" stop-color="#000" stop-opacity="0"/>
    <stop offset="1" stop-color="#000" stop-opacity="0.45"/>
  </linearGradient>
  <linearGradient id="shadeDeep" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#000" stop-opacity="0.45"/>
    <stop offset="1" stop-color="#000" stop-opacity="0.65"/>
  </linearGradient>
  <radialGradient id="headShade" cx="0.38" cy="0.35" r="0.75">
    <stop offset="0" stop-color="#fff" stop-opacity="0.12"/>
    <stop offset="0.55" stop-color="#000" stop-opacity="0"/>
    <stop offset="1" stop-color="#000" stop-opacity="0.5"/>
  </radialGradient>
  <radialGradient id="headShadeSide" cx="0.65" cy="0.35" r="0.8">
    <stop offset="0" stop-color="#fff" stop-opacity="0.12"/>
    <stop offset="0.55" stop-color="#000" stop-opacity="0"/>
    <stop offset="1" stop-color="#000" stop-opacity="0.5"/>
  </radialGradient>
  <linearGradient id="bloodGrad" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="{PAL['blood']}"/>
    <stop offset="1" stop-color="{PAL['blood_dry']}"/>
  </linearGradient>
  <linearGradient id="steelGrad" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#a6a29a"/>
    <stop offset="0.5" stop-color="{PAL['steel']}"/>
    <stop offset="1" stop-color="{PAL['steel_dark']}"/>
  </linearGradient>
  <filter id="fabric" x="-5%" y="-5%" width="110%" height="110%">
    <feTurbulence type="fractalNoise" baseFrequency="0.55" numOctaves="3" seed="7" result="noise"/>
    <feColorMatrix in="noise" type="matrix" values="0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0 0 0 0 1"
      result="mono"/>
    <feComposite in="SourceGraphic" in2="mono" operator="arithmetic" k1="1.1" k2="0.42" k3="0" k4="0" result="tex"/>
    <feComposite in="tex" in2="SourceAlpha" operator="in"/>
  </filter>
  <filter id="leather" x="-5%" y="-5%" width="110%" height="110%">
    <feTurbulence type="fractalNoise" baseFrequency="0.035" numOctaves="4" seed="3" result="noise"/>
    <feColorMatrix in="noise" type="matrix" values="0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0 0 0 0 1"
      result="mono"/>
    <feComposite in="SourceGraphic" in2="mono" operator="arithmetic" k1="0.9" k2="0.6" k3="0" k4="0" result="tex"/>
    <feComposite in="tex" in2="SourceAlpha" operator="in"/>
  </filter>
  <filter id="metal" x="-5%" y="-5%" width="110%" height="110%">
    <feTurbulence type="fractalNoise" baseFrequency="0.08" numOctaves="3" seed="9" result="noise"/>
    <feColorMatrix in="noise" type="matrix" values="0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0 0 0 0 1"
      result="mono"/>
    <feComposite in="SourceGraphic" in2="mono" operator="arithmetic" k1="0.7" k2="0.7" k3="0" k4="0" result="tex"/>
    <feComposite in="tex" in2="SourceAlpha" operator="in"/>
  </filter>
  <filter id="paper">
    <feTurbulence type="fractalNoise" baseFrequency="0.9" numOctaves="2" seed="1"/>
    <feColorMatrix type="matrix" values="0 0 0 0 0.55 0 0 0 0 0.5 0 0 0 0 0.42 0 0 0 0.06 0"/>
  </filter>
  <clipPath id="insetClip"><rect x="2450" y="168" width="510" height="560" rx="6"/></clipPath>
</defs>
"""


def build():
    add(f'<rect width="{W}" height="{H}" fill="#e8e1d4"/>')
    add(f'<rect width="{W}" height="{H}" filter="url(#paper)"/>')
    add(f'<text x="44" y="78" font-size="40" font-weight="700" fill="#1d1714" font-family="{FONT}">'
        f'敵キャラクター設定画　袋頭（SACK HEAD）</text>')
    add(f'<text x="46" y="118" font-size="21" fill="#4a403a" font-family="{FONT}">正面・右側面・背面の3面図。'
        f'無料素材BagManの「袋の頭・首のロープ・ネルシャツ・刃物」を引き継ぎ、細部と不気味さを足したデザイン。</text>')

    # 高さの目盛りと、3面で高さをそろえる部位の目安線
    for h in (0.0, 0.5, 1.0, 1.5, 2.0):
        y = GROUND - h * S
        add(f'<line x1="470" y1="{y:.1f}" x2="2080" y2="{y:.1f}" stroke="#9c9285" stroke-width="{2 if h == 0 else 1}"/>')
        add(f'<text x="476" y="{y - 6:.1f}" font-size="17" fill="#6f665c" font-family="{FONT}">{h:.1f} m</text>')
    for h, name in ((1.44, "肩"), (1.10, "肘・腰ひも"), (0.80, "手首"), (0.53, "膝・指先")):
        y = GROUND - h * S
        add(f'<line x1="540" y1="{y:.1f}" x2="2080" y2="{y:.1f}" stroke="#b19d86" stroke-width="1" stroke-dasharray="6 6"/>')
        add(f'<text x="2076" y="{y - 5:.1f}" font-size="15" fill="#8a7b6a" text-anchor="end" font-family="{FONT}">{name}</text>')

    front = View(770)
    side = View(1250)
    back = View(1860, mirror=-1.0)
    figure_front(front)
    figure_side(side)
    figure_front(back, back=True)
    for label, x in (("正面 FRONT", 770), ("右側面 SIDE (R)", 1340), ("背面 BACK", 1860)):
        add(f'<text x="{x}" y="1352" font-size="26" font-weight="700" fill="#1d1714" text-anchor="middle" '
            f'font-family="{FONT}">{label}</text>')

    # 正面の注釈（左側）
    front.rotated((0.0, 1.575), -12)
    head_pt = front.p(0.17, 1.885)
    eye_pt = front.p(EYE_BIG[0], EYE_BIG[1])
    mouth_pt = front.p(0.0, mouth_y(0.0))
    front.reset()
    callout(1, 60, 236, ["麻袋の頭", "角は片方が横に折れ、片方が垂れる", "（立てると耳に見えるため）"], head_pt)
    callout(2, 60, 346, ["目の穴", "左右で大きさと高さが違う雑な切り口", "奥は真っ黒。大きい穴の奥に濡れた目"], eye_pt)
    callout(3, 60, 466, ["縫い合わされた口", "歪んだ裂け目を太い糸でバツ印に縫う", "糸がほつれて垂れる・乾いた血"], mouth_pt)
    callout(4, 60, 586, ["首元のロープ", "きつく縛り、前で結んで端を垂らす"], front.p(0.03, 1.48))
    callout(5, 60, 680, ["色あせた暗い赤のネルシャツ", "破れた袖口・血と汗のしみ"], front.p(-0.24, 1.2))
    callout(6, 60, 790, ["革の肉屋エプロン", "縦に垂れた血の筋・胸ポケット"], front.p(-0.08, 0.95))
    callout(7, 60, 900, ["長い腕と指", "指先が膝の高さまで届く・黒い革手袋"], front.p(0.28, 0.60))
    callout(8, 60, 1020, ["錆びた肉切り包丁", "刃こぼれと血・鋲付きの柄尻"], front.p(-0.275, 0.45))
    callout(9, 60, 1140, ["くすんだ深緑の作業ズボン", "泥の付いた紐ブーツ"], front.p(-0.12, 0.25))

    # 側面: 人物の近くに番号だけ置き、説明は下に並べる（側面図と背面図の間に文字を置く幅がないため）
    side.rotated((0.275, 1.575), -10)
    marks = [(10, side.p(0.36, 1.95)), (11, side.p(-0.06, 1.47))]
    side.reset()
    marks += [(12, side.p(0.36, 0.86)), (13, side.p(0.35, 0.52))]
    for number, (x, y) in marks:
        add(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="14" fill="#8b2a1c"/>')
        add(f'<text x="{x:.1f}" y="{y + 6:.1f}" font-size="17" font-weight="700" fill="#f3ece2" text-anchor="middle" '
            f'font-family="{FONT}">{number}</text>')
    for i, body in enumerate(("⑩ 頭が胴より大きく前へ突き出し、うつむいて首をかしげる",
                              "⑪ 背中は丸く盛り上がる（猫背）",
                              "⑫ 腕は体の前へ力なく垂らす",
                              "⑬ 包丁は刃を前へ向けて下げて持つ")):
        add(f'<text x="1040" y="{1392 + i * 28}" font-size="19" fill="#3d3530" font-family="{FONT}">{body}</text>')

    # 背面の注釈（右側）
    back.rotated((0.0, 1.575), -12)
    seam_pt = back.p(0.0, 1.925)
    back.reset()
    callout(14, 2110, 300, ["頭頂の縫い目", "袋の角から角へ粗く縫う"], seam_pt)
    callout(15, 2110, 520, ["丸い背中", "肩甲骨が浮くほどの猫背"], back.p(0.0, 1.36))
    callout(16, 2110, 700, ["エプロンの腰ひも", "背中で蝶結び"], back.p(0.0, 1.10))
    callout(17, 2110, 860, ["作業ズボンの尻ポケット"], back.p(0.1, 1.0))

    # 右の列: 顔の拡大
    add('<rect x="2450" y="168" width="510" height="560" rx="6" fill="#d9d0c1" stroke="#9c9285"/>')
    add('<g clip-path="url(#insetClip)">')
    inset = View(2705, ground=470 + 1.75 * 1280, scale=1280)
    torso_front(inset)
    skirt_front(inset)
    rope_front(inset)
    head_front(inset, detail=2.2)
    add('</g>')
    text_block(2460, 158, ["顔の拡大"], size=22)
    text_block(2460, 762, ["目は「何もない穴」に見せる。奥の濡れた目は",
                           "近づいたときに気付く程度の小ささにする。"], size=18, weight_first=False)

    # 配色
    text_block(2460, 860, ["配色"], size=22)
    swatches = (("麻袋", PAL["burlap"]), ("ロープ", PAL["rope"]), ("ネルシャツ", PAL["shirt"]),
                ("エプロン（革）", PAL["apron"]), ("作業ズボン", PAL["pants"]), ("手袋・ブーツ", PAL["glove"]),
                ("血（濡れ）", PAL["blood"]), ("血（乾き）", PAL["blood_dry"]), ("包丁（鋼）", PAL["steel"]),
                ("錆", PAL["rust"]))
    for i, (name, color) in enumerate(swatches):
        x = 2460 + (i % 2) * 255
        y = 885 + (i // 2) * 58
        add(f'<rect x="{x}" y="{y}" width="46" height="40" rx="4" fill="{color}" stroke="#4a403a"/>')
        add(f'<text x="{x + 58}" y="{y + 18}" font-size="17" fill="#1d1714" font-family="{FONT}">{name}</text>')
        add(f'<text x="{x + 58}" y="{y + 37}" font-size="14" fill="#6f665c" font-family="{FONT}">{color}</text>')

    text_block(2460, 1200, ["寸法の目安"], size=22)
    text_block(2460, 1232, ["全高 約1.95m（BagManより高い）", "肩幅 約0.40m・腰は細い",
                            "指先は膝の高さ（約0.55m）まで届く", "頭の中心は腰より約0.28m前"], size=17,
               weight_first=False)

    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
            + DEFS + "\n".join(out) + "</svg>")


OUT.write_text(build(), encoding="utf-8")
print("SAVED", OUT)
