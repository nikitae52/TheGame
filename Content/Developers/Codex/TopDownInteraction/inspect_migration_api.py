import unreal
for cls, names in [
    (unreal.BlueprintEditorLibrary, ['add_event_override','add_function_override','add_function_graph','add_member_variable']),
    (unreal.BlueprintGraphEditor, ['add_component_bound_event_node','add_custom_event_node','create_and_edit_function_graph']),
]:
    for n in names: print(cls.__name__, n, getattr(cls,n).__doc__)
bp = unreal.load_asset('/Game/UI/OpenWorld/WBP_OpenWorldUI')
try: print('TREE_ACCESS', bp.get_editor_property('widget_tree'))
except Exception as e: print('TREE_ERROR', str(e))
print('TREE_API', [n for n in dir(unreal.WidgetTree) if any(k in n for k in ['construct','root','widget'])])
print('CUSTOM_EVENT_API', [n for n in dir(unreal.K2Node_CustomEvent) if 'parameter' in n or 'pin' in n])
