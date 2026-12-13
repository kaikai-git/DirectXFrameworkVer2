import bpy,sys,json
from pathlib import Path
from mathutils import Vector
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
sys.path.insert(0, str(AUTHORING))
from surface_cleanup import collect,intersection,area
s=bpy.context.scene
objects=[o for o in s.objects if o.type=='MESH' and o.name.startswith('GEO_')]
records,groups=collect(objects);near=[]
for axis in range(3):
    rs=sorted([r for r in records if r['ax']==axis],key=lambda r:r['level'])
    for i,a in enumerate(rs):
        for b in rs[i+1:]:
            gap=b['level']-a['level']
            if gap>.002:break
            if gap<.00005 or a['o']==b['o'] or a['normal']*b['normal']<0:continue
            cross=intersection(a['p'],b['p']);over=abs(area(cross)) if len(cross)>=3 else 0
            if over>1e-5:near.append({'a':a['o'].name,'b':b['o'].name,'gap_m':gap,'area_m2':over})
(P/'near_surface_audit_v04.json').write_text(json.dumps(near,indent=2),encoding='utf8')
print('NEAR_SURFACES',len(near),flush=True)
s.render.resolution_x=1280;s.render.resolution_y=850;s.cycles.samples=16
for name,loc,target,orth in [('north',(36,48,25),(0,15,3.5),True),('hall',(12.3,9,5.58),(-7,9.3,5.3),False)]:
    cam=s.camera;cam.location=loc;cam.rotation_euler=(Vector(target)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO' if orth else 'PERSP';cam.data.ortho_scale=51;cam.data.lens=19
    if not orth:
        for o in s.objects:
            if o.type=='LIGHT' and ('Key' in o.name or 'Fill' in o.name or 'Sun' in o.name):o.hide_render=True
    s.render.filepath=str(P/('preview_'+name+'_v04.png'));bpy.ops.render.render(write_still=True)
