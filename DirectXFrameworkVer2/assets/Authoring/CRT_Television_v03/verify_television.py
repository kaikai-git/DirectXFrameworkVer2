import ctypes as C
import json
from pathlib import Path


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / AUTHORING.name
ROOT = OUT.parents[2]


class Vec(C.Structure):
    _fields_ = [('x', C.c_float), ('y', C.c_float), ('z', C.c_float)]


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
    assert imported, f'Assimp failed to load {path.name}'
    try:
        meshes = [imported.contents.meshes[i].contents for i in range(imported.contents.nm)]
        assert meshes
        vertices = sum(mesh.nv for mesh in meshes)
        triangles = sum(mesh.nf for mesh in meshes)
        assert all(mesh.faces[index].count == 3 for mesh in meshes
                   for index in range(mesh.nf))
        is_display = not path.stem.endswith('COL')
        texture_paths = []
        for index in range(imported.contents.nmat):
            material = imported.contents.materials[index]
            for slot in range(dll.aiGetMaterialTextureCount(material, 1)):
                name = AiString()
                result = dll.aiGetMaterialTexture(material, 1, slot,
                                                  C.byref(name), None, None, None,
                                                  None, None, None)
                assert result == 0
                texture = Path(name.data.decode().replace('\\', '/')).name
                assert (OUT / texture).is_file(), texture
                texture_paths.append(texture)
        if is_display:
            assert vertices <= 1000, vertices
            assert all(bool(mesh.uv[0]) and bool(mesh.n) for mesh in meshes)
            expected = {'tv_screen_off_v03.png'} if path.stem.endswith('SCREEN') else {'crt_television_albedo_v03.png'}
            if path.stem.endswith('GEO'):
                expected.add('tv_screen_off_v03.png')
            assert expected == set(texture_paths), texture_paths
            if path.stem.endswith('SCREEN'):
                assert all(-0.0001 <= mesh.uv[0][i].x <= 1.0001 and -0.0001 <= mesh.uv[0][i].y <= 1.0001 for mesh in meshes for i in range(mesh.nv))
        else:
            assert triangles == 12, triangles
        report[path.name] = {
            'assimp_vertices': vertices,
            'assimp_triangles': triangles,
            'mesh_count': len(meshes),
            'diffuse_images': sorted(set(texture_paths)),
            'status': 'PASS',
        }
    finally:
        dll.aiReleaseImport(imported)

(OUT / 'validation_v03.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report, indent=2))
