"""開口、通路、コリジョンを検査し、外観と階別の確認画像を作る。"""
import bpy,json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
P=Path(__file__).resolve().parent
s=bpy.context.scene
meta=json.loads((P/'stage_manifest_v05.json').read_text(encoding='utf8'))
for c in bpy.data.collections:c.hide_viewport=False
bpy.context.view_layer.update()
colliders=[o for o in s.objects if o.type=='MESH' and o.name.startswith('COL_') and not any('DoorCOL' in c.name for c in o.users_collection)]
vs=[];fs=[];owners=[]
for o in colliders:
    off=len(vs);vs.extend([o.matrix_world@v.co for v in o.data.vertices])
    for p in o.data.polygons:
        fs.append([off+i for i in p.vertices]);owners.append(o.name)
bvh=BVHTree.FromPolygons(vs,fs)
doors=[]
for d in meta['doors']:
    c=Vector(d['center_blender']);t,n=(0,1) if d['axis']=='H' else (1,0)
    blocked=[]
    for fraction in [-.44,0,.44]:
        for height in [.15,1.0,2.05]:
            p=c.copy();p[t]+=fraction*d['clear_width_m'];p[n]-=.32;p.z+=height
            direction=Vector((0,0,0));direction[n]=1
            hit=bvh.ray_cast(p,direction,.64)
            if hit[0] is not None:blocked.append({'height':height,'fraction':fraction,'object':owners[hit[2]]})
    doors.append({'name':d['name'],'blocked_samples':blocked})
clearances=[]
for name,pos,axis in [('WestPassage',[-8.061538,16.615384,1],0),('NorthHall',[0.76923,18.984615,1],1),('EastPassage',[12.36923,15.41538,1],0),('Hall2F',[5.2,9.3,4.96],1)]:
    p=Vector((pos[0]*1.18,pos[1]*1.18,pos[2]));dist=[];obs=[]
    for sign in [-1,1]:
        direction=Vector((0,0,0));direction[axis]=sign
        hit=bvh.ray_cast(p,direction,6)
        dist.append(hit[3]);obs.append(owners[hit[2]] if hit[2] is not None else None)
    clearances.append({'location':name,'clear_width_m':sum(dist) if None not in dist else None,'boundary_objects':obs})
report={'door_samples':doors,'blocked_doors':sum(bool(d['blocked_samples']) for d in doors),'corridor_samples':clearances,'static_collider_count':len(colliders)}
(P/'geometry_validation_v05.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('DOORS',report['blocked_doors'],'CORRIDORS',clearances,flush=True)
original={o.name:o.hide_render for o in s.objects};state={c.name:c.hide_render for c in bpy.data.collections}
s.render.resolution_x=1280;s.render.resolution_y=960;s.cycles.samples=12
s.view_settings.exposure=1.0
for view in ['exterior','Plan1F','Plan2F']:
    for o in s.objects:o.hide_render=original[o.name]
    for c in bpy.data.collections:c.hide_render=state[c.name]
    cam=s.camera
    if view!='exterior':
        for c in bpy.data.collections:
            if any(t in c.name for t in ['Ceiling','Roof_','Exterior_GEO','Attic_GEO']):c.hide_render=True
        for o in s.objects:
            if o.type!='MESH' or o.name.startswith('COL_'):continue
            vv=[o.matrix_world@Vector(v) for v in o.bound_box]
            lo=min(v.z for v in vv);hi=max(v.z for v in vv)
            if view=='Plan1F' and (lo>=3.7 or any(c.name.startswith('F2_') for c in o.users_collection)):o.hide_render=True
            if view=='Plan2F' and hi<3.7:o.hide_render=True
            if 'Duct_' in o.name and 'Roof' in o.name:o.hide_render=True
        cam.location=(1.5,15.5,60);cam.rotation_euler=(0,0,0);cam.data.type='ORTHO';cam.data.ortho_scale=61
        if view=='Plan2F':cam.location.y=11.5;cam.data.ortho_scale=48
    s.render.filepath=str(P/('preview_'+view+'_v05.png'))
    bpy.ops.render.render(write_still=True)
print('PREVIEWS_COMPLETE',flush=True)
