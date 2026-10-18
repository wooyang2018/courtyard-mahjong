"""Run in UnrealEditor-Cmd with -run=pythonscript -script=<this file>."""
import unreal, os, json, wave, struct, math, random, shutil
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.EditorAssetLibrary
for folder in ['Meshes','Materials','Audio','UI','Faces']:
    lib.make_directory('/Game/Mahjong/'+folder)
font_dir=os.path.join(ROOT,'Content','Fonts');os.makedirs(font_dir,exist_ok=True)
for filename in ['DroidSansFallback.ttf','DroidSans.tps']:
    shutil.copyfile(os.path.join(unreal.Paths.engine_content_dir(),'Slate','Fonts',filename),os.path.join(font_dir,filename))
shutil.copyfile(os.path.join(unreal.Paths.engine_dir(),'Source','ThirdParty','Licenses','AndroidOpenSourceProject_License.txt'),os.path.join(font_dir,'LICENSE.txt'))

materials={
 'Ivory_Ceramic':((.88,.84,.68),.22,0), 'Bamboo_Jade':((.018,.14,.09),.29,0),
 'Cobalt_Inlay':((.015,.07,.19),.29,0), 'Vermilion_Inlay':((.46,.018,.012),.29,0),
 'Green_Inlay':((.015,.22,.07),.29,0),'Brushed_Brass':((.54,.31,.085),.27,.65),
 'Smoked_Walnut':((.055,.026,.015),.3,0),'Deep_Teal_Felt':((.018,.11,.075),.96,0)
}
made={}
for name,(color,rough,metal) in materials.items():
    path='/Game/Mahjong/Materials/'+name
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,'/Game/Mahjong/Materials',unreal.Material,unreal.MaterialFactoryNew())
    unreal.MaterialEditingLibrary.delete_all_material_expressions(mat)
    rgb=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector)
    rgb.set_editor_property('constant',unreal.LinearColor(*color,1))
    unreal.MaterialEditingLibrary.connect_material_property(rgb,'',unreal.MaterialProperty.MP_BASE_COLOR)
    for prop,val in [(unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_METALLIC,metal)]:
        node=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionConstant)
        node.set_editor_property('r',val);unreal.MaterialEditingLibrary.connect_material_property(node,'',prop)
    unreal.MaterialEditingLibrary.recompile_material(mat);lib.save_loaded_asset(mat);made[name]=mat

report={}
for i in range(21):
    name=f'Face{i:02d}';path='/Game/Mahjong/Faces/'+name
    if not lib.does_asset_exist(path):
        task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt','Faces',name+'.png');task.destination_path='/Game/Mahjong/Faces';task.automated=True;task.save=True;tools.import_asset_tasks([task])
    texture=lib.load_asset(path);texture.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI);texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    lib.save_loaded_asset(texture)
for name in [f'Tile{i:02d}' for i in range(21)]+['TileBack','Table','Dice']:
    path='/Game/Mahjong/Meshes/'+name
    if not lib.does_asset_exist(path):
        task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt',name+'.fbx');task.destination_path='/Game/Mahjong/Meshes';task.destination_name=name;task.automated=True;task.save=True;task.replace_existing=True
        task.factory=unreal.FbxFactory()
        options=unreal.FbxImportUI();options.import_mesh=True;options.import_materials=False;options.import_textures=False;options.import_as_skeletal=False
        options.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;options.automated_import_should_detect_type=False
        options.static_mesh_import_data.combine_meshes=True;options.static_mesh_import_data.generate_lightmap_u_vs=True
        options.static_mesh_import_data.auto_generate_collision=False
        task.options=options;tools.import_asset_tasks([task])
    mesh=lib.load_asset(path)
    if not mesh:raise RuntimeError('Missing imported mesh '+name)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        slotname=str(slot.material_slot_name)
        match=next((m for m in made if m in slotname),None)
        if match:mesh.set_material(i,made[match])
        else:raise RuntimeError('Unknown material '+slotname+' on '+name)
    lib.save_loaded_asset(mesh)
    box=mesh.get_bounds();report[name]={'size_cm':[box.box_extent.x*2,box.box_extent.y*2,box.box_extent.z*2],'slots':len(mesh.get_editor_property('static_materials'))}

# Original short ceramic tap, deterministic synthesis; no third-party sound samples.
wavpath=os.path.join(ROOT,'SourceArt','TileClick.wav');rng=random.Random(101)
with wave.open(wavpath,'wb') as f:
    f.setnchannels(1);f.setsampwidth(2);f.setframerate(44100)
    samples=[]
    for i in range(4410):
        t=i/44100;env=math.exp(-t*65);v=(.47*math.sin(2*math.pi*2100*t)+.23*math.sin(2*math.pi*3480*t)+.14*(rng.random()*2-1))*env
        samples.append(struct.pack('<h',int(max(-1,min(1,v))*24000)))
    f.writeframes(b''.join(samples))
task=unreal.AssetImportTask();task.filename=wavpath;task.destination_path='/Game/Mahjong/Audio';task.automated=True;task.replace_existing=True;task.save=True;tools.import_asset_tasks([task])

if not lib.does_asset_exist('/Game/Mahjong/UI/WBP_Table'):
    factory=unreal.WidgetBlueprintFactory();factory.set_editor_property('parent_class',unreal.load_class(None,'/Script/QuanDaJiaoTi.GameBoardWidget'))
    bp=tools.create_asset('WBP_Table','/Game/Mahjong/UI',unreal.WidgetBlueprint,factory)
    if not bp:raise RuntimeError('Widget blueprint creation failed')
    lib.save_loaded_asset(bp)
if not lib.does_asset_exist('/Game/Mahjong/BP_MahjongGame'):
    factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.load_class(None,'/Script/QuanDaJiaoTi.MahjongGameMode'))
    bp=tools.create_asset('BP_MahjongGame','/Game/Mahjong',unreal.Blueprint,factory);lib.save_loaded_asset(bp)
editor=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if not lib.does_asset_exist('/Game/Maps/Table'):
    if not editor.new_level('/Game/Maps/Table'):raise RuntimeError('Map creation failed')
    editor.save_current_level()
lib.save_directory('/Game/Mahjong',only_if_is_dirty=False,recursive=True)
os.makedirs(os.path.join(ROOT,'Tests','Evidence'),exist_ok=True)
with open(os.path.join(ROOT,'Tests','Evidence','import-report.json'),'w',encoding='utf-8') as f:json.dump(report,f,indent=2)
unreal.log('MAHJONG_IMPORT_COMPLETE')
