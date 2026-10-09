"""最終成果物と各検証結果が同じv06を指していることを確認する。"""
import json,hashlib
from pathlib import Path
P=Path(__file__).resolve().parent
def read(name):return json.loads((P/name).read_text(encoding='utf8'))
old=read('source_hashes_v05.json');source=P.parent/'Mansion_Horror_v05'
assert all(hashlib.sha256((source/n).read_bytes()).hexdigest()==v for n,v in old.items())
furniture=read('furniture_validation_v06.json')
assert furniture['disconnected_assemblies']==0
assert not furniture['forbidden_upper_or_outdoor_meshes']
assert furniture['table_and_chair_count']==17 and furniture['table_chair_base_texture_regions_unique']
geometry=read('geometry_validation_v06.json');assert geometry['blocked_doors']==0
assimp=read('assimp_validation_v06.json')['assimp'];meta=read('stage_manifest_v06.json')
assert len(assimp)==46 and len(meta['doors'])==20
for n,count in meta['triangles'].items():assert assimp[n]['triangles']==count
assert len(meta['rooms_world_1F'])==18 and not meta['rooms_world_2F']
assert len(meta['ducts'])==2 and meta['stairs'] is None and meta['attic_hatch'] is None
overlaps=[v for v in read('surface_audit_v06.json')['overlap_pairs'] if v['same_facing'] and v['area_m2']>1e-5]
assert not overlaps
for mode,count in [('standing',22),('crouching',24)]:
    assert 'ALL_EXPECTATIONS_MET=true targets='+str(count) in (P/('recast_'+mode+'_v06.txt')).read_text()
assert 'SCENE_NAV_EXPORT_AND_RELOAD_PASS' in (P/'recast_standing_v06.txt').read_text()
names=[l[2:] for l in (P/'mansion_render_v06.obj').read_text().splitlines() if l.startswith('o ')]
assert not any(n.startswith('COL_') or any(t in n for t in ['_v05','_F2','2F','Stair','Attic','GEO_Exterior_','Ground']) for n in names)
report={'status':'PASS','source_v05_files_unchanged':len(old),'storeys':1,'outdoor_paths_remaining':0,'rooms':18,'doors_clear':20,'furniture_assemblies_connected':len(furniture['furniture']),'distinct_table_chair_base_textures':17,'remaining_first_floor_ducts':2,'assimp_obj_files':len(assimp),'standing_tests':22,'crouching_tests':24,'significant_architecture_surface_overlaps':len(overlaps),'triangles':meta['triangles'],'gameplay_manually_tested_in_engine':False}
(P/'delivery_validation_v06.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps(report))
