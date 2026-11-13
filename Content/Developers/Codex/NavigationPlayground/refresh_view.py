import unreal
print({n:str(getattr(unreal.LevelEditorSubsystem,n).__doc__) for n in dir(unreal.LevelEditorSubsystem) if any(s in n for s in ('realtime','viewport'))})
print({n:str(getattr(unreal.EditorLevelLibrary,n).__doc__) for n in dir(unreal.EditorLevelLibrary) if any(s in n for s in ('pilot','invalidate'))})
print('capture done:',_nav_playground_capture.is_task_done() if globals().get('_nav_playground_capture') else None)
unreal.EditorLevelLibrary.editor_invalidate_viewports()
