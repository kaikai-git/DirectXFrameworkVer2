"""作業中のTestSceneを維持し、新版アセットを使う確認用シーンを別名で保存する。"""
import json,hashlib
from pathlib import Path
P=Path(__file__).resolve().parent
root=P.parents[2]
source=root/'Json/TestScene.json'
scene=json.loads(source.read_text(encoding='utf-8-sig'))
changes=[]
for obj in scene['Objects']:
    stage=False
    for c in obj['Components']:
        if c.get('ModelPass')=='mansion_render_002':
            c['ModelPass']=c['TexPass']='mansion_render_v06';stage=True
            changes.append({'object':obj['Name'],'render':'mansion_render_v06'})
        if c.get('ModelPass')=='mansion_collision_v04':
            c['ModelPass']=c['TexPass']='mansion_collision_v06'
            changes.append({'object':obj['Name'],'collision':'mansion_collision_v06'})
        if c['Type']=='NavMeshSurface':
            c.update(NavMeshFilePath='assets/Model/Mansion_Horror_v06/Stage_v06.navmesh',AgentHeight=18.0,AgentRadius=3.5,AgentMaxClimb=2.0,AgentMaxSlope=45.0,CellSize=1.0,CellHeight=.5,EdgeMaxLength=120.0,EdgeMaxError=1.1,DetailSampleDistance=3.0,DetailSampleMaxError=.1)
    if stage:
        next(c for c in obj['Components'] if c['Type']=='Transform')['Position']['y']=-5.0
target=root/'Json/TestScene_Mansion_v06.json'
target.write_text(json.dumps(scene,indent=4,ensure_ascii=False)+'\n',encoding='utf8')
(P/'scene_integration_v06.json').write_text(json.dumps({'source':str(source),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'new_scene':str(target),'changes':changes,'existing_scene_preserved':True,'prototype_game_objects_kept_at_existing_positions':True,'nav_world_transform':{'scale':10,'translation':[0,-5,1.2000000476837158]}},indent=2),encoding='utf8')
print('Created',target)
