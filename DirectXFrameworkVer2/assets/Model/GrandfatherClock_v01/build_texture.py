from pathlib import Path
import math
import random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

OUT = Path(__file__).resolve().parent
rng = np.random.default_rng(1891)
random.seed(1891)
size = 1024
yy, xx = np.mgrid[0:size, 0:size]

def wood(dark=False):
    warp = xx + 12*np.sin(yy*.008) + 8*np.sin(yy*.018 + xx*.011)
    grain = 3*np.sin(warp*.18) + 1.5*np.sin(warp*.71) + np.sin(warp*1.39)
    grain += 6*np.sin(warp*.031) + rng.normal(0, 2, (size,size))
    bands = (xx//128 % 3 - 1)*3
    base = np.array([70, 38, 20] if not dark else [33, 24, 18])
    a = base + (grain + bands)[...,None] * np.array([1,.72,.48])
    return Image.fromarray(np.uint8(np.clip(a,0,255)))

atlas = Image.new('RGB',(2048,2048))
w = wood()
d = ImageDraw.Draw(w)
for _ in range(250):
    x,y = random.randrange(size),random.randrange(size)
    d.line((x,y,x+random.randint(-2,2),min(1023,y+random.randrange(3,55))),fill=random.choice([(114,76,43),(49,31,20),(134,97,57)]),width=1)
atlas.paste(w,(0,0))
atlas.paste(wood(True).resize((1024,512)),(1024,0))

by,bx=np.mgrid[0:512,0:1024]
variation=9*np.sin(bx*.015)+5*np.sin(by*.035)+rng.normal(0,3,(512,1024))
brass=np.array([144,110,53]) + variation[...,None]*np.array([1,.85,.45])
brass=Image.fromarray(np.uint8(np.clip(brass,0,255)))
bd=ImageDraw.Draw(brass)
for _ in range(340):
    x,y=random.randrange(1024),random.randrange(512)
    r=random.choice([1,1,2,3,5])
    bd.ellipse((x-r,y-r,x+r,y+r),fill=random.choice([(86,76,44),(99,83,47),(172,143,82)]))
atlas.paste(brass,(1024,512))

rad=np.sqrt((xx-512)**2+(yy-512)**2)
age=11*np.sin(xx*.007)*np.sin(yy*.01)+rng.normal(0,2,(size,size))
edge=np.maximum(0,(rad-360)/150)**2*44
paper=np.array([219,205,168])+(age-edge)[...,None]*np.array([1,.95,.8])
dial=Image.fromarray(np.uint8(np.clip(paper,0,255)))
draw=ImageDraw.Draw(dial)
ink=(52,43,31)
for radius,width in [(492,5),(480,2),(461,2),(419,2),(314,2),(301,3),(292,1)]:
    draw.ellipse((512-radius,512-radius,512+radius,512+radius),outline=ink,width=width)
for tick in range(60):
    a=math.radians(tick*6-90)
    ro=459
    ri=424 if tick%5==0 else 442
    draw.line((512+ri*math.cos(a),512+ri*math.sin(a),512+ro*math.cos(a),512+ro*math.sin(a)),fill=ink,width=5 if tick%5==0 else 2)
roman=['XII','I','II','III','IIII','V','VI','VII','VIII','IX','X','XI']
font=ImageFont.truetype('C:/Windows/Fonts/times.ttf',91)
for i,text in enumerate(roman):
    a=math.radians(i*30-90)
    draw.text((512+366*math.cos(a),512+366*math.sin(a)),text,font=font,fill=ink,anchor='mm')
small=ImageFont.truetype('C:/Windows/Fonts/times.ttf',28)
tiny=ImageFont.truetype('C:/Windows/Fonts/times.ttf',21)
draw.text((512,383),'A. HAWTHORNE',font=small,fill=ink,anchor='mm')
draw.text((512,416),'LONDON',font=tiny,fill=ink,anchor='mm')
draw.text((512,650),'EST. 1891',font=small,fill=ink,anchor='mm')
for i in range(36):
    a=i*math.tau/36
    points=[]
    for k in range(70):
        t=k*math.tau/69
        r=150+33*math.cos(t)
        theta=a+.038*math.sin(t)
        points.append((512+r*math.cos(theta),512+r*math.sin(theta)))
    draw.line(points,fill=(136,116,76),width=1)
draw.ellipse((472,472,552,552),outline=(101,82,47),width=3)
for _ in range(130):
    x,y=random.randrange(1024),random.randrange(1024)
    if (x-512)**2+(y-512)**2>470**2:
        continue
    r=random.choice([1,1,2,3])
    draw.ellipse((x-r,y-r,x+r,y+r),fill=(157,139,100))
atlas.paste(dial,(0,1024))

panel=w.copy()
pd=ImageDraw.Draw(panel)
for inset,colour,width in [(63,(26,17,12),18),(81,(144,96,51),7),(99,(49,29,17),9),(128,(109,68,36),4)]:
    pd.rounded_rectangle((inset,inset,1023-inset,1023-inset),radius=160-inset//2,outline=colour,width=width)
for side in (-1,1):
    for offset in range(3):
        points=[]
        for j in range(160):
            a=j*.055
            radius=130-j*.55+offset*6
            points.append((512+side*(155+radius*math.cos(a)),330+radius*math.sin(a)))
        pd.line(points,fill=(118-offset*17,76-offset*12,38-offset*6),width=5)
pd.ellipse((443,350,581,488),fill=(48,29,17),outline=(130,89,47),width=6)
pd.polygon([(512,355),(541,420),(512,480),(483,420)],fill=(99,63,33),outline=(139,97,53))
for side in (-1,1):
    points=[(512,490),(512+side*80,574),(512+side*76,690),(512+side*31,780)]
    pd.line(points,fill=(137,90,46),width=8)
    for j in range(5):
        x=512+side*(50+12*math.sin(j));y=560+j*42
        pd.ellipse((x-18,y-31,x+18,y+31),fill=(75,44,24),outline=(128,83,43),width=3)
atlas.paste(panel,(1024,1024))
atlas.save(OUT/'clock_albedo_v01.png')
print('Saved clock_albedo_v01.png, 2048 x 2048')
