"""Original room, table engraving and tileable surfaces. Run in background Blender."""
import bpy,bmesh,math,os,random
from mathutils import Vector
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT=os.path.join(ROOT,'SourceArt');TEX=os.path.join(OUT,'Textures');os.makedirs(TEX,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT,'Mahjong.blend'))
def material(name,color,rough=.65,metal=0):
    m=bpy.data.materials.get(name) or bpy.data.materials.new(name);m.use_nodes=True
    p=next((n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None)
    if p is None:
        p=m.node_tree.nodes.new('ShaderNodeBsdfPrincipled');out=next((n for n in m.node_tree.nodes if n.type=='OUTPUT_MATERIAL'),None) or m.node_tree.nodes.new('ShaderNodeOutputMaterial');m.node_tree.links.new(p.outputs['BSDF'],out.inputs['Surface'])
    p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
    return m
wood=material('Smoked_Walnut',(.055,.025,.012),.32)
felt=material('Deep_Teal_Felt',(.012,.055,.041),.94)
gold=material('Brushed_Brass',(.42,.26,.09),.34,.72)
slate=material('Room_Slate',(.004,.006,.009),.82)
leather=material('Chair_Leather',(.065,.029,.023),.52)
leafmat=material('Room_Leaves',(.018,.055,.030),.6)
lampmat=material('Warm_Lamp',(.70,.38,.10),.55)
def cube(name,dim,loc,mat,bevel=.5):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc);o=bpy.context.object;o.name=name;o.dimensions=dim;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(mat)
    if bevel:
        m=o.modifiers.new('Soft_edges','BEVEL');m.width=bevel;m.segments=3;bpy.ops.object.modifier_apply(modifier=m.name)
        m=o.modifiers.new('Weighted_normals','WEIGHTED_NORMAL');bpy.ops.object.modifier_apply(modifier=m.name)
    return o
def cylinder(name,radius,depth,loc,mat):
    bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=radius,depth=depth,location=loc);o=bpy.context.object;o.name=name;o.data.materials.append(mat)
    return o
def export(name,parts):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();o=parts[0];o.name=name
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT,name+'.fbx'),use_selection=True,global_scale=.01,apply_unit_scale=True,object_types={'MESH'},add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z')
    return o
table=bpy.data.objects['Table'];table.location=(0,0,0)
bm=bmesh.new();bm.from_mesh(table.data)
to_remove=[v for v in bm.verts if abs(v.co.x)<15 and abs(v.co.y)<12 and v.co.z>4.70]
bmesh.ops.delete(bm,geom=to_remove,context='VERTS');bm.to_mesh(table.data);bm.free()
parts=[table]
bpy.ops.mesh.primitive_torus_add(major_radius=9,minor_radius=.035,major_segments=96,minor_segments=8,location=(0,-13,4.82));ring=bpy.context.object;ring.data.materials.append(gold);parts.append(ring)
font=bpy.data.fonts.load('C:/Windows/Fonts/msyhbd.ttc')
for body,size,y in [('拳打脚踢',2.3,-13),('孝感 · 随州',.95,-9.5)]:
    bpy.ops.object.text_add(location=(0,y,4.85));o=bpy.context.object;o.rotation_euler.z=math.pi;o.data.body=body;o.data.align_x='CENTER';o.data.align_y='CENTER';o.data.size=size;o.data.extrude=.003;o.data.font=font;o.data.materials.append(gold);bpy.ops.object.convert(target='MESH');parts.append(bpy.context.object)
table=export('SalonTable',parts)
room=[]
room.append(cube('Continuous_slate_floor',(500,500,1.2),(0,0,-76),slate,.35))
for x in [-62,62]:
    for y in [-46,46]:room.append(cube('Table_leg',(6,6,65),(x,y,-42),wood,.9))
for side in [-1,1]:
    room.append(cube('Leather_seat',(34,40,6),(side*104,-3,-34),leather,3))
    room.append(cube('Chair_back',(6,40,34),(side*120,-3,-16),wood,2))
    room.append(cube('Back_cushion',(2,33,24),(side*116,-3,-14),leather,1.5))
    for dx in [-12,12]:
        for y in [-17,11]:room.append(cube('Chair_leg',(3,3,35),(side*104+dx,y,-56),wood,.6))
room.append(cylinder('Lamp_base',9,2,(94,66,-74),gold));room.append(cylinder('Lamp_stem',.9,85,(94,66,-31),gold))
bpy.ops.mesh.primitive_cone_add(vertices=64,radius1=12,radius2=6,depth=15,location=(94,66,16));o=bpy.context.object;o.data.materials.append(lampmat);room.append(o)
room.append(cylinder('Plant_pot',10,17,(-99,81,-66),slate))
rng=random.Random(20261024)
for i in range(15):
    a=i*2.39996;h=24+rng.random()*34;room.append(cylinder('Plant_stem',.22,h,(-99,81,-58+h/2),gold))
    o=cube('Plant_leaf',(2.5,18,.35),(-99+math.sin(a)*7,81+math.cos(a)*7,-58+h),leafmat,1);o.rotation_euler=(.25+rng.random()*.4,0,a);room.append(o)
export('SalonRoom',room)
for name in ['FeltWeave','WalnutGrain']:
    image=bpy.data.images.new(name,width=256,height=256);pixels=[];rng=random.Random(20261024)
    for y in range(256):
        for x in range(256):
            if name=='FeltWeave':v=.72+.045*math.sin(x*math.pi)+.055*((x+y)%2)+.025*rng.random()
            else:v=.72+.075*math.sin(x*.32+math.sin(y*.024)*2)+.03*math.sin(x*1.7+math.sin(y*.049))+.012*rng.random()
            pixels.extend((v,v,v,1))
    image.pixels=pixels;image.filepath_raw=os.path.join(TEX,name+'.png');image.file_format='PNG';image.save();image.pack()
for f in list(bpy.data.fonts):
    if f.users==0:bpy.data.fonts.remove(f)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Salon.blend'))
print('SALON_ART_COMPLETE')
