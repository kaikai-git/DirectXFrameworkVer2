"""洋館の調理台に置く、粗挽き肉の山と簡易当たり判定を書き出す。"""
from math import cos, sin, tau
from pathlib import Path

import bpy
from mathutils import Vector, geometry


AUTHORING = Path(__file__).resolve().parent
OUT = AUTHORING.parent.parent / 'Mesh' / 'MincedMeat'
SCALE = 2.9806246757507324
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.name = 'MincedMeat_v01'
scene.unit_settings.system = 'METRIC'
texture = bpy.data.images.load(str(OUT / 'textures/T_MincedMeat.png'))
material = bpy.data.materials.new('MAT_CoarseMince_001')
material.use_nodes = True
shader = material.node_tree.nodes.get('Principled BSDF')
shader.inputs['Roughness'].default_value = .79
shader.inputs['Specular IOR Level'].default_value = .16
image_node = material.node_tree.nodes.new('ShaderNodeTexImage')
image_node.image = texture
image_node.interpolation = 'Linear'
material.node_tree.links.new(image_node.outputs['Color'], shader.inputs['Base Color'])


class Surface:
    def __init__(self):
        self.points = []
        self.faces = []

    def point(self, x, y, z):
        self.points.append(Vector((x,y,z)))
        return len(self.points)-1

    def ring(self, cx, cy, rx, ry, radii, heights, angle_offset=0):
        ring = []
        for i, (r,z) in enumerate(zip(radii,heights)):
            angle = tau*i/len(radii) + angle_offset
            ring.append(self.point(cx+rx*r*cos(angle), cy+ry*r*sin(angle), z))
        return ring

    def object(self, name, smooth_faces):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata([tuple(v*SCALE) for v in self.points], [], self.faces)
        assert not mesh.validate()
        mesh.materials.append(material)
        mesh.update()
        uv = mesh.uv_layers.new(name='UVMap')
        for poly in mesh.polygons:
            poly.use_smooth = poly.index in smooth_faces
            for loop in poly.loop_indices:
                x,y,z = self.points[mesh.loops[loop].vertex_index]
                # 高い位置ほど山の中心に向けて展開し、急な裾にも挽き筋を割り当てる。
                # 面をまたぐ頂点では同じ座標を使い、山全体で模様を連続させる。
                spread = 7.1*(1.15-3.8*z)
                uv.data[loop].uv = (.49+(x+.015)*spread,.49+(y-.013)*spread)
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        scene.collection.objects.link(obj)
        return obj


mound = Surface()
# 輪郭の張り出しと肩の高さを別々に決め、同心円状の均一な斜面を避ける。
foot = mound.ring(0,0,.131,.10,
                  [1.03,1.0,.79,1.10,1.01,.84,.98,1.03,.94,1.12,.85,1.04,.93,.84], [0]*14)
shoulder = mound.ring(-.002,.005,.098,.075,
                      [.98,1.08,.85,.98,.91,1.05,.9,1.05,.94,1.12,.88,.94,1.03,.88],
                      [.021,.028,.041,.043,.034,.037,.046,.031,.023,.022,.034,.038,.038,.025], .035)
crown = mound.ring(-.014,.012,.057,.043,
                   [.96,1.08,.91,.88,1.04,.98,.91], [.065,.067,.081,.072,.062,.074,.060], .04)
peak = mound.point(-.015,.013,.078)
for i in range(len(foot)):
    j = (i+1)%len(foot)
    mound.faces.append((foot[i],foot[j],shoulder[j],shoulder[i]))
for i in range(len(crown)):
    a, b, c = shoulder[2*i], shoulder[2*i+1], shoulder[(2*i+2)%len(shoulder)]
    next_top = crown[(i+1)%len(crown)]
    mound.faces.extend([(a,b,next_top,crown[i]), (b,c,next_top),
                        (crown[i],next_top,peak)])
shell_face_count = len(mound.faces)
mound.faces.append(tuple(reversed(foot)))

# 盛り上がりに沿う短い肉片は表面に沈めて根元をつなぎ、頂点は上面に集中させる。
lookup = bpy.data.meshes.new('Slope sampling')
lookup.from_pydata(mound.points, [], mound.faces[:shell_face_count])
lookup.calc_loop_triangles()
slope_triangles = [tuple(mound.points[i] for i in tri.vertices) for tri in lookup.loop_triangles]
bpy.data.meshes.remove(lookup)

def height_at(x,y):
    origin = Vector((x,y,.2))
    direction = Vector((0,0,-1))
    hits = [geometry.intersect_ray_tri(*triangle,direction,origin,True)
            for triangle in slope_triangles]
    return max(hit.z for hit in hits if hit is not None)


def add_fold(path, widths, lifts):
    rows = []
    for i, (cx,cy) in enumerate(path):
        tangent = Vector(path[min(i+1,len(path)-1)]) - Vector(path[max(i-1,0)])
        across = Vector((-tangent.y,tangent.x)).normalized()
        row = []
        for side in (-1,0,1):
            x, y = Vector((cx,cy)) + side*widths[i]*across
            row.append(mound.point(x,y,height_at(x,y)+(lifts[i] if side==0 else -.0012)))
        rows.append(row)
    # 両端は本体に沈むため、肉片の盛り上がって見える上側だけに面を付ける。
    for first,second in zip(rows,rows[1:]):
        for side in range(2):
            mound.faces.append((first[side],second[side],second[side+1],first[side+1]))


add_fold([(.014,-.067),(.021,-.052),(.038,-.043)],
         [.002,.013,.002], [-.001,.008,-.001])

# 裾から崩れた小片は独立した輪郭と平らな底を持たせ、調理台に直接接地させる。
def add_crumb(cx,cy,rx,ry,h,rotation):
    def point(x,y,z):
        dx,dy = x*rx,y*ry
        return mound.point(cx+dx*cos(rotation)-dy*sin(rotation),cy+dx*sin(rotation)+dy*cos(rotation),z*h)
    ring = [point(x,y,0) for x,y in [(-1,0),(-.52,-.89),(.60,-.78),(1,.18),(-.10,1)]]
    low,high = point(-.45,-.10,.63),point(.40,.12,1)
    a,b,c,d,e = ring
    mound.faces.extend([(a,b,low),(b,c,high,low),(c,d,high),(d,e,low,high),(e,a,low)])
    mound.faces.append(tuple(reversed(ring)))


add_crumb(.098,-.060,.032,.015,.016,-.52)
add_crumb(-.062,-.097,.018,.012,.011,.31)
geo = mound.object('GEO_MincedMeat_001', set(range(shell_face_count)))
assert len(geo.data.loops) <= 200

# 調理台に触れる底面と山の高さを代表する六角形の凸形状で、細かな肉片をまとめて近似する。
proxy = Surface()
base = proxy.ring(0,0,.134,.103,[1]*6,[0]*6)
neck = proxy.ring(-.012,.011,.054,.041,[1]*6,[.063]*6)
top = proxy.point(-.022,.019,max(v.z for v in mound.points))
for i,a in enumerate(base):
    j = (i+1)%6
    proxy.faces.extend([(a,base[j],neck[j],neck[i]),(neck[i],neck[j],top)])
proxy.faces.append(tuple(reversed(base)))
col = proxy.object('COL_MincedMeat_001', set())
col.display_type = 'WIRE'
col.hide_render = True
for obj in (geo,col):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name.removesuffix('_001')+'.fbx')),use_selection=True,
                             object_types={'MESH'},axis_forward='-Z',axis_up='Y',
                             apply_scale_options='FBX_SCALE_UNITS',path_mode='RELATIVE',
                             bake_anim=False,add_leaf_bones=False)
    print(obj.name, 'vertices',len(obj.data.vertices), 'polygon corners',len(obj.data.loops))
print('Dimensions (m)', [round(n/SCALE,4) for n in geo.dimensions])
col.select_set(False)
col.hide_set(True)
geo.select_set(True)
bpy.context.view_layer.objects.active = geo

scene.world = bpy.data.worlds.new('Kitchen ambient')
scene.world.use_nodes = True
background = scene.world.node_tree.nodes['Background']
background.inputs[0].default_value = (.32,.34,.37,1)
background.inputs[1].default_value = .27
target = Vector((0,0,.080))
preview = bpy.data.collections.new('Preview')
scene.collection.children.link(preview)
def preview_object(name, data):
    obj = bpy.data.objects.new(name,data)
    preview.objects.link(obj)
    obj.hide_set(True)
    return obj


camera = preview_object('Preview camera',bpy.data.cameras.new('Lens'))
camera.location = (.70,-1.25,.78)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 1.08
scene.camera = camera
for name,pos,energy,size in [('Window',(-.74,-.68,1.34),36,.95),
                            ('Fill',(.72,-.52,.67),12,.86),('Rim',(.21,.76,.94),19,.72)]:
    light = bpy.data.lights.new(name,'AREA')
    light.energy,light.size = energy,size
    obj = preview_object(name,light)
    obj.location = pos
    obj.rotation_euler = (target-obj.location).to_track_quat('-Z','Y').to_euler()
floor = bpy.data.meshes.new('Preview surface')
floor.from_pydata([(-10,-10,-.0004),(10,-10,-.0004),(10,10,-.0004),(-10,10,-.0004)],[],[(0,1,2,3)])
preview_object('Preview worktop',floor)
stone = bpy.data.materials.new('Preview slate')
stone.use_nodes = True
bsdf = stone.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Roughness'].default_value = .9
noise = stone.node_tree.nodes.new('ShaderNodeTexNoise')
noise.inputs['Scale'].default_value = 8
coordinates = stone.node_tree.nodes.new('ShaderNodeTexCoord')
stone.node_tree.links.new(coordinates.outputs['Object'],noise.inputs['Vector'])
ramp = stone.node_tree.nodes.new('ShaderNodeValToRGB')
ramp.color_ramp.elements[0].color = (.034,.040,.038,1)
ramp.color_ramp.elements[1].color = (.078,.081,.072,1)
stone.node_tree.links.new(noise.outputs['Fac'],ramp.inputs['Fac'])
stone.node_tree.links.new(ramp.outputs['Color'],bsdf.inputs['Base Color'])
floor.materials.append(stone)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.shading.type = 'SOLID'
            space.shading.color_type = 'TEXTURE'
            space.overlay.show_overlays = False
            space.region_3d.view_location = target
            space.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective = 'ORTHO'
            space.region_3d.view_distance = 1.35
scene.render.engine = 'CYCLES'
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 960,720
scene.render.resolution_percentage = 100
scene.render.image_settings.color_mode = 'RGB'
scene.render.filepath = '//preview_minced_meat_v01.png'
texture.pack()
texture.filepath = '//textures/T_MincedMeat_001.png'
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING/'minced_meat_v01.blend'),relative_remap=False)
bpy.ops.render.render(write_still=True)
