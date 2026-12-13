import bpy
from pathlib import Path
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
s=bpy.data.scenes['Mansion_Horror_002'];bpy.context.window.scene=s
s.render.image_settings.file_format='PNG';s.cycles.samples=24;s.render.resolution_x=1440;s.render.resolution_y=1000
guides=bpy.data.collections['05_GUIDES_002'];ceiling=bpy.data.collections['08_Ceilings_002'];pres=bpy.data.collections['06_PRESENTATION_002']
for name in ['Overview','Plan','Interior_Hall','Interior_Dining']:
    interior=name.startswith('Interior');s.camera=bpy.data.objects['PREVIEW_'+name+'_002']
    ceiling.hide_render=not interior;ceiling.hide_viewport=not interior
    guides.hide_render=name!='Plan'
    for o in pres.objects:
        if any(o.name.startswith('PREVIEW_'+k) for k in ['Key','Fill','Sun']):o.hide_render=interior
    lintels=[o for o in s.objects if o.name.startswith('GEO_DoorFrameTop_') or (o.name.startswith('GEO_Wall_') and o.location.z-o.dimensions.z/2>2.29)]
    for o in lintels:o.hide_render=name=='Plan'
    s.view_settings.exposure=.65 if interior else .30
    s.render.filepath=str(P/('preview_'+name.lower()+'_002.png'))
    bpy.ops.render.render(write_still=True)
    print('RENDERED',name,flush=True)
