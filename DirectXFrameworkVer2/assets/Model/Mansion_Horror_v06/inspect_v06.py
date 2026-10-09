"""家具の接合・専用材質と平屋化を検証し、確認用画像を出力する。"""
import bpy,json,math
from pathlib import Path
from mathutils import Vector
P=Path(__file__).resolve().parent;s=bpy.context.scene
for c in bpy.data.collections:c.hide_viewport=False
for o in s.objects:o.hide_set(False)
bpy.context.view_layer.update()
specs=json.loads((P/'furniture_rebuild_v06.json').read_text(encoding='utf8'))
checks=[]
for spec in specs:
    parts=spec['parts'];visited={0}
    def touches(a,b):
        return all(abs(a['center'][k]-b['center'][k]) <= (a['size'][k]+b['size'][k])/2+.012 for k in range(3))
    changed=True
    while changed:
        changed=False
        for j in range(len(parts)):
            if j not in visited and any(touches(parts[i],parts[j]) for i in visited):visited.add(j);changed=True
    loose=[parts[i]['part'] for i in range(len(parts)) if i not in visited]
    o=bpy.data.objects[spec['render']];c=bpy.data.objects[spec['collider']]
    same=abs(o.location.x-c.location.x)<1e-5 and abs(o.location.y-c.location.y)<1e-5 and abs(o.rotation_euler.z-c.rotation_euler.z)<1e-5
    assert same,spec['family']
    checks.append({'object':o.name,'kind':spec['kind'],'part_count':len(parts),'disconnected_parts':loose,'matching_collider_transform':same})
forbidden=[o.name for o in s.objects if any(t in o.name for t in ['_F2','2F','Stair','Attic','GEO_Exterior_','COL_Exterior_','Ground']) and o.type=='MESH']
tablechairs=[v for v in specs if v['kind'] in ['table','chair']]
assert len(tablechairs)==17,len(tablechairs)
assert len({v['texture_tiles'][0] for v in tablechairs})==len(tablechairs)
report={'furniture':checks,'disconnected_assemblies':sum(bool(c['disconnected_parts']) for c in checks),'forbidden_upper_or_outdoor_meshes':forbidden,'table_and_chair_count':len(tablechairs),'table_chair_base_texture_regions_unique':True}
(P/'furniture_validation_v06.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('FURNITURE_QA',report['disconnected_assemblies'],'FORBIDDEN',forbidden,flush=True)
orig={o.name:o.hide_render for o in s.objects};colstate={c.name:c.hide_render for c in bpy.data.collections}
s.render.resolution_x=1400;s.render.resolution_y=1050;s.cycles.samples=20;s.view_settings.exposure=.5
world=s.world;world.use_nodes=True;world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.18,.18,.18,1);world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.6
ld=bpy.data.lights.new('QA_Sun','SUN');ld.energy=2.0;ld.angle=.12;sun=bpy.data.objects.new('QA_Sun',ld);s.collection.objects.link(sun);sun.rotation_euler=(.45,-.5,-.45)
for view in ['Exterior','Plan1F','DiningDetail','StudyDetail','SofaDetail']:
    for c in bpy.data.collections:c.hide_render=colstate.get(c.name,False)
    for o in s.objects:o.hide_render=orig.get(o.name,False)
    cam=s.camera;cam.data.type='ORTHO';cam.data.ortho_scale=60
    if view=='Exterior':
        cam.location=(48,-45,38);target=Vector((0,15,1.5));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
    elif view=='Plan1F':
        for c in bpy.data.collections:
            if c.name in ['Roof_GEO_v06','Ceiling_GEO_v06']:c.hide_render=True
        for o in s.objects:
            if 'Duct_' in o.name and 'Roof' in o.name:o.hide_render=True
        cam.location=(0,15,60);cam.rotation_euler=(0,0,0);cam.data.ortho_scale=56
    else:
        prefix='Dining' if view=='DiningDetail' else 'Study' if view=='StudyDetail' else 'Sofa'
        chosen=[o for o in s.objects if o.type=='MESH' and o.name.startswith('GEO_'+prefix) and any(c.name=='Furniture_GEO_v06' for c in o.users_collection)]
        if prefix=='Study':chosen=[o for o in chosen if 'Desk' in o.name or 'Chair' in o.name]
        if prefix=='Sofa':chosen=[o for o in chosen if 'North' in o.name]
        for o in s.objects:
            if o.type=='MESH':o.hide_render=o not in chosen
            if o.type=='LIGHT' and o!=sun:o.hide_render=True
        vv=[o.matrix_world@Vector(v) for o in chosen for v in o.bound_box]
        lo=Vector([min(v[i] for v in vv) for i in range(3)]);hi=Vector([max(v[i] for v in vv) for i in range(3)]);target=(lo+hi)/2
        cam.location=target+Vector((5,-7,5));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=8.0 if prefix=='Dining' else 4.3
        bpy.ops.mesh.primitive_plane_add(size=200,location=(target.x,target.y,-.012));plane=bpy.context.object;plane.name='QA_Backdrop'
        m=bpy.data.materials.new('QA_Backdrop');m.diffuse_color=(.14,.15,.16,1);plane.data.materials.append(m)
    s.render.filepath=str(P/('preview_'+view+'_v06.png'));bpy.ops.render.render(write_still=True)
    if view.endswith('Detail'):bpy.data.objects.remove(plane,do_unlink=True)
print('PREVIEWS_COMPLETE',flush=True)
