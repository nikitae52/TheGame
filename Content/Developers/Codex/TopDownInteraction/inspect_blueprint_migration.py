import unreal
print('EDITOR_API', [x for x in dir(unreal.BlueprintEditorLibrary) if any(s in x for s in ['function', 'event', 'graph', 'variable'])])
print('GRAPH_API', [x for x in dir(unreal.BlueprintGraphEditor) if any(s in x for s in ['event', 'widget', 'function', 'delegate', 'graph'])])
print('WIDGET_EDITOR', [x for x in dir(unreal) if 'Widget' in x and ('Editor' in x or 'Tree' in x or 'Blueprint' in x)])
bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
print('GRAPH_INSTANCE_API', [x for x in dir(graph) if any(s in x for s in ['event', 'function', 'delegate', 'widget'])])
print('DIRTY', [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()], [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
