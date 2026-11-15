import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraModes'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
before=json.loads((out/'before.json').read_text(encoding='utf-8'))
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
e=unreal.BlueprintEditorLibrary

def snapshot(g):
    return {n.get_name():{'title':n.get_node_title(),'class':n.get_class().get_name(),
                         'pins':{str(p.get_pin_name()):{'value':p.get_pin_value(),'links':sorted(c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins())} for p in n.list_all_pins()}}
            for n in g.list_all_nodes()}

expected={n['name']:{'title':n['title'],'class':n['class'],'pins':{p['name']:{'value':p['value'],'links':sorted(p['links'])} for p in n['pins']}} for n in before['controller']['nodes']}
eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
actual=snapshot(eg)
differences={name:{'before':info,'after':actual.get(name)} for name,info in expected.items() if actual.get(name)!=info}
v=next(n for n in eg.list_all_nodes() if isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()=='V')
key_links=v.find_output_pin('Pressed').list_connected_pins()
r={'original_controller_nodes_unchanged':not differences,'original_node_count':len(expected),
   'differences':differences,'v_pressed_calls_toggle':len(key_links)==1 and key_links[0].get_owning_node().get_node_title()=='ToggleExplorationView',
   'graphs':{graph.get_name():snapshot(unreal.BlueprintGraphEditor.get_graph_editor(graph)) for graph in e.list_graphs(bp)},
   'world':unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(),
   'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'status':str(bp.get_editor_property('status'))}
r['passed']=r['original_controller_nodes_unchanged'] and r['v_pressed_calls_toggle'] and not r['dirty_maps'] and not r['dirty_assets']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'], 'Final verification failed'
print(json.dumps({k:v for k,v in r.items() if k not in ('graphs','differences')}))
