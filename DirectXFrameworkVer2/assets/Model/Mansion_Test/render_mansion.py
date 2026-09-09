import bpy
from pathlib import Path
P=Path(__file__).resolve().parent
s=bpy.data.scenes['Mansion_Test']; bpy.context.window.scene=s
s.render.image_settings.file_format='PNG'
# Plan-only cutaway removes lintels so door apertures can be read from above.
lintels=[o for o in s.objects if o.name.startswith('GEO_DoorFrameTop_') or (o.name.startswith('GEO_Wall_') and o.location.z-o.dimensions.z/2>2.29)]
for o in lintels:o.hide_render=True
s.camera=bpy.data.objects['PREVIEW_Plan']; s.render.filepath=str(P/'preview_plan.png')
bpy.ops.render.render(write_still=True)
for o in lintels:o.hide_render=False
bpy.data.collections['05_GUIDES'].hide_render=True
s.camera=bpy.data.objects['PREVIEW_Overview']; s.render.filepath=str(P/'preview_overview.png')
bpy.ops.render.render(write_still=True)
