"""Original classic Chinese tile family, modelled in Blender; no reference images shipped."""
import bpy,os,math,json
from mathutils import Vector
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT=os.path.join(ROOT,'SourceArt');FACES=os.path.join(OUT,'Faces');os.makedirs(FACES,exist_ok=True)
EXPORT=os.path.join(OUT,'Classic');os.makedirs(EXPORT,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
def mat(name,color,rough=.32):
    m=bpy.data.materials.new(name);m.diffuse_color=(*color,1);m.use_nodes=True
    p=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough
    return m
ivory=mat('Classic_Ivory',(.94,.925,.86),.27)
back=mat('Classic_Jade',(.008,.10,.06),.32)
blue=mat('Classic_Ink',(.009,.028,.055),.40)
red=mat('Classic_Red',(.62,.013,.022),.38)
green=mat('Classic_Green',(.004,.11,.035),.40)
def cube(name,size,loc,material,bevel=.08):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc);o=bpy.context.object;o.name=name;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(material)
    if bevel:
        b=o.modifiers.new('Soft_edge','BEVEL');b.width=bevel;b.segments=4;bpy.ops.object.modifier_apply(modifier=b.name)
        b=o.modifiers.new('Face_normals','WEIGHTED_NORMAL');bpy.ops.object.modifier_apply(modifier=b.name)
    return o
def stroke(points,width,material,closed=False):
    c=bpy.data.curves.new('Ink_path','CURVE');c.dimensions='3D';c.resolution_u=12;c.bevel_depth=width;c.bevel_resolution=2
    s=c.splines.new('BEZIER');s.bezier_points.add(len(points)-1)
    for p,xy in zip(s.bezier_points,points):p.co=(*xy,2.039);p.handle_left_type=p.handle_right_type='AUTO'
    s.use_cyclic_u=closed;o=bpy.data.objects.new('Inlay',c);scene.collection.objects.link(o);o.data.materials.append(material)
    bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.convert(target='MESH');o.select_set(False);return o
def disc(x,y,r,material,z=2.055):
    bpy.ops.mesh.primitive_cylinder_add(vertices=40,radius=r,depth=.018,location=(x,y,z));o=bpy.context.object;o.data.materials.append(material);return o
def ring(x,y,r,width,material):
    points=[(x+r*math.cos(a*math.tau/48),y+r*math.sin(a*math.tau/48)) for a in range(48)]
    return stroke(points,width,material,True)
def polygon(points,material,z=2.049,smooth=False):
    if smooth:
        c=bpy.data.curves.new('Bird_outline','CURVE');c.dimensions='2D';c.fill_mode='BOTH';c.resolution_u=16
        s=c.splines.new('BEZIER');s.bezier_points.add(len(points)-1);s.use_cyclic_u=True
        for p,xy in zip(s.bezier_points,points):p.co=(*xy,0);p.handle_left_type=p.handle_right_type='AUTO'
        o=bpy.data.objects.new('Bird_outline',c);o.location.z=z;scene.collection.objects.link(o);o.data.materials.append(material)
        bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.convert(target='MESH');o.select_set(False);return o
    mesh=bpy.data.meshes.new('Inlay_shape');mesh.from_pydata([(x,y,z) for x,y in points],[],[list(range(len(points)))]);mesh.update()
    o=bpy.data.objects.new('Inlay_shape',mesh);scene.collection.objects.link(o);o.data.materials.append(material);return o
positions={1:[(0,0)],2:[(-.66,1.04),(.66,-1.04)],3:[(-.68,1.16),(0,0),(.68,-1.16)],
 4:[(-.68,1.05),(.68,1.05),(-.68,-1.05),(.68,-1.05)],
 5:[(-.70,1.12),(.70,1.12),(0,0),(-.70,-1.12),(.70,-1.12)],
 6:[(x,y) for y in [1.14,0,-1.14] for x in [-.70,.70]],
 7:[(-.72,1.32),(0,.97),(.72,.62),(-.70,-.25),(.70,-.25),(-.70,-1.27),(.70,-1.27)],
 8:[(x,y) for y in [1.38,.46,-.46,-1.38] for x in [-.70,.70]],
 9:[(x,y) for y in [1.25,0,-1.25] for x in [-.90,0,.90]]}
font=bpy.data.fonts.load('C:/Windows/Fonts/simkai.ttf')
tiles=[]
for t in range(22):
    parts=[cube('Porcelain',(3.2,4.25,1.60),(0,0,1.22),ivory,.20),cube('Jade_base',(3.19,4.24,.59),(0,0,.295),back,.18)]
    if t==21:
        parts.append(cube('Back_cap',(3.18,4.23,.22),(0,0,1.93),back,.17))
    elif t<9:
        n=t+1
        if n==1:
            parts += [ring(0,0,1.02,.085,green),ring(0,0,.80,.055,red),ring(0,0,.38,.085,red),disc(0,0,.15,blue)]
            for i in range(8):
                a=i*math.tau/8
                parts.append(stroke([(.47*math.cos(a-.13),.47*math.sin(a-.13)),(.67*math.cos(a),.67*math.sin(a)),(.47*math.cos(a+.13),.47*math.sin(a+.13))],.055,red))
        else:
            for i,(x,y) in enumerate(positions[n]):
                color=red if (n==5 and i==2) or (n==7 and i<3) or (n==3 and i==1) else blue
                radius=.31 if n in [7,9] else .35
                parts += [ring(x,y,radius,.075,color),disc(x,y,.075,color)]
    elif t<18:
        n=t-8
        if n==1:
            # Flat, layered curved inlay, not cylinders or overlapping coplanar faces.
            parts.append(polygon([(-.04,-.20),(-.43,-.64),(-.82,-1.40),(-.38,-1.10),(.22,-.32)],green,2.043,True))
            parts.append(polygon([(.10,-.15),(.32,-.67),(.06,-1.53),(.48,-1.06),(.47,-.44)],blue,2.045,True))
            parts.append(polygon([(.31,-.08),(.70,-.55),(.83,-1.14),(.46,-.77),(.10,-.22)],green,2.047,True))
            parts.append(polygon([(-.38,.24),(-.28,.64),(.08,.68),(.50,.30),(.42,-.20),(.06,-.40),(-.30,-.21)],green,2.055,True))
            parts.append(polygon([(-.40,.87),(-.43,.57),(-.18,.31),(.16,.31),(.25,.56),(.01,.80),(-.08,1.01)],green,2.060,True))
            parts.append(disc(-.29,1.03,.245,green,2.065));parts.append(disc(-.36,1.08,.044,blue,2.082))
            parts.append(polygon([(-.51,1.07),(-.86,.95),(-.49,.90)],red,2.078))
            parts.append(polygon([(-.15,.35),(.10,.48),(.36,.23),(.17,-.11),(-.13,-.14)],blue,2.080,True))
            parts.append(polygon([(-.08,.20),(.09,.27),(.24,.11),(.06,.03)],ivory,2.083,True))
            for x in [-.10,.20]:parts.append(stroke([(x,-.24),(x+.09,-.55),(x+.29,-.55)],.035,red))
        else:
            for i,(x,y) in enumerate(positions[n]):
                color=red if n in [5,7,9] and i< (3 if n in [7,9] else 1) else green
                h=.64 if n in [7,8] else .79
                parts.append(cube('Bamboo_stalk',(.27,h,.035),(x,y,2.039),color,.10))
                for dy in [-h*.32,h*.32]:parts.append(cube('Bamboo_node',(.34,.085,.025),(x,y+dy,2.057),color,.035))
                parts.append(cube('Bamboo_cut',(.13,.035,.015),(x,y,2.061),ivory,.01))
    elif t<20:
        bpy.ops.object.text_add(location=(0,-.03,2.027));o=bpy.context.object;o.data.body='中' if t==18 else '發';o.data.font=font;o.data.align_x='CENTER';o.data.align_y='CENTER';o.data.size=3.22;o.data.extrude=.014;o.data.materials.append(red if t==18 else green)
        bpy.ops.object.convert(target='MESH');parts.append(bpy.context.object)
    else:
        for w,h,thick in [(1.10,1.49,.13),(.88,1.27,.045)]:
            for x in [-w,w]:parts.append(cube('White_dragon_side',(thick,h*2,.022),(x,0,2.043),blue,.018))
            for y in [-h,h]:parts.append(cube('White_dragon_end',(w*2,thick,.022),(0,y,2.043),blue,.018))
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();o=parts[0];o.name='TileBack' if t==21 else f'Tile{t:02d}'
    scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.export_scene.fbx(filepath=os.path.join(EXPORT,o.name+'.fbx'),use_selection=True,global_scale=.01,apply_unit_scale=True,object_types={'MESH'},add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z')
    tiles.append(o);o.hide_render=True
# Independent, color-neutral studio for UI tiles. Front is up, bottom edge shows physical thickness.
scene.world=bpy.data.worlds.new('Tile_studio');scene.world.use_nodes=True;scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.78,.82,.86,1);scene.world.node_tree.nodes['Background'].inputs[1].default_value=.7
for loc,power,size in [((-3,4,9),650,8),((4,-2,7),230,7)]:
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.rotation_euler=(Vector((0,0,1))-o.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(0,-5.0,26));camera=bpy.context.object;camera.rotation_euler=(Vector((0,0,1))-camera.location).to_track_quat('-Z','Y').to_euler();camera.data.type='ORTHO';camera.data.ortho_scale=4.98;scene.camera=camera
scene.render.engine='BLENDER_EEVEE';scene.render.resolution_x=256;scene.render.resolution_y=352;scene.render.resolution_percentage=100;scene.render.film_transparent=True
scene.view_settings.view_transform='Standard';scene.view_settings.look='None';scene.view_settings.exposure=-.5
scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGBA'
for f in list(bpy.data.fonts):
    if f.users==0:bpy.data.fonts.remove(f)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'ClassicTiles.blend'))
for i,o in enumerate(tiles[:21]):
    o.hide_render=False;scene.render.filepath=os.path.join(FACES,f'Face{i:02d}.png');bpy.ops.render.render(write_still=True);o.hide_render=True
with open(os.path.join(OUT,'classic-tiles.json'),'w',encoding='utf-8') as f:json.dump({o.name:{'size_cm':list(o.dimensions),'vertices':len(o.data.vertices)} for o in tiles},f,indent=2)
print('CLASSIC_TILES_COMPLETE')
