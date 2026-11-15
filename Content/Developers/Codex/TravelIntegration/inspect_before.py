import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/TravelIntegration';out.mkdir(parents=True,exist_ok=True)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
r={'world':world.get_path_name(),'playing':levels.is_in_play_in_editor(),
   'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'actors':[],'blueprints':{}}
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    r['actors'].append({'name':a.get_name(),'label':a.get_actor_label(),'class':a.get_class().get_path_name(),'location':str(a.get_actor_location())})
for label,path in [('encounter','/Game/Prototype/Encounters/BP_WorldEncounter'),('recruiter','/Game/Prototype/NPC/BP_RecruiterNPC'),('controller','/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController'),('game_mode','/Game/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode')]:
    bp=unreal.load_asset(path);cdo=unreal.get_default_object(bp.generated_class())
    info={'path':path,'status':str(bp.get_editor_property('status')),'components':[],'graphs':{}}
    for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
        o=unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),bp)
        if not o:continue
        item={'name':o.get_name(),'class':o.get_class().get_name(),'props':{}}
        for prop in ('relative_location','relative_rotation','relative_scale3d','skeletal_mesh_asset','anim_class','animation_mode','animation_data','capsule_half_height','capsule_radius','sphere_radius','draw_size','orbit_sensitivity'):
            try:item['props'][prop]=str(o.get_editor_property(prop))
            except Exception:pass
        info['components'].append(item)
    for gr in unreal.BlueprintEditorLibrary.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
        info['graphs'][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
    for prop in ('EncounterId','encounter_id','Home Location','default_pawn_class','player_controller_class'):
        try:info[prop]=str(cdo.get_editor_property(prop))
        except Exception:pass
    r['blueprints'][label]=info
r['reparent_doc']=str(unreal.BlueprintEditorLibrary.reparent_blueprint.__doc__)
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
for rel in ('Content/Prototype/NavigationTest/Maps/L_NavigationPlayground.umap','Content/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode.uasset','Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset','Source/TheGame/Public/JRPGPrototype.h','Source/TheGame/Private/JRPGPrototype.cpp','Source/TheGame/Public/TGExplorationCameraComponent.h','Source/TheGame/Private/TGExplorationCameraComponent.cpp'):
    dst=out/(Path(rel).name+'.before.bak')
    if not dst.exists():shutil.copy2(root/rel,dst)
print(json.dumps({k:r[k] for k in ('world','playing','dirty_maps','dirty_assets')}))
print('Encounter / recruiter / controller / test GameMode inspected.')
