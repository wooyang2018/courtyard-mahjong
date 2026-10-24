"""Import the original salon assets and shared surface materials with UE Python."""
import unreal,os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
lib.make_directory('/Game/Mahjong/Surfaces')
textures={}
for name in ['FeltWeave','WalnutGrain']:
    task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt','Textures',name+'.png');task.destination_path='/Game/Mahjong/Surfaces';task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True;tools.import_asset_tasks([task]);textures[name]=lib.load_asset('/Game/Mahjong/Surfaces/'+name)
palette={
 'Smoked_Walnut':((.065,.031,.016),.31,0,'WalnutGrain',5),
 'Deep_Teal_Felt':((.015,.065,.047),.94,0,'FeltWeave',24),
 'Brushed_Brass':((.43,.27,.10),.34,.72,None,1),
 'Room_Slate':((.004,.006,.009),.78,0,None,1),
 'Chair_Leather':((.065,.028,.020),.52,0,None,1),
 'Room_Leaves':((.015,.065,.032),.62,0,None,1),
 'Warm_Lamp':((.65,.35,.09),.58,0,None,1)
}
made={}
for name,(color,rough,metal,texture,scale) in palette.items():
    path='/Game/Mahjong/Materials/'+name
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,'/Game/Mahjong/Materials',unreal.Material,unreal.MaterialFactoryNew())
    edit=unreal.MaterialEditingLibrary;edit.delete_all_material_expressions(mat)
    rgb=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector);rgb.set_editor_property('constant',unreal.LinearColor(*color,1))
    if texture:
        uv=edit.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate);uv.set_editor_property('u_tiling',scale);uv.set_editor_property('v_tiling',scale)
        tex=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample);tex.set_editor_property('texture',textures[texture]);edit.connect_material_expressions(uv,'',tex,'Coordinates')
        mul=edit.create_material_expression(mat,unreal.MaterialExpressionMultiply);edit.connect_material_expressions(rgb,'',mul,'A');edit.connect_material_expressions(tex,'RGB',mul,'B');edit.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    else:edit.connect_material_property(rgb,'',unreal.MaterialProperty.MP_BASE_COLOR)
    for prop,val in [(unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_METALLIC,metal)]:
        node=edit.create_material_expression(mat,unreal.MaterialExpressionConstant);node.set_editor_property('r',val);edit.connect_material_property(node,'',prop)
    if name=='Warm_Lamp':edit.connect_material_property(rgb,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat);lib.save_loaded_asset(mat);made[name]=mat
for name in ['SalonTable','SalonRoom']:
    task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'SourceArt',name+'.fbx');task.destination_path='/Game/Mahjong/Meshes';task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True;task.factory=unreal.FbxFactory()
    options=unreal.FbxImportUI();options.import_mesh=True;options.import_materials=False;options.import_textures=False;options.import_as_skeletal=False;options.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;options.automated_import_should_detect_type=False;options.static_mesh_import_data.combine_meshes=True;options.static_mesh_import_data.auto_generate_collision=False;task.options=options;tools.import_asset_tasks([task])
    mesh=lib.load_asset('/Game/Mahjong/Meshes/'+name)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        match=next((m for m in made if m in str(slot.material_slot_name)),None)
        if not match:raise RuntimeError('Unmapped salon material '+str(slot.material_slot_name))
        mesh.set_material(i,made[match])
    lib.save_loaded_asset(mesh)
    bounds=mesh.get_bounds();unreal.log('SALON_IMPORTED '+name+' extent='+str(bounds.box_extent))
unreal.log('SALON_IMPORT_COMPLETE')
