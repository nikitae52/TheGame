import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()/'Developers/Codex/EncounterSetup'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
old=next(x for x in json.loads((out/'inspection.json').read_text())['graphs'] if x['name']=='EventGraph')
added=json.loads((out/'reaggro_applied.json').read_text())['new_nodes']
current={n.get_name():{'name':n.get_name(),'title':n.get_node_title(),'class':n.get_class().get_name(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()}
expected_names={n['name'] for n in old['nodes']}|{n['name'] for n in added}
r={'missing':sorted(expected_names-set(current)),'extra':[current[n] for n in set(current)-expected_names],'nodes':list(current.values())}
(out/'before_rollback.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({'missing':r['missing'],'extra':r['extra']}))
