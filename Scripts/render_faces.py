"""Render the actual Blender source meshes as transparent UMG hand tiles."""
import bpy,os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
classic=os.path.join(ROOT,'SourceArt','ClassicTiles.blend')
use_classic=os.path.isfile(classic)
bpy.ops.wm.open_mainfile(filepath=classic if use_classic else os.path.join(ROOT,'SourceArt','Mahjong.blend'))
scene=bpy.context.scene
for obj in scene.objects:
    if obj.type=='MESH':obj.hide_render=True
if not use_classic:
    camera=scene.camera;camera.location=(0,-1.5,30);camera.rotation_euler=(0.05,0,0);camera.data.ortho_scale=4.95
    scene.render.resolution_x=160;scene.render.resolution_y=220;scene.render.resolution_percentage=100
scene.render.film_transparent=True
out=os.path.join(ROOT,'SourceArt','Faces');os.makedirs(out,exist_ok=True)
for i in range(21):
    obj=bpy.data.objects[f'Tile{i:02d}'];obj.location=(0,0,0);obj.hide_render=False
    scene.render.filepath=os.path.join(out,f'Face{i:02d}.png');bpy.ops.render.render(write_still=True)
    obj.hide_render=True
print('MAHJONG_FACE_RENDER_COMPLETE')
