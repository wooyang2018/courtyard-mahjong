"""Original procedural source art. Run with Blender --background --python.
Coordinates are centimeters; FBX global_scale=.01 preserves centimeter sizes in UE.
No external models, downloaded textures, or generated image services are used.
"""
import bpy, math, os, json
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'SourceArt')
os.makedirs(OUT, exist_ok=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.name = 'Mahjong_Original_Source'

def material(name, color, roughness=.35, metallic=0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    p.inputs['Base Color'].default_value = (*color, 1)
    p.inputs['Roughness'].default_value = roughness
    p.inputs['Metallic'].default_value = metallic
    return m

ivory = material('Ivory_Ceramic', (.88,.84,.68), .22)
jade = material('Bamboo_Jade', (.018,.14,.09), .29)
navy = material('Cobalt_Inlay', (.015,.07,.19), .29)
red = material('Vermilion_Inlay', (.46,.018,.012), .29)
green = material('Green_Inlay', (.015,.22,.07), .29)
gold = material('Brushed_Brass', (.54,.31,.085), .27,.65)
wood = material('Smoked_Walnut', (.055,.026,.015), .3)
felt = material('Deep_Teal_Felt', (.018,.11,.075), .96)
# Fine original procedural felt; no downloaded textures.
nodes = felt.node_tree.nodes
noise = nodes.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=180
bump = nodes.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.15;bump.inputs['Distance'].default_value=.04
felt.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
felt.node_tree.links.new(bump.outputs['Normal'],next(n for n in nodes if n.type=='BSDF_PRINCIPLED').inputs['Normal'])

def cube(name, size, loc, mat, bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o=bpy.context.object;o.name=name;o.dimensions=size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.data.materials.append(mat)
    if bevel:
        mod=o.modifiers.new('Hand_finished_edges','BEVEL');mod.width=bevel;mod.segments=3
        bpy.ops.object.modifier_apply(modifier=mod.name)
        mod=o.modifiers.new('Weighted_normals','WEIGHTED_NORMAL')
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return o

def dot(x,y,r,mat):
    bpy.ops.mesh.primitive_cylinder_add(vertices=24,radius=r,depth=.055,location=(x,y,1.82))
    o=bpy.context.object;o.data.materials.append(mat)
    for f in o.data.polygons: f.use_smooth=len(f.vertices)==4
    return o

font_path='C:/Windows/Fonts/msyhbd.ttc'
font=bpy.data.fonts.load(font_path) if os.path.isfile(font_path) else None
def glyph(char,mat):
    bpy.ops.object.text_add(location=(0,0,1.82))
    o=bpy.context.object;o.data.body=char;o.data.align_x='CENTER';o.data.align_y='CENTER';o.data.size=2.4;o.data.extrude=.025
    if font:o.data.font=font
    o.data.materials.append(mat)
    bpy.ops.object.convert(target='MESH')
    return bpy.context.object

def join_export(name, objects):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join();o=bpy.context.object;o.name=name
    scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT,name+'.fbx'),use_selection=True,global_scale=.01,apply_unit_scale=True,object_types={'MESH'},add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z')
    return o

positions={
1:[(0,0)],2:[(-.65,.95),(.65,-.95)],3:[(-.65,1.05),(0,0),(.65,-1.05)],
4:[(-.65,.95),(.65,.95),(-.65,-.95),(.65,-.95)],
5:[(-.65,1.05),(.65,1.05),(0,0),(-.65,-1.05),(.65,-1.05)],
6:[(x,y) for x in [-.65,.65] for y in [-1.1,0,1.1]],
7:[(-.65,1.25),(0,.85),(.65,.45),(-.65,-.35),(.65,-.35),(-.65,-1.25),(.65,-1.25)],
8:[(x,y) for x in [-.65,.65] for y in [-1.3,-.45,.45,1.3]],
9:[(x,y) for x in [-.85,0,.85] for y in [-1.2,0,1.2]]}

tiles=[]
for t in range(22):
    parts=[cube('Ceramic_body',(3.2,4.4,1.8),(0,0,.9),ivory,.22),cube('Jade_back',(3.12,4.32,.55),(0,0,.28),jade,.18)]
    if t==21:
        # Closed tile has a jade face and thin brass double frame.
        parts.append(cube('Back_face',(3.10,4.3,.14),(0,0,1.78),jade,.12))
        for x in [-1.05,1.05]:parts.append(cube('Back_frame',(0.045,3.35,.025),(x,0,1.865),gold,.01))
        for y in [-1.65,1.65]:parts.append(cube('Back_frame',(2.1,.045,.025),(0,y,1.865),gold,.01))
        parts.append(dot(0,0,.32,gold))
    elif t<9:
        n=t+1
        for i,(x,y) in enumerate(positions[n]):
            color=red if n==1 or (n==5 and i==2) else navy
            parts.append(dot(x,y,.29 if n>1 else .86,color))
            parts.append(dot(x,y,.12 if n>1 else .58,ivory))
            if n==1:parts.append(dot(x,y,.29,navy))
    elif t<18:
        n=t-8
        if n==1:
            # A stylized bamboo shoot: central stalk with paired lance-shaped leaves.
            parts.append(cube('Bamboo_stem',(.14,2.8,.06),(0,0,1.84),green,.06))
            for y in [-.9,-.2,.5]:
                for sign in [-1,1]:
                    leaf=cube('Bamboo_leaf',(.25,.95,.055),(sign*.38,y+.22,1.84),green,.12);leaf.rotation_euler.z=sign*-.7;parts.append(leaf)
        else:
            for i,(x,y) in enumerate(positions[n]):
                color=red if n in [5,7,9] and i==0 else green
                parts.append(cube('Bamboo',(.23,.64,.06),(x,y,1.84),color,.10))
                parts.append(cube('Bamboo_joint',(.30,.055,.065),(x,y,1.85),ivory,.015))
    else:
        if t==18:parts.append(glyph('中',red))
        elif t==19:parts.append(glyph('發',green))
        else:
            for x in [-.93,.93]:parts.append(cube('White_dragon_frame',(.14,2.9,.06),(x,0,1.84),navy,.04))
            for y in [-1.4,1.4]:parts.append(cube('White_dragon_frame',(1.86,.14,.06),(0,y,1.84),navy,.04))
    name='TileBack' if t==21 else f'Tile{t:02d}'
    tile=join_export(name,parts);tiles.append(tile)

# Editable original die with six pip faces. Opposite faces sum to seven.
parts=[cube('Dice_ivory',(3,3,3),(0,0,1.5),ivory,.3)]
for value,normal,center in [(1,(0,0,1),(0,0,3.01)),(6,(0,0,-1),(0,0,-.01)),(2,(0,1,0),(0,1.51,1.5)),(5,(0,-1,0),(0,-1.51,1.5)),(3,(1,0,0),(1.51,0,1.5)),(4,(-1,0,0),(-1.51,0,1.5))]:
    normal=Vector(normal);u=normal.cross(Vector((0,1,0)))
    if u.length<.1:u=normal.cross(Vector((0,0,1)))
    u.normalize();v=normal.cross(u)
    for x,y in positions[value]:
        location=Vector(center)+u*x*.65+v*y*.65
        bpy.ops.mesh.primitive_cylinder_add(vertices=20,radius=.17,depth=.04,location=location)
        obj=bpy.context.object;obj.rotation_euler=normal.to_track_quat('Z','Y').to_euler();obj.data.materials.append(red if value==1 else navy);parts.append(obj)
dice=join_export('Dice',parts);dice.location=(0,0,5)

parts=[cube('Walnut_table',(160,130,9),(0,0,0),wood,5),cube('Felt_inset',(145,115,1.0),(0,0,4.2),felt,4)]
for x in [-73.8,73.8]:parts.append(cube('Brass_rail',(.32,111,.18),(x,0,4.75),gold,.12))
for y in [-58.8,58.8]:parts.append(cube('Brass_rail',(142,.32,.18),(0,y,4.75),gold,.12))
# Quiet concentric center marks, placed below tiles.
for x in [-14,14]:parts.append(cube('Center_mark',(.10,21,.04),(x,0,4.75),gold,.02))
for y in [-10.5,10.5]:parts.append(cube('Center_mark',(28,.1,.04),(0,y,4.75),gold,.02))
table=join_export('Table',parts)
for i,tile in enumerate(tiles):tile.location=(-41+(i%7)*13,-25+(i//7)*16,5)

scene.world.color=(.055,.065,.06)
for loc,power,size in [((0,-80,180),220000,140),((100,80,100),150000,100)]:
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.rotation_euler=(Vector((0,0,0))-o.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(120,-160,190));camera=bpy.context.object;camera.rotation_euler=(Vector((0,0,0))-camera.location).to_track_quat('-Z','Y').to_euler();camera.data.type='ORTHO';camera.data.ortho_scale=205;scene.camera=camera
scene.render.engine='BLENDER_EEVEE';scene.render.resolution_x=1100;scene.render.resolution_y=850;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG';scene.render.filepath=os.path.join(OUT,'SourcePreview.png')
# The font is converted to original outline geometry; do not bundle proprietary font files.
for f in list(bpy.data.fonts):
    if f.users==0:bpy.data.fonts.remove(f)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Mahjong.blend'))
summary={o.name:{'vertices':len(o.data.vertices),'triangles':sum(len(p.vertices)-2 for p in o.data.polygons),'size_cm':list(o.dimensions)} for o in [*tiles,table,dice]}
with open(os.path.join(OUT,'mesh-report.json'),'w',encoding='utf-8') as f:json.dump(summary,f,indent=2)
bpy.ops.render.render(write_still=True)
print('MAHJONG_ART_COMPLETE',len(tiles),'tiles + table')
