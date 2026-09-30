"""納品ファイル、旧版保持、検証レポートの整合を最後に確認する。"""
import json,hashlib
from pathlib import Path
P=Path(__file__).resolve().parent
def read(name):return json.loads((P/name).read_text(encoding='utf8'))
before=read('source_hashes_v04.json')
source=P.parent/'Mansion_Horror_v04'
preserved=all(hashlib.sha256((source/n).read_bytes()).hexdigest()==h for n,h in before.items())
assert preserved
surface=read('surface_audit_v05.json')
overlaps=[p for p in surface['overlap_pairs'] if p['same_facing'] and p['area_m2']>1e-5]
assert not overlaps,overlaps
geometry=read('geometry_validation_v05.json');assert geometry['blocked_doors']==0
assimp=read('assimp_validation_v05.json')['assimp'];assert len(assimp)==66
manifest=read('stage_manifest_v05.json')
for name,triangles in manifest['triangles'].items():assert triangles==assimp[name]['triangles']
for mode,count in [('standing',38),('crouching',42)]:
    result=(P/('recast_'+mode+'_v05.txt')).read_text()
    assert 'ALL_EXPECTATIONS_MET=true targets='+str(count) in result
assert 'SCENE_NAV_EXPORT_AND_RELOAD_PASS' in (P/'recast_standing_v05.txt').read_text()
integration=read('scene_integration_v05.json')
assert hashlib.sha256(Path(integration['source']).read_bytes()).hexdigest()==integration['source_sha256']
render=(P/'mansion_render_v05.obj').read_text()
assert '\no COL_' not in render and '_v04' not in '\n'.join(l for l in render.splitlines() if l.startswith('o '))
report={'status':'PASS','previous_v04_files_preserved':len(before),'original_test_scene_preserved':True,'assimp_assets':len(assimp),'door_apertures_clear':len(geometry['door_samples']),'standing_targets':38,'crouching_targets_including_four_duct_routes':42,'same_facing_overlaps_above_1e-5_m2':len(overlaps),'colliders_in_render':False,'fixed_dimensions':read('dimension_validation_v05.json'),'corridor_samples':geometry['corridor_samples'],'triangles':manifest['triangles'],'gameplay_in_engine_manually_verified':False}
(P/'delivery_validation_v05.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps({k:v for k,v in report.items() if k not in ['fixed_dimensions','corridor_samples','triangles']}))
