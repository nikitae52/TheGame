import unreal
print('RETURN_API',unreal.BlueprintGraphEditor.add_return_node.__doc__)
print('BRANCH_API',unreal.BlueprintGraphEditor.add_branch_node.__doc__)
bp=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
print('ACTIONS',[a for a in g.list_available_nodes([]) if any(k in a for k in ['CreateEvent','CreateWidget','OnClicked'])][:30])
