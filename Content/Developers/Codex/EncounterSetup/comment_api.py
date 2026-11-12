import unreal
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
for c in g.list_comment_nodes():
    print(c.get_name(),[n for n in dir(c) if any(s in n for s in ('comment','text','title'))])
    for name in ('NodeComment','node_comment','comment_text','comment'):
        try: print(name,c.get_editor_property(name))
        except: pass
