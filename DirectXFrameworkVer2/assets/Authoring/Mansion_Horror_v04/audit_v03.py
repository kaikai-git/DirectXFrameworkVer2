import bpy,json,sys
from pathlib import Path
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
sys.path.insert(0, str(AUTHORING))
from surface_cleanup import cleanup
for c in bpy.context.scene.collection.children:c.hide_viewport=False
bpy.context.view_layer.update()
objects=[o for o in bpy.context.scene.objects if o.type=='MESH' and o.name.startswith(('GEO_','GIMMICK_'))]
result=cleanup(objects)
result['source_file']=bpy.data.filepath
result['objects']=[{'name':o.name,'min':[min((o.matrix_world@v.co)[i] for v in o.data.vertices) for i in range(3)],'max':[max((o.matrix_world@v.co)[i] for v in o.data.vertices) for i in range(3)]} for o in objects]
(P/'audit_source_v03.json').write_text(json.dumps(result,indent=2),encoding='utf8')
print('AUDIT',len(objects),result['same_facing_pairs'],result['opposing_contact_pairs'],flush=True)
