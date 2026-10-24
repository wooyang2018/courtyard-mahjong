"""Replace just the tile family; preserve salon, table, map, UI and rule assets."""
import unreal,os,json
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;edit=unreal.MaterialEditingLibrary
palette={'Classic_Ivory':((.94,.925,.86),.27),'Classic_Jade':((.008,.10,.06),.32),
 'Classic_Ink':((.009,.028,.055),.40),'Classic_Red':((.62,.013,.022),.38),'Classic_Green':((.004,.11,.035),.40)}
made={}
for name,(rgb,rough) in palette.items():
    path='/Game/Mahjong/Materials/'+name
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,'/Game/Mahjong/Materials',unreal.Material,unreal.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    color=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector);color.set_editor_property('constant',unreal.LinearColor(*rgb,1));edit.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
    r=edit.create_material_expression(mat,unreal.MaterialExpressionConstant);r.set_editor_property('r',rough);edit.connect_material_property(r,'',unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(mat);lib.save_loaded_asset(mat);made[name]=mat
report={}
for name in [f'Tile{i:02d}' for i in range(21)]+['TileBack']:
    task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt','Classic',name+'.fbx');task.destination_path='/Game/Mahjong/Meshes';task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True;task.factory=unreal.FbxFactory()
    ui=unreal.FbxImportUI();ui.import_mesh=True;ui.import_materials=False;ui.import_textures=False;ui.import_as_skeletal=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.automated_import_should_detect_type=False;ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.auto_generate_collision=False;task.options=ui
    tools.import_asset_tasks([task]);mesh=lib.load_asset('/Game/Mahjong/Meshes/'+name)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=next((k for k in made if k in str(slot.material_slot_name)),None)
        if key is None:raise RuntimeError('Unexpected tile slot '+str(slot.material_slot_name))
        mesh.set_material(i,made[key])
    lib.save_loaded_asset(mesh);b=mesh.get_bounds();report[name]={'size_cm':[b.box_extent.x*2,b.box_extent.y*2,b.box_extent.z*2],'materials':[str(s.material_interface.get_path_name()) for s in mesh.get_editor_property('static_materials')]}
for i in range(21):
    name=f'Face{i:02d}';task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt','Faces',name+'.png');task.destination_path='/Game/Mahjong/Faces';task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True;tools.import_asset_tasks([task])
    tex=lib.load_asset('/Game/Mahjong/Faces/'+name);tex.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI);tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON);tex.set_editor_property('srgb',True);lib.save_loaded_asset(tex)
    report[name]={'width':tex.blueprint_get_size_x(),'height':tex.blueprint_get_size_y()}
with open(os.path.join(ROOT,'Tests','Evidence','classic-import.json'),'w',encoding='utf-8') as f:json.dump(report,f,indent=2)
unreal.log('CLASSIC_IMPORT_COMPLETE')
