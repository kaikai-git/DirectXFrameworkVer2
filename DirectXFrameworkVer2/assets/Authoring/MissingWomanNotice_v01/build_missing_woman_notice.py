from pathlib import Path
import math

import bpy
from mathutils import Vector


AUTHORING = Path(__file__).resolve().parent
out = AUTHORING.parent.parent / 'Mesh' / 'MissingWomanNotice'
texturePath = out / 'textures' / 'T_MissingWomanNotice.png'

bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

paperWidth = 0.42
paperHeight = 0.56
paperDepth = 0.006
columnCount = 5
rowCount = 8


def createMaterial():
    image = bpy.data.images.load(str(texturePath), check_existing=True)
    material = bpy.data.materials.new('MAT_MissingWomanNotice_001')
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    shader = nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = 0.94
    texture = nodes.new('ShaderNodeTexImage')
    texture.name = 'T_MissingWomanNotice_001'
    texture.image = image
    texture.interpolation = 'Linear'
    links.new(texture.outputs['Color'], shader.inputs['Base Color'])
    return material, image


def createDisplayModel(material):
    vertices = []
    faces = []
    uvCoordinates = []

    for row in range(rowCount):
        v = row / (rowCount - 1)
        z = (v - 0.5) * paperHeight
        for column in range(columnCount):
            u = column / (columnCount - 1)
            x = (u - 0.5) * paperWidth

            # 中央の浮きと角の反りを浅く付け、壁面から紙らしい起伏だけが見えるようにする。
            centerBulge = -0.0010 * math.sin(math.pi * u) * math.sin(math.pi * v)
            cornerCurl = -0.0006 * math.exp(-((u - 0.98) ** 2 + (v - 0.03) ** 2) / 0.006)
            y = centerBulge + cornerCurl
            vertices.append((x, y, z))
            uvCoordinates.append((u, v))

    for row in range(rowCount - 1):
        for column in range(columnCount - 1):
            lowerLeft = row * columnCount + column
            lowerRight = lowerLeft + 1
            upperLeft = lowerLeft + columnCount
            upperRight = upperLeft + 1
            faces.append((lowerLeft, lowerRight, upperRight, upperLeft))

    mesh = bpy.data.meshes.new('GEO_MissingWomanNotice_001')
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    uvLayer = mesh.uv_layers.new(name='UVMap')
    for polygon in mesh.polygons:
        polygon.use_smooth = True
        for loopIndex in polygon.loop_indices:
            vertexIndex = mesh.loops[loopIndex].vertex_index
            uvLayer.data[loopIndex].uv = uvCoordinates[vertexIndex]

    obj = bpy.data.objects.new('GEO_MissingWomanNotice_001', mesh)
    scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def createCollider():
    halfWidth = paperWidth * 0.5
    halfHeight = paperHeight * 0.5
    halfDepth = paperDepth * 0.5
    vertices = [
        (-halfWidth, -halfDepth, -halfHeight),
        (halfWidth, -halfDepth, -halfHeight),
        (halfWidth, halfDepth, -halfHeight),
        (-halfWidth, halfDepth, -halfHeight),
        (-halfWidth, -halfDepth, halfHeight),
        (halfWidth, -halfDepth, halfHeight),
        (halfWidth, halfDepth, halfHeight),
        (-halfWidth, halfDepth, halfHeight),
    ]
    faces = [
        (0, 3, 2, 1), (4, 5, 6, 7),
        (0, 1, 5, 4), (1, 2, 6, 5),
        (2, 3, 7, 6), (3, 0, 4, 7),
    ]
    mesh = bpy.data.meshes.new('COL_MissingWomanNotice_001')
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new('COL_MissingWomanNotice_001', mesh)
    scene.collection.objects.link(obj)
    obj.hide_render = True
    obj.display_type = 'WIRE'
    return obj


def exportObject(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=str(out / (obj.name.removesuffix('_001') + '.fbx')),
        use_selection=True,
        object_types={'MESH'},
        axis_forward='-Z',
        axis_up='Y',
        apply_scale_options='FBX_SCALE_UNITS',
        path_mode='RELATIVE',
        bake_anim=False,
        add_leaf_bones=False,
    )


def setupPreview(displayModel, image):
    image.filepath = str(texturePath)
    image.pack()
    image.filepath = '//textures/T_MissingWomanNotice_001.png'
    world = bpy.data.worlds.new('PreviewWorld')
    world.use_nodes = True
    background = world.node_tree.nodes.new('ShaderNodeBackground')
    background.inputs['Color'].default_value = (0.035, 0.035, 0.035, 1.0)
    worldOutput = world.node_tree.nodes.new('ShaderNodeOutputWorld')
    world.node_tree.links.new(background.outputs['Background'], worldOutput.inputs['Surface'])
    scene.world = world

    cameraData = bpy.data.cameras.new('PREVIEW_Camera')
    camera = bpy.data.objects.new('PREVIEW_Camera', cameraData)
    scene.collection.objects.link(camera)
    camera.location = (0.0, -1.2, 0.0)
    camera.rotation_euler = Vector((0.0, 1.0, 0.0)).to_track_quat('-Z', 'Y').to_euler()
    cameraData.type = 'ORTHO'
    cameraData.ortho_scale = 0.68
    scene.camera = camera

    lightData = bpy.data.lights.new('PREVIEW_Area', 'AREA')
    lightData.energy = 0.8
    lightData.shape = 'DISK'
    lightData.size = 0.7
    light = bpy.data.objects.new('PREVIEW_Area', lightData)
    scene.collection.objects.link(light)
    light.location = (-0.2, -0.6, 0.3)
    light.rotation_euler = (Vector((0.0, 0.0, 0.0)) - light.location).to_track_quat('-Z', 'Y').to_euler()

    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 900
    scene.render.resolution_y = 1200
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = str(out / 'preview_missing_woman_notice.png')
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'Medium High Contrast'
    scene.view_settings.exposure = 0.0
    scene.view_settings.gamma = 1.0

    # プレビューでは照明で古紙の色が白飛びしないよう、印刷色をそのまま表示する。
    displayMaterial = displayModel.data.materials[0]
    previewMaterial = bpy.data.materials.new('PREVIEW_MissingWomanNotice')
    previewMaterial.use_nodes = True
    previewNodes = previewMaterial.node_tree.nodes
    previewLinks = previewMaterial.node_tree.links
    previewNodes.clear()
    previewTexture = previewNodes.new('ShaderNodeTexImage')
    previewTexture.image = image
    emission = previewNodes.new('ShaderNodeEmission')
    output = previewNodes.new('ShaderNodeOutputMaterial')
    previewLinks.new(previewTexture.outputs['Color'], emission.inputs['Color'])
    previewLinks.new(emission.outputs['Emission'], output.inputs['Surface'])
    displayModel.data.materials[0] = previewMaterial
    bpy.ops.render.render(write_still=True)
    displayModel.data.materials[0] = displayMaterial
    bpy.data.materials.remove(previewMaterial)

    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == 'VIEW_3D':
                view = area.spaces.active.region_3d
                view.view_location = (0.0, 0.0, 0.0)
                view.view_distance = 0.8
                view.view_rotation = camera.rotation_euler.to_quaternion()


material, image = createMaterial()
displayModel = createDisplayModel(material)
collider = createCollider()

if len(displayModel.data.vertices) > 200:
    raise RuntimeError('表示用モデルのBlender頂点数が上限を超えています。')

exportObject(displayModel)
exportObject(collider)
collider.hide_set(True)
setupPreview(displayModel, image)
bpy.context.view_layer.objects.active = displayModel
bpy.ops.object.select_all(action='DESELECT')
displayModel.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(AUTHORING / 'missing_woman_notice_v01.blend'), relative_remap=False)

print('Display model Blender vertices:', len(displayModel.data.vertices))
print('Collision Blender vertices:', len(collider.data.vertices))
