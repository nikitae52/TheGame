import unreal

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
path = '/Game/Prototype/Interaction/M_NPCHover'
assert not unreal.EditorAssetLibrary.does_asset_exist(path), 'Already created'
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_NPCHover', '/Game/Prototype/Interaction', unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
lib = unreal.MaterialEditingLibrary
color = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
color.set_editor_property('constant', unreal.LinearColor(2.5, 1.5, 0.15, 1))
fresnel = lib.create_material_expression(mat, unreal.MaterialExpressionFresnel, -400, 180)
fresnel.set_editor_property('exponent', 2.0)
fresnel.set_editor_property('base_reflect_fraction', 0.12)
multiply = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 0)
lib.connect_material_expressions(color, '', multiply, 'A')
lib.connect_material_expressions(fresnel, '', multiply, 'B')
lib.connect_material_property(multiply, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
opacity = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -100, 180)
opacity.set_editor_property('r', 0.65)
lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
print('Created additive gold NPC hover overlay with skeletal mesh support.')
