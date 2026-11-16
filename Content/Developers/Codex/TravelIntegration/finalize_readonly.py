import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TravelIntegration'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
e=unreal.BlueprintEditorLibrary
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
gm=unreal.load_asset('/Game/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode')
r={'world':world.get_path_name(),'checks':{},'blueprints':{},'actors':[]}
for a in (bp,gm):
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in e.list_graphs(a)}
    r['blueprints'][a.get_name()]={'status':str(a.get_editor_property('status')),'errors':errors}
    r['checks'][a.get_name()+'_compiles']=not any(errors.values()) and a.get_editor_property('status')==unreal.BlueprintStatus.BS_UP_TO_DATE
cdo=unreal.get_default_object(gm.generated_class())
r['checks']['test_game_mode_supports_return_initialization']=isinstance(cdo,unreal.JRPGExplorationGameMode)
r['checks']['no_extra_debug_overlay']=not cdo.get_editor_property('bShowExplorationOverlay')
for label,cls in [('recruiter','/Game/Prototype/NPC/BP_RecruiterNPC'),('encounter','/Game/Prototype/Encounters/BP_WorldEncounter')]:
    typ=unreal.EditorAssetLibrary.load_blueprint_class(cls)
    found=[a for a in actors if a.get_class()==typ]
    r['checks']['one_'+label]=len(found)==1
    for a in found:r['actors'].append({'label':a.get_actor_label(),'name':a.get_name(),'location':str(a.get_actor_location())})
    if label=='encounter':r['checks']['unique_test_encounter_id']=len(found)==1 and str(found[0].get_editor_property('EncounterId'))=='Navigation_Playground_Encounter_01'
sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
camera=next(unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),bp) for h in sub.k2_gather_subobject_data_for_blueprint(bp) if isinstance(unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),bp),unreal.TGExplorationCameraComponent))
r['orbit_sensitivity']=camera.get_editor_property('orbit_sensitivity')
r['checks']['user_sensitivity_preserved']=abs(r['orbit_sensitivity']-json.loads((out/'applied.json').read_text(encoding='utf-8'))['orbit_sensitivity_preserved'])<0.0001
runtime=json.loads((out/'runtime.json').read_text(encoding='utf-8'))
r['checks']['two_travel_cycles_passed']=runtime['passed']
r['runtime_checks']=runtime['checks']
r['dirty_maps']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
r['dirty_assets']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
r['checks']['all_game_assets_saved']=not r['dirty_maps'] and not r['dirty_assets']
r['passed']=all(r['checks'].values())
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in r.items() if k not in ('blueprints','runtime_checks')}))
assert r['passed'],'Final travel integration verification failed'
