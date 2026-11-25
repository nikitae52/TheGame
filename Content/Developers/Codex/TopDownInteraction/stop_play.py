import unreal
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if levels.is_in_play_in_editor():
    levels.editor_request_end_play()
    print('Stopped Play to adjust interaction ranges.')
