from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import random, math

AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
rng=random.Random(840)
size=1024
image=Image.new('RGB',(size,size))
pixels=image.load()
for y in range(size):
    for x in range(size):
        noise=rng.uniform(-7,7)
        if x<512:
            edge=min(x%64,63-x%64)
            chipped=edge<2.2+1.4*math.sin(y*.13)+1.8*math.sin(y*.043+x)
            base=(121,119,106) if chipped else (114,34,29)
            noise+=4*math.sin(y*.1)*math.sin(x*.08)
        else:
            grain=5*math.sin(x*1.7)+3*math.sin(y*.03)
            base=(119+grain,120+grain,109+grain)
        pixels[x,y]=tuple(max(0,min(255,int(v+noise))) for v in base)
d=ImageDraw.Draw(image)
for i in range(430):
    x=rng.randrange(10,1010);y=rng.randrange(10,1010)
    red=x<512
    color=rng.choice([(138,131,109),(53,44,34),(73,39,27)]) if red else rng.choice([(164,158,138),(61,57,45),(99,73,43)])
    d.line((x,y,x+rng.randint(-2,3),min(1016,y+rng.randint(3,70))),fill=color,width=rng.choice([1,1,1,2]))
for i in range(180):
    x=rng.randrange(16,500);y=rng.randrange(10,1010)
    r=rng.randrange(1,5)
    d.polygon([(x-r,y),(x,y-r*2),(x+r,y-r),(x+r//2,y+r*3)],fill=(103,93,72))
font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',18)
label=Image.new('RGBA',(175,30),(0,0,0,0))
ImageDraw.Draw(label).text((5,5),'FORGED  /  600',font=font,fill=(184,174,136,255))
label=label.rotate(90,expand=True)
image.paste(label,(228,560),label)
image.save(OUT/'crowbar_albedo_v01.png')
print(OUT/'crowbar_albedo_v01.png')
