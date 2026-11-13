import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterSetup'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
r={'actions':[n for n in g.list_available_nodes([]) if any(s in n.lower() for s in ('moveto','move to','reference to self','delay','timer'))]}
r['pin_api']={n:str(getattr(unreal.BlueprintGraphPin,n).__doc__) for n in dir(unreal.BlueprintGraphPin) if any(s in n for s in ('connect','link'))}
r['nav_api']={n:str(getattr(unreal.NavigationSystemV1,n).__doc__) for n in ('find_path_to_actor_synchronously','find_path_to_location_synchronously')}
r['blueprint_api']={n:str(getattr(unreal.BlueprintEditorLibrary,n).__doc__) for n in dir(unreal.BlueprintEditorLibrary) if any(s in n for s in ('focus','jump','open','screenshot'))}
cdo=unreal.get_default_object(bp.generated_class())
r['mesh']={n:str(cdo.mesh.get_editor_property(n)) for n in ('skeletal_mesh_asset','anim_class','relative_location','relative_rotation')}
(out/'actions.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Action inspection done')
