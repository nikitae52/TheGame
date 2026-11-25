import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assets=[unreal.load_asset('/Game/Prototype/UI/ContextMenu/'+name) for name in ['WBP_RecruiterContextMenu','WBP_EnemyContextMenu']]
assert all(assets)
assert unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets(assets)
print('Opened independent recruiter and enemy Designers. Shared graphs: WBP_ContextMenuBase.')
