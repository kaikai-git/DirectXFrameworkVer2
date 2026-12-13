"""Read-only Assimp verification of every v04 OBJ, including local door colliders."""
import ctypes as C, json, math
from pathlib import Path
from collections import deque
import numpy as np
AUTHORING = Path(__file__).resolve().parent
P = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
manifest=json.loads((P/'stage_manifest_v04.json').read_text(encoding='utf8'))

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
for name in list(manifest['triangles'])+[d['asset'] for d in manifest['doors']]+[d['collider_asset'] for d in manifest['doors']]:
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


(P/'assimp_validation_v04.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('ASSIMP_PASS',len(report['assimp']))
