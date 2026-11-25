import unreal
import json
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
print(json.dumps({'map':world.get_path_name(),'pie':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]}))
bp=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
print('GRAPHS',unreal.BlueprintEditorLibrary.list_graph_names(bp))
print('INPUT_PARAMETER_API',unreal.BlueprintGraphEditor.add_graph_input_parameter.__doc__)
print('REMOVE_FUNCTION_API',unreal.BlueprintEditorLibrary.remove_function_graph.__doc__)
