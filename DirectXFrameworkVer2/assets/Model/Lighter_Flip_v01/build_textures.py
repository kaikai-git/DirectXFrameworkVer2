from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import random, math

OUT = Path(__file__).resolve().parent
rng = random.Random(1701)
image = Image.new('RGB', (1024, 1024), (25, 24, 22))
pixels = image.load()
for y in range(1024):
    for x in range(1024):
        n = rng.uniform(-5, 5)
        if y < 512:
            lx, ly = x % 512, y
            edge = min(lx, 511-lx, ly, 511-ly)
            wear = edge < 11 + 4*math.sin(x*.16) + 3*math.sin(y*.21)
            base = (148, 139, 118) if wear else (91, 31, 28)
        elif x < 512:
            n += 7*math.sin(y*1.1) + 4*math.sin(x*.015)
            base = (153, 149, 136)
        elif x < 768:
            n += 9*math.sin(x*.6)
            base = (56, 53, 46)
        elif y >= 768:
            n += 20*math.sin(x*.8)
            base = (137, 113, 72)
        else:
            base = (83, 29, 26)
        pixels[x,y] = tuple(max(0,min(255,int(v+n))) for v in base)
d = ImageDraw.Draw(image)
for i in range(230):
    x, y = rng.randrange(28,994), rng.randrange(28,994)
    color = (159,149,126) if y < 512 else (103,100,91)
    d.line((x,y,min(998,x+rng.randint(2,35)),y+rng.randint(-2,2)), fill=color, width=1)
fontpath = Path('C:/Windows/Fonts/arialbd.ttf')
font = ImageFont.truetype(str(fontpath), 38)
small = ImageFont.truetype(str(fontpath), 22)
d.rounded_rectangle((77,72,435,438),radius=8,outline=(194,178,137),width=3)
d.polygon([(259,103),(228,147),(240,165),(215,194),(217,224),(242,248),(273,248),(297,224),(295,195),(270,161),(274,195),(258,211),(247,192),(254,164)],fill=(205,183,136))
d.text((256,275),'FIELD',font=font,anchor='mm',fill=(210,194,159))
d.text((256,322),'LIGHTER',font=small,anchor='mm',fill=(191,175,139))
d.line((162,353,350,353),fill=(171,151,113),width=2)
d.text((256,386),'No. 07',font=small,anchor='mm',fill=(185,169,135))
d.text((768,390),'REFILLABLE',font=small,anchor='mm',fill=(170,150,116))
d.text((768,422),'KEEP DRY',font=small,anchor='mm',fill=(155,136,105))
image.save(OUT/'lighter_albedo_v01.png')
print(OUT/'lighter_albedo_v01.png')
