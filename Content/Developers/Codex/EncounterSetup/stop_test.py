import unreal
if globals().get('_enc_test_handle'):
    unreal.unregister_slate_post_tick_callback(_enc_test_handle)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
print('Previous PIE test stopped')
