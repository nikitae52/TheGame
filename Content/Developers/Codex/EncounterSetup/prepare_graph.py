import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()
out=root/'Developers/Codex/EncounterSetup'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
assert bp
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
r={'actions':[n for n in g.list_available_nodes([]) if n.startswith('AI|') or 'Self' in n]}
r['k2api']={n:str(getattr(unreal.K2Node_AIMoveTo,n).__doc__) for n in dir(unreal.K2Node_AIMoveTo) if not n.startswith('_') and not hasattr(unreal.Object,n)}
# Save a backup of the existing on-disk asset before any graph edits.
for src in (root/'Prototype/Encounters/BP_WorldEncounter.uasset',root/'Prototype/Maps/L_Exploration.umap'):
    dst=out/(src.name+'.before.bak')
    if not dst.exists(): shutil.copy2(src,dst)
begin=g.find_event_node('ReceiveBeginPlay')
assert begin and not begin.find_then_pin().list_connected_pins(), 'Existing BeginPlay wiring must be preserved'
move=g.create_node_from_name('AI|AIMoveTo',unreal.Vector2D(500,0),[])
r['move_attempt']=str(move)
(out/'prepare.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Move node attempt:',move)
