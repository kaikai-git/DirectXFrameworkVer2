import ctypes as C
import json
from pathlib import Path


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
ROOT = OUT.parents[2]


class Vec(C.Structure):
    _fields_ = [('x', C.c_float), ('y', C.c_float), ('z', C.c_float)]


class Color(C.Structure):
    _fields_ = [('r', C.c_float), ('g', C.c_float), ('b', C.c_float), ('a', C.c_float)]


class Face(C.Structure):
    _fields_ = [('count', C.c_uint), ('indices', C.POINTER(C.c_uint))]


class Mesh(C.Structure):
    _fields_ = [
        ('primitive', C.c_uint), ('nv', C.c_uint), ('nf', C.c_uint),
        ('v', C.POINTER(Vec)), ('n', C.POINTER(Vec)), ('t', C.POINTER(Vec)),
        ('bt', C.POINTER(Vec)), ('colors', C.c_void_p * 8),
        ('uv', C.POINTER(Vec) * 8), ('uvc', C.c_uint * 8),
        ('faces', C.POINTER(Face)), ('nb', C.c_uint),
        ('bones', C.c_void_p), ('material', C.c_uint),
    ]


class Scene(C.Structure):
    _fields_ = [
        ('flags', C.c_uint), ('root', C.c_void_p), ('nm', C.c_uint),
        ('meshes', C.POINTER(C.POINTER(Mesh))), ('nmat', C.c_uint),
        ('materials', C.POINTER(C.c_void_p)),
    ]


class AiString(C.Structure):
    _fields_ = [('length', C.c_uint32), ('data', C.c_char * 1024)]


dll = C.CDLL(str(ROOT / 'assimp-vc143-mtd.dll'))
dll.aiImportFile.argtypes = [C.c_char_p, C.c_uint]
dll.aiImportFile.restype = C.POINTER(Scene)
dll.aiReleaseImport.argtypes = [C.POINTER(Scene)]
dll.aiGetMaterialTextureCount.argtypes = [C.c_void_p, C.c_int]
dll.aiGetMaterialTextureCount.restype = C.c_uint
dll.aiGetMaterialTexture.argtypes = [
    C.c_void_p, C.c_int, C.c_uint, C.POINTER(AiString),
    C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p, C.c_void_p,
]

report = {}
for path in sorted(OUT.glob('*.fbx')):
    imported = dll.aiImportFile(str(path).encode(), 0x4 | 0x8 | 0x100 | 0x800000 | 0x1000000)
    assert imported, path.name
    try:
        meshes = [imported.contents.meshes[i].contents for i in range(imported.contents.nm)]
        paths = []
        textured = set()
        for i in range(imported.contents.nmat):
            mat = imported.contents.materials[i]
            for slot in range(dll.aiGetMaterialTextureCount(mat, 1)):
                name = AiString()
                assert dll.aiGetMaterialTexture(mat, 1, slot, C.byref(name), None, None, None, None, None, None) == 0
                tex = name.data.decode().replace('\\', '/')
                assert (OUT / tex).is_file(), tex
                paths.append(tex)
                textured.add(i)
        assert all(m.n for m in meshes), (path.name,[(m.nv,m.nf,bool(m.n)) for m in meshes])
        if path.name.startswith('GEO_'):
            assert all(m.material in textured and m.uv[0] for m in meshes)
            # 表示用の実頂点はBlender側で検証し、UV・法線分割後は別の数値として記録する。
            assert all(m.colors[0] for m in meshes)
            for m in meshes:
                colors=C.cast(m.colors[0],C.POINTER(Color))
                assert all(abs(getattr(colors[i],channel)-expected)<1e-5
                           for i in range(m.nv) for channel,expected in [('r',.36),('g',.265),('b',.105),('a',1)])
        assert all(m.faces[i].count == 3 for m in meshes for i in range(m.nf))
        vertices = [(m.v[i].x,m.v[i].y,m.v[i].z) for m in meshes for i in range(m.nv)]
        bounds = [[min(v[a] for v in vertices) for a in range(3)],[max(v[a] for v in vertices) for a in range(3)]]
        assert bounds[1][0]-bounds[0][0] < 100, bounds
        report[path.name] = {'status':'PASS','meshes':len(meshes),'vertices':sum(m.nv for m in meshes),'triangles':sum(m.nf for m in meshes),
            'bounds_m':bounds,'diffuse_images':sorted(set(paths)),'normals_uv_triangles':'PASS',
            'ochre_vertex_color':'PASS' if path.name.startswith('GEO_') else 'N/A'}
    finally:
        dll.aiReleaseImport(imported)
(OUT / 'assimp_validation_v04.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps(report,indent=2))








