from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math
import random

OUT = Path(__file__).resolve().parent
SIZE = 1024
rng = random.Random(19840713)
image = Image.new("RGB", (SIZE, SIZE))
pixels = image.load()


def clamp(value):
    return max(0, min(255, int(value)))


for y in range(SIZE):
    for x in range(SIZE):
        grit = rng.uniform(-8, 8)
        if x < 512 and y < 512:
            # 日焼けした木目の樹脂筐体。下端ほど埃と湿気で暗くする。
            grain = 7 * math.sin(x * .23 + 3 * math.sin(y * .018)) + 4 * math.sin(x * .71)
            stain = 11 * math.sin(x * .017 + y * .009) * math.sin(y * .024)
            edge = 11 if min(x, 511 - x, y, 511 - y) < 18 else 0
            base = (91 + grain + stain - edge, 72 + grain * .7 + stain * .8 - edge,
                    52 + grain * .5 + stain * .7 - edge)
        elif x >= 512 and y < 512:
            # 消えかけた映像と走査線が残る、緑がかったブラウン管のガラス。
            sx = (x - 768) / 255
            sy = (y - 256) / 255
            vignette = 20 * min(1, sx * sx + sy * sy)
            scan = -5 if y % 3 == 0 else 0
            ghost = 10 * math.exp(-((sx + .16) ** 2 / .22 + (sy - .12) ** 2 / .08))
            base = (38 - vignette + scan + ghost,
                    53 - vignette + scan + ghost * 1.1,
                    46 - vignette + scan + ghost * .8)
        elif x < 512:
            # 焦げ茶のベゼルと脚の剥げた塗装。
            mottling = 8 * math.sin(x * .035) * math.sin(y * .026)
            base = (39 + mottling, 36 + mottling * .8, 30 + mottling * .6)
        else:
            # 操作盤の黄ばみと手垢。
            grease = 12 * math.sin(x * .019) * math.sin(y * .024)
            base = (132 + grease, 120 + grease * .8, 92 + grease * .55)
        pixels[x, y] = tuple(clamp(channel + grit) for channel in base)

draw = ImageDraw.Draw(image, "RGBA")

# 木目の擦れ、塗装の欠け、雨筋。
for _ in range(440):
    x, y = rng.randrange(12, 501), rng.randrange(10, 501)
    length = rng.randrange(3, 80)
    tint = rng.choice([(179, 156, 111, 90), (22, 22, 20, 100), (45, 33, 27, 110)])
    draw.line((x, y, min(506, x + rng.randrange(-2, 3)), min(506, y + length)),
              fill=tint, width=rng.choice((1, 1, 2)))
for _ in range(105):
    x, y = rng.randrange(20, 490), rng.randrange(20, 490)
    r = rng.randrange(2, 13)
    draw.ellipse((x-r, y-r, x+r, y+r), fill=(14, 15, 13, rng.randrange(12, 46)))

# 画面の汚れ、縦に垂れた跡、欠けたガラスのひび。
for _ in range(290):
    x, y = rng.randrange(520, 1010), rng.randrange(12, 500)
    r = rng.randrange(1, 4)
    draw.ellipse((x-r, y-r, x+r, y+r), fill=(164, 161, 133, rng.randrange(18, 95)))
for _ in range(28):
    x, y = rng.randrange(525, 1000), rng.randrange(28, 320)
    draw.line((x, y, x+rng.randrange(-5, 6), min(494, y+rng.randrange(15, 120))),
              fill=(12, 15, 12, rng.randrange(24, 75)), width=rng.choice((1, 2, 3)))
draw.line([(884, 76), (846, 132), (862, 183), (825, 226), (791, 257),
           (813, 312), (775, 344)], fill=(9, 13, 11, 165), width=3, joint="curve")
draw.line([(884, 76), (846, 132), (862, 183), (825, 226), (791, 257),
           (813, 312), (775, 344)], fill=(145, 158, 137, 83), width=1, joint="curve")
draw.line([(825, 226), (894, 244), (915, 271)], fill=(146, 155, 137, 65), width=1)
draw.line([(791, 257), (740, 288), (714, 285)], fill=(145, 155, 131, 57), width=1)

for _ in range(210):
    x, y = rng.randrange(8, 504), rng.randrange(520, 1013)
    draw.line((x, y, x+rng.randrange(1, 8), y+rng.randrange(-1, 2)),
              fill=rng.choice([(159, 120, 71, 86), (3, 5, 5, 95)]), width=1)
for _ in range(95):
    x, y = rng.randrange(530, 1008), rng.randrange(530, 1008)
    r = rng.randrange(3, 23)
    draw.ellipse((x-r, y-r, x+r, y+r), fill=(48, 41, 26, rng.randrange(10, 40)))

try:
    font = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 25)
    small = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 16)
except OSError:
    font = ImageFont.load_default()
    small = ImageFont.load_default()

draw.text((658, 213), "NO SIGNAL", font=font, fill=(143, 160, 133, 64))
draw.text((660, 215), "NO SIGNAL", font=font, fill=(198, 207, 167, 36))
draw.text((546, 548), "VHF  /  13", font=font, fill=(50, 43, 30, 155))
draw.text((558, 623), "TUNING", font=small, fill=(43, 35, 27, 140))
draw.text((558, 753), "VOLUME", font=small, fill=(43, 35, 27, 140))
draw.text((558, 919), "POWER", font=small, fill=(43, 35, 27, 145))

# 各ダイヤルに古い金属の目盛りを入れる。
for cy in (642, 774):
    cx = 773
    for n in range(13):
        angle = math.radians(-145 + n * 23)
        p0 = (cx + 66*math.cos(angle), cy + 66*math.sin(angle))
        p1 = (cx + 76*math.cos(angle), cy + 76*math.sin(angle))
        draw.line((*p0, *p1), fill=(33, 29, 22, 175), width=3)
    draw.ellipse((cx-50, cy-50, cx+50, cy+50), outline=(39, 29, 20, 128), width=4)
    draw.ellipse((cx-36, cy-36, cx+36, cy+36), fill=(39, 37, 31, 165),
                 outline=(190, 156, 96, 110), width=3)

for y in range(870, 962, 17):
    draw.rounded_rectangle((573, y, 956, y+7), radius=2, fill=(24, 24, 21, 176))
    draw.line((580, y+1, 946, y+1), fill=(166, 151, 111, 60), width=1)

# 消灯した電源ランプにも赤い樹脂を残し、操作部の向きが一目で分かるようにする。
draw.ellipse((415, 877, 471, 933), fill=(78, 23, 17, 255),
             outline=(22, 17, 15, 255), width=4)
draw.ellipse((425, 885, 457, 917), fill=(157, 41, 27, 255))
draw.ellipse((430, 889, 440, 899), fill=(221, 114, 81, 225))

path = OUT / "crt_television_albedo_v01.png"
image.save(path)
print(path)
