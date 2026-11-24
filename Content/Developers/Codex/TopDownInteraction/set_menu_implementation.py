"""Reversible editor-only implementation switch; preserves other controller settings."""
import unreal
mode=bool(globals().pop('_requested_context_menu_mode'))
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(), 'Stop Play first'
if mode: assert unreal.EditorAssetLibrary.does_asset_exist('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
lib=unreal.SubobjectDataBlueprintFunctionLibrary
camera=next(lib.get_object_for_blueprint(lib.get_data(h),bp) for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp) if isinstance(lib.get_object_for_blueprint(lib.get_data(h),bp),unreal.TGExplorationCameraComponent))
with unreal.ScopedEditorTransaction('Switch context-menu implementation'):
    bp.modify();camera.modify();camera.set_editor_property('bUseBlueprintContextMenu',mode)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert not any(unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors() for g in unreal.BlueprintEditorLibrary.list_graphs(bp))
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Context menu: '+('editable Widget Blueprint' if mode else 'preserved native C++ fallback'))
