"""Exercise editor target assignment and leave the setup's eyedropper list ready for editing."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
setup=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestSetup)[0]
main=unreal.load_asset('/Game/Prototype/Quests/DA_Quest_ClearPatrols')
cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
by_id={str(a.get_editor_property('EncounterId')):a for a in unreal.GameplayStatics.get_all_actors_of_class(w,cls)}
enemies=[by_id['Navigation_Playground_Encounter_'+s] for s in ['02','03','04']]
original=main.objectives[0].copy()
setup.set_editor_property('EditQuest',main);setup.set_editor_property('EditObjectiveIndex',0)
def ids():return [str(t.target_id) for t in main.objectives[0].targets]
before=ids();checks={}
for name,targets in [('empty',[]),('duplicate',[enemies[0],enemies[0]]),('wrong_type',unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager))]:
    setup.set_editor_property('EditTargets',targets);setup.call_method('AssignTargets')
    checks[name+'_does_not_change_targets']=ids()==before
    assert checks[name+'_does_not_change_targets'],name
setup.set_editor_property('EditTargets',enemies);setup.call_method('AssignTargets')
checks['selected_actors_capture_exact_ids']=ids()==before
checks['selected_actors_capture_correct_map']=all(t.get_editor_property('Map')==w for t in main.objectives[0].targets)
assert all(checks.values()),checks
# Keep the authored player-facing labels while retaining the captured map and IDs.
obj=main.objectives[0].copy();targets=list(obj.targets)
for i,t in enumerate(targets):t.set_editor_property('Label',original.targets[i].label)
obj.set_editor_property('Targets',targets);main.set_editor_property('Objectives',[obj])
assert unreal.EditorAssetLibrary.save_loaded_asset(main,False)
assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
(out/'authoring.json').write_text(json.dumps({'passed':all(checks.values()),'checks':checks},indent=2),encoding='utf-8')
print('QUEST_AUTHORING_VERIFIED',json.dumps(checks))
