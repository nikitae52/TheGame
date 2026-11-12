"""Inspect only active graph nodes and current defaults; never compile or save assets."""
import unreal,json
from pathlib import Path
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
cdo=unreal.get_default_object(bp.generated_class())
r={'status':str(bp.get_editor_property('status')),'errors':[n.error_msg for n in g.list_nodes_with_errors()],'speed':cdo.character_movement.max_walk_speed,'nodes':[],'components':[]}
for n in g.list_all_nodes():
    r['nodes'].append({'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]})
lib=unreal.SubobjectDataBlueprintFunctionLibrary
for handle in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
    obj=lib.get_object_for_blueprint(lib.get_data(handle),bp)
    if isinstance(obj,unreal.SphereComponent):
        r['components'].append({'name':obj.get_name(),'radius':obj.get_unscaled_sphere_radius(),'scale':str(obj.get_editor_property('relative_scale3d')),'overlap':obj.get_editor_property('generate_overlap_events'),'pawn_response':str(obj.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN))})
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterSetup/current_readonly_audit.json'
out.write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({'status':r['status'],'errors':r['errors'],'speed':r['speed'],'components':r['components'],'active_node_count':len(r['nodes']),'unconnected_nodes':[n['name']+': '+n['title'] for n in r['nodes'] if all(not p['links'] for p in n['pins'])]}))
