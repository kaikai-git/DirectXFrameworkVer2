import ctypes as C
import json
from pathlib import Path

AUTHORING = Path(__file__).resolve().parent
out = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
root=out.parents[2]
class Vec(C.Structure):
    _fields_=[('x',C.c_float),('y',C.c_float),('z',C.c_float)]
class Face(C.Structure):
    _fields_=[('count',C.c_uint),('indices',C.POINTER(C.c_uint))]
class Mesh(C.Structure):
    _fields_=[('primitive',C.c_uint),('nv',C.c_uint),('nf',C.c_uint),('v',C.POINTER(Vec)),('n',C.POINTER(Vec)),('t',C.POINTER(Vec)),('bt',C.POINTER(Vec)),('colors',C.c_void_p*8),('uv',C.POINTER(Vec)*8),('uvc',C.c_uint*8),('faces',C.POINTER(Face)),('nb',C.c_uint),('bones',C.c_void_p),('material',C.c_uint)]
class Scene(C.Structure):
    _fields_=[('flags',C.c_uint),('root',C.c_void_p),('nm',C.c_uint),('meshes',C.POINTER(C.POINTER(Mesh))),('nmat',C.c_uint),('materials',C.POINTER(C.c_void_p))]
class AiString(C.Structure):
    _fields_=[('length',C.c_uint32),('data',C.c_char*1024)]
dll=C.CDLL(str(root/'assimp-vc143-mtd.dll'))
dll.aiImportFile.argtypes=[C.c_char_p,C.c_uint]
dll.aiImportFile.restype=C.POINTER(Scene)
dll.aiReleaseImport.argtypes=[C.POINTER(Scene)]
dll.aiGetMaterialTextureCount.argtypes=[C.c_void_p,C.c_int]
dll.aiGetMaterialTextureCount.restype=C.c_uint
dll.aiGetMaterialTexture.argtypes=[C.c_void_p,C.c_int,C.c_uint,C.POINTER(AiString),C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p]
report={}
for path in sorted(out.glob('*.fbx')):
    sc=dll.aiImportFile(str(path).encode(),0x4|0x8|0x100|0x800000|0x1000000)
    assert sc,path
    try:
        meshes=[sc.contents.meshes[i].contents for i in range(sc.contents.nm)]
        triangles=sum(m.nf for m in meshes)
        assert all(m.faces[f].count==3 for m in meshes for f in range(m.nf))
        vertices=[(m.v[i].x,m.v[i].y,m.v[i].z) for m in meshes for i in range(m.nv)]
        texture_paths=[]
        for i in range(sc.contents.nmat):
            mat=sc.contents.materials[i]
            count=dll.aiGetMaterialTextureCount(mat,1)
            if path.stem.endswith('GEO'):
                assert count>0
            for j in range(count):
                name=AiString()
                assert dll.aiGetMaterialTexture(mat,1,j,C.byref(name),None,None,None,None,None,None)==0
                texture_paths.append(name.data.decode())
                assert (out/name.data.decode()).is_file()
        if path.stem.endswith('GEO'):
            assert all(m.uv[0] and m.n for m in meshes)
            expected={'clock_v04_Assembled_GEO':996,'clock_v04_MissingMinuteHand_GEO':968,'clock_v04_Body_GEO':894,'clock_v04_MinuteHand_GEO':28,'clock_v04_Pendulum_GEO':74}
            assert triangles==expected[path.stem]
            assert max(max(v[a] for v in vertices)-min(v[a] for v in vertices) for a in range(3)) < 2.4
        else:
            assert triangles==12
        report[path.name]={'vertices':sum(m.nv for m in meshes),'triangles':triangles,'meshes_after_assimp_merge':len(meshes),'diffuse_images':sorted(set(texture_paths)),'dimensions':[round(max(v[a] for v in vertices)-min(v[a] for v in vertices),6) for a in range(3)],'uv_normals_textures':'PASS' if texture_paths else 'COL'}
    finally:
        dll.aiReleaseImport(sc)
(out/'validation_v04.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
