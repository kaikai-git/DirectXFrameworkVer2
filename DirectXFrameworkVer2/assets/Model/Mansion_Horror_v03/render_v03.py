import bpy,sys
from pathlib import Path
from mathutils import Vector
P=Path(__file__).resolve().parent;s=bpy.context.scene
views=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['Plan1F','Plan2F','Overview','Stair','UpperHall','Duct']
original={o.name:o.hide_render for o in s.objects}
colstate={c.name:c.hide_render for c in s.collection.children}
ld=bpy.data.lights.new('PREVIEW_PlanSun','SUN');ld.energy=1.1
lo=bpy.data.objects.new('PREVIEW_PlanSun',ld);s.collection.objects.link(lo);lo.rotation_euler=(0,0,0);original[lo.name]=True
def bounds(o):
    vs=[o.matrix_world@Vector(v) for v in o.bound_box]
    return min(v.z for v in vs),max(v.z for v in vs)
for view in views:
    for c in s.collection.children:c.hide_render=colstate[c.name]
    for o in s.objects:o.hide_render=original[o.name]
    plan=view.startswith('Plan');floor=0 if view=='Plan1F' else 3.96
    lo.hide_render=not plan
    for c in s.collection.children:
        if '_COL' in c.name or 'COL_' in c.name or c.name.startswith('02_COL'):c.hide_render=True
        if 'Ceiling' in c.name:c.hide_render=plan or view=='Overview' or 'COL' in c.name
    s.collection.children['Duct_Guides_v03'].hide_render=not plan
    for o in s.objects:
        if o.name.startswith('COL_'):o.hide_render=True
        if 'Attic_GEO_v03' in [c.name for c in o.users_collection]:o.hide_render=True
        if plan:
            if o.name.startswith(('GUIDE_Duct','LABEL_')):o.hide_render=abs(o.get('floor_z',0)-floor)>.1
            if view=='Plan1F' and any(c.name.startswith('F2_') for c in o.users_collection):o.hide_render=True
            if o.type=='MESH':
                a,b=bounds(o)
                if view=='Plan1F' and a>=3.7:o.hide_render=True
                if view=='Plan2F' and b<3.7 and not any(c.name=='Stair_GEO_v03' for c in o.users_collection):o.hide_render=True
                if 'Duct_' in o.name and 'Roof' in o.name:o.hide_render=True
                if 'Wall' in o.name and a>floor+2.2:o.hide_render=True
            if o.type=='LIGHT' and view=='Plan1F' and o.name.startswith('PREVIEW_F2'):o.hide_render=True
        if not plan and view!='Overview' and o.type=='LIGHT' and ('Sun' in o.name or 'Fill' in o.name or 'Key' in o.name):o.hide_render=True
    s.camera=bpy.data.objects['VIEW_'+view+'_v03']
    if view=='Duct':
        s.camera.location=(3.1,27.3,.56);s.camera.rotation_euler=(Vector((6.7,27.3,.56))-s.camera.location).to_track_quat('-Z','Y').to_euler()
    s.render.resolution_x=1440 if plan else 1280;s.render.resolution_y=1100 if plan else 850
    s.cycles.samples=16;s.cycles.use_denoising=True
    s.render.filepath=str(P/('preview_'+view+'_v03.png'))
    bpy.ops.render.render(write_still=True)
    print('RENDERED',view,flush=True)
