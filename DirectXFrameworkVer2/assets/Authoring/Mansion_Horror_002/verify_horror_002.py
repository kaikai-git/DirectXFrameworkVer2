"""Read-only exported asset verification: Assimp + raster clearance (not a Recast bake)."""
import ctypes as C, json, math
from pathlib import Path
from collections import deque
import numpy as np
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
manifest=json.loads((P/'stage_manifest_002.json').read_text(encoding='utf8'))
boxes=json.loads((P/'collision_bounds_002.json').read_text())
class Vec(C.Structure): _fields_=[('x',C.c_float),('y',C.c_float),('z',C.c_float)]
class Face(C.Structure): _fields_=[('count',C.c_uint),('indices',C.POINTER(C.c_uint))]
class Mesh(C.Structure):
    _fields_=[('primitive',C.c_uint),('nv',C.c_uint),('nf',C.c_uint),('v',C.POINTER(Vec)),('n',C.POINTER(Vec)),('t',C.POINTER(Vec)),('bt',C.POINTER(Vec)),('colors',C.c_void_p*8),('uv',C.POINTER(Vec)*8),('uvc',C.c_uint*8),('faces',C.POINTER(Face)),('nb',C.c_uint),('bones',C.c_void_p),('material',C.c_uint)]
class Scene(C.Structure):
    _fields_=[('flags',C.c_uint),('root',C.c_void_p),('nm',C.c_uint),('meshes',C.POINTER(C.POINTER(Mesh))),('nmat',C.c_uint),('materials',C.POINTER(C.c_void_p))]
class AiString(C.Structure): _fields_=[('length',C.c_uint32),('data',C.c_char*1024)]
repo=P.parents[2]
dll=C.CDLL(str(repo/'assimp-vc143-mtd.dll'))
dll.aiImportFile.argtypes=[C.c_char_p,C.c_uint]; dll.aiImportFile.restype=C.POINTER(Scene)
dll.aiReleaseImport.argtypes=[C.POINTER(Scene)]
dll.aiGetMaterialTextureCount.argtypes=[C.c_void_p,C.c_int]; dll.aiGetMaterialTextureCount.restype=C.c_uint
dll.aiGetMaterialTexture.argtypes=[C.c_void_p,C.c_int,C.c_uint,C.POINTER(AiString),C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p]
report={'assimp':{},'clearance':{}}
for name in list(manifest['triangles'])+[d['asset'] for d in manifest['doors']]:
    # Same flags used by AssimpPerse::GetModelData.
    # ConvertToLeftHanded = MakeLeftHanded 0x4 | FlipUVs 0x800000 | FlipWindingOrder 0x1000000;
    # Triangulate = 0x8.
    sc=dll.aiImportFile(str(P/name).encode(),0x4|0x8|0x100|0x800000|0x1000000)
    if not sc: raise RuntimeError('Assimp import failed: '+name)
    try:
        meshes=[sc.contents.meshes[i].contents for i in range(sc.contents.nm)]
        verts=[(m.v[j].x,m.v[j].y,m.v[j].z) for m in meshes for j in range(m.nv)]
        paths=[]; untextured=[]
        for i in range(sc.contents.nmat):
            mat=sc.contents.materials[i]; count=dll.aiGetMaterialTextureCount(mat,1)
            if not count: untextured.append(i)
            for t in range(count):
                s=AiString(); rc=dll.aiGetMaterialTexture(mat,1,t,C.byref(s),None,None,None,None,None,None)
                path=s.data.decode(); paths.append(path)
                assert rc==0 and (P/path).is_file(),path
        assert all(m.n and m.uv[0] for m in meshes)
        assert not ({m.material for m in meshes}&set(untextured)), 'Used material missing diffuse image'
        assert all(m.faces[f].count==3 for m in meshes for f in range(m.nf))
        report['assimp'][name]={'mesh_count':len(meshes),'triangles':sum(m.nf for m in meshes),'bounds_min':np.min(verts,axis=0).tolist(),'bounds_max':np.max(verts,axis=0).tolist(),'diffuse_paths':sorted(set(paths)),'unused_untextured_material_indices':untextured,'normals_uv_triangles':'PASS'}
    finally: dll.aiReleaseImport(sc)

# Rasterise floor triangle tops and obstructing bounding boxes from collision proxy.
step=.10; radius=.35
xx=np.arange(-18.5,18.6,step); yy=np.arange(-3,24.1,step); X,Y=np.meshgrid(xx,yy)
walk=np.zeros(X.shape,bool); verts=[]
for line in (P/'mansion_collision_002.obj').read_text().splitlines():
    if line.startswith('v '):
        a=line.split(); verts.append((float(a[1]),-float(a[3]),float(a[2])))
    elif line.startswith('f '):
        tri=[verts[int(t.split('/')[0])-1] for t in line.split()[1:]]
        if max(abs(t[2]) for t in tri)>.001: continue
        (ax,ay,_),(bx,by,_),(cx,cy,_)=tri
        cross=(bx-ax)*(cy-ay)-(by-ay)*(cx-ax)
        if abs(cross)<1e-7: continue
        q1=(bx-ax)*(Y-ay)-(by-ay)*(X-ax); q2=(cx-bx)*(Y-by)-(cy-by)*(X-bx); q3=(ax-cx)*(Y-cy)-(ay-cy)*(X-cx)
        walk |= ((q1>=-1e-6)&(q2>=-1e-6)&(q3>=-1e-6))|((q1<=1e-6)&(q2<=1e-6)&(q3<=1e-6))
for b in boxes:
    a,z=b['min'],b['max']
    if a[2]>=1.8 or z[2]<=.02: continue
    dx=np.maximum(np.maximum(a[0]-X,0),X-z[0]); dy=np.maximum(np.maximum(a[1]-Y,0),Y-z[1])
    walk &= dx*dx+dy*dy>radius*radius
def flood(start):
    ix=int(round((start[0]-xx[0])/step)); iy=int(round((start[1]-yy[0])/step)); reached=np.zeros_like(walk)
    assert walk[iy,ix], 'Spawn obstructed'
    reached[iy,ix]=True; q=deque([(iy,ix)])
    while q:
        y,x=q.popleft()
        for dy,dx in [(0,1),(0,-1),(1,0),(-1,0)]:
            j,i=y+dy,x+dx
            if 0<=j<len(yy) and 0<=i<len(xx) and walk[j,i] and not reached[j,i]: reached[j,i]=True; q.append((j,i))
    return reached
reached=flood((0,25/39))
def poly_mask(poly):
    pp=[((p[0]-710)/39,(920-p[1])/39) for p in poly]; inside=np.zeros_like(walk)
    for (ax,ay),(bx,by) in zip(pp,pp[1:]+pp[:1]):
        if ay!=by: inside ^= ((ay>Y)!=(by>Y)) & (X < (bx-ax)*(Y-ay)/(by-ay)+ax)
    return inside
for name,poly in manifest['rooms'].items():
    mask=poly_mask(poly); valid=walk&mask
    report['clearance'][name]={'free_cells':int(valid.sum()),'reachable_cells':int((reached&mask).sum()),'connected':bool((reached&mask).any())}
report['clearance_note']='0.10 m grid, 0.35 m radius, 1.8 m height; static AABB proxy check, not Recast/Detour; open door panels excluded.'
report['all_rooms_reachable']=all(v['connected'] for v in report['clearance'].values())
report['hiding_approaches']={}
for h in manifest['hiding_places']:
    x,y,z=h['approach_blender']; ix=int(round((x-xx[0])/step)); iy=int(round((y-yy[0])/step))
    report['hiding_approaches'][h['name']]=bool(reached[iy,ix])
(P/'validation_report_002.json').write_text(json.dumps(report,indent=2),encoding='utf8')
assert report['all_rooms_reachable'], 'Unreachable room'
assert all(report['hiding_approaches'].values()), 'Unreachable hiding approach'
print(json.dumps({'assimp':{n:{k:v for k,v in r.items() if k in ('triangles','mesh_count','normals_uv_triangles','untextured_material_indices')} for n,r in report['assimp'].items()},'rooms':report['clearance'],'all_rooms_reachable':report['all_rooms_reachable']},indent=2))

