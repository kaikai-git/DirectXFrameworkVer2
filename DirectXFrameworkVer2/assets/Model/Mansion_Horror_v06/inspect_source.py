import bpy,json
from pathlib import Path
from mathutils import Vector
P=Path(__file__).resolve().parent
for c in bpy.data.collections:c.hide_viewport=False
for o in bpy.context.scene.objects:o.hide_set(False)
bpy.context.view_layer.update()
rows=[]
for o in bpy.context.scene.objects:
    vs=[o.matrix_world@Vector(v) for v in o.bound_box] if o.type=='MESH' else [o.matrix_world.translation]
    rows.append({'name':o.name,'type':o.type,'bounds':[[min(v[i] for v in vs) for i in range(3)],[max(v[i] for v in vs) for i in range(3)]],'location':list(o.location),'rotation':list(o.rotation_euler),'scale':list(o.scale),'collections':[c.name for c in o.users_collection],'materials':[m.name for m in o.data.materials if m] if o.type=='MESH' else [],'owner':o.get('collision_owner')})
(P/'source_inventory.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
for r in rows:
    if any(t in r['name'] for t in ['DiningTable','Dining_W0','StudyDesk','StudyChair','LivingCoffeeTable']):print(json.dumps(r),flush=True)
