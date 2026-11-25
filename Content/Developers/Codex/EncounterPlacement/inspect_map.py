import unreal,json
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
print('MAP_STATE',json.dumps({'map':world.get_path_name(),'pie':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]}))
cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
for a in unreal.GameplayStatics.get_all_actors_of_class(world,cls):
    print('ENCOUNTER',a.get_actor_label(),a.get_actor_location(),a.get_editor_property('EncounterId'))
    for prop in ['DetectionRadius','LoseInterestRadius','Home Location','HomeLocation','IsChasing','IsReturning']:
        try:print('ENCOUNTER_PROPERTY',prop,str(a.get_editor_property(prop)))
        except Exception:pass
    for s in a.get_components_by_class(unreal.SphereComponent):print('SPHERE',s.get_name(),s.get_unscaled_sphere_radius())
for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.StaticMeshActor):
    if any(s in a.get_actor_label() for s in ['01_','02_','03_','Boundary']):
        origin,extent=a.get_actor_bounds(False)
        print('OBSTACLE',a.get_actor_label(),origin,extent)
print('DUPLICATE_API',unreal.EditorActorSubsystem.duplicate_actor.__doc__)
