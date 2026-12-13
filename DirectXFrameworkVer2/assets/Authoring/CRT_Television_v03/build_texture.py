from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import random
import math

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
rng = random.Random(200105)
image = Image.new("RGB", (1024, 1024))
pixels = image.load()
for y in range(1024):
    for x in range(1024):
        grain = rng.uniform(-5, 5)
        stain = math.sin(x*.021+y*.012)*math.sin(y*.033)*9
        if x < 512 and y < 512:
            # 日焼けした銀灰色の樹脂に、隅の黒ずみと手垢を焼き込む。
            edge = max(0, 1-min(x, y, 511-x, 511-y)/42)*20
            base = (102+stain-edge, 99+stain-edge, 87+stain-edge)
        elif x >= 512 and y < 512:
            sx, sy = (x-768)/256, (y-256)/256
            vignette = min(1, sx*sx+sy*sy)*13
            scan = -3 if y % 3 == 0 else 0
            base = (23-vignette+scan, 34-vignette+scan, 35-vignette+scan)
        elif x < 512:
            base = (34+stain*.4, 36+stain*.4, 35+stain*.4)
        else:
            base = (83+stain, 86+stain, 80+stain)
        pixels[x, y] = tuple(max(0, min(255, int(v+grain))) for v in base)
draw = ImageDraw.Draw(image, "RGBA")

# 擦れは方向と長さをばらし、木目に見えない樹脂の傷にする。
for _ in range(210):
    x, y = rng.randrange(20, 490), rng.randrange(20, 490)
    draw.line((x,y,min(498,x+rng.randrange(2,23)), min(498,y+rng.randrange(-4,6))),
              fill=rng.choice([(177,175,154,90),(33,34,28,75)]), width=1)
for _ in range(95):
    x,y = rng.randrange(15,495),rng.randrange(15,495)
    r = rng.randrange(3,22)
    draw.ellipse((x-r,y-r,x+r,y+r), fill=(42,40,24,rng.randrange(5,24)))
for _ in range(38):
    x = rng.randrange(20,492)
    y = rng.randrange(70,475)
    draw.line((x,y,x+rng.randrange(-3,4),min(496,y+rng.randrange(15,75))),
              fill=(31,29,20,40), width=rng.choice([1,2,3]))

# ガラスは小さな汚れ、薄いひび、かすれた信号表示で不穏さを出す。
for _ in range(220):
    x,y = rng.randrange(530,1000),rng.randrange(22,490)
    r = rng.choice([1,1,2,3])
    draw.ellipse((x-r,y-r,x+r,y+r),fill=(132,142,125,rng.randrange(8,42)))
draw.line([(938,51),(908,117),(923,159),(878,206),(867,246)],
          fill=(101,122,121,80),width=1)
draw.line([(908,117),(866,139),(849,177)],fill=(92,114,108,52),width=1)
font = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 20)
small = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 13)
draw.text((555,51),"AV 1",font=font,fill=(118,145,125,100))
draw.text((681,246),"NO SIGNAL",font=font,fill=(104,133,127,65))

# 左右のスピーカーは細かな穿孔を画像で表し、頂点数を抑える。
draw.rectangle((530,530,750,750),fill=(45,48,46,255))
for y in range(536,748,7):
    for x in range(536,748,7):
        draw.ellipse((x,y,x+3,y+3),fill=(12,15,14,230))
for _ in range(65):
    x,y = rng.randrange(534,745),rng.randrange(534,745)
    draw.ellipse((x,y,x+3,y+3), fill=(118,110,89,50))

draw.rectangle((770,530,850,610),fill=(41,44,43,255))
draw.line((786,567,834,567),fill=(160,163,149,170),width=3)
draw.rectangle((870,530,940,610),fill=(22,28,25,255))
draw.ellipse((888,557,921,590),fill=(115,29,21,255))
draw.ellipse((895,562,902,569),fill=(183,63,36,225))
draw.rectangle((530,780,1003,840),fill=(70,73,68,255))
draw.text((551,798),"POWER    VOL - / +    CH - / +    INPUT",
          font=small,fill=(164,162,143,210))
draw.rectangle((530,865,1003,993),fill=(28,31,30,255))
for y in range(874,990,12):
    draw.line((542,y,991,y),fill=(8,12,11,255),width=5)
    draw.line((542,y+4,991,y+4),fill=(67,68,59,160),width=1)
image.save(OUT / "crt_television_albedo_v03.png")

# 画面素材を独立させる。消灯時は文字を消し、点灯見本は静止した砂嵐にする。
off = Image.new("RGB", (512, 512))
on = Image.new("RGB", (512, 512))
off_pixels, on_pixels = off.load(), on.load()
for y in range(512):
    for x in range(512):
        vignette = min(1.0, ((x-256)/256)**2+((y-256)/256)**2)
        grime = math.sin(x*.047+y*.022)*math.sin(y*.063)*2
        off_pixels[x,y] = tuple(max(0,int(v+grime-vignette*4)) for v in (14,19,18))
        signal = rng.uniform(42,173)*(1-vignette*.45)
        if y % 3 == 0:
            signal *= .73
        value = int(signal)
        on_pixels[x,y] = (value, value, int(value*.96))
off.save(OUT / "tv_screen_off_v03.png")
on.save(OUT / "tv_screen_on_v03.png")
