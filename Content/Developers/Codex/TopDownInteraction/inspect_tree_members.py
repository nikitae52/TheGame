import unreal
bp=unreal.load_asset('/Game/UI/OpenWorld/WBP_OpenWorldUI')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==bp)
try: print('ROOT',tree.get_editor_property('RootWidget'))
except Exception as e: print('ROOT_ERROR',str(e))
print('UMG_ACTIONS',[x for x in unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph').list_available_nodes([]) if any(k in x for k in ['OnClicked','CreateWidget','Create Widget','Bind Event','Assign'])][:45])
