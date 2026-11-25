import unreal
bp=unreal.load_asset('/Game/UI/OpenWorld/WBP_OpenWorldUI')
for p in ['WidgetTree','widgetTree','WidgetTreeArchetype']:
    try: print('PROPERTY',p,bp.get_editor_property(p))
    except Exception as e: print('NO_PROPERTY',p,str(e))
print('BP_WIDGET_METHODS',[x for x in dir(bp) if any(s in x.lower() for s in ['widget','tree'])])
print('LIB_WIDGET_METHODS',[x for x in dir(unreal.BlueprintEditorLibrary) if any(s in x.lower() for s in ['widget','tree','delegate'])])
print('OUTER_TREES',[(o.get_path_name(),str(o.get_outer())) for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_path_name().startswith(bp.get_path_name())][:8])
print('CREATE_NODE_DOC',unreal.BlueprintGraphEditor.create_node_from_name.__doc__)
