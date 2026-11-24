import unreal,json,zipfile,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/EncounterPlacement'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().startswith('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.')
cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
enemies=unreal.GameplayStatics.get_all_actors_of_class(world,cls)
by_id={str(a.get_editor_property('EncounterId')):a for a in enemies}
assert len(enemies)==len(by_id)==4
for record in json.loads((out/'placements.json').read_text(encoding='utf-8'))['placements']:
    a=by_id[record['id']]
    assert a.get_actor_label()==record['label']
    assert (a.get_actor_location()-unreal.Vector(*record['location'])).length()<1
original=by_id['Navigation_Playground_Encounter_01']
assert (original.get_actor_location()-unreal.Vector(1500,-1800,88)).length()<1
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
with zipfile.ZipFile(root/'docs/rollback/before_extra_encounters_2026-11-21.zip') as z:
    assert z.testzip() is None
    assert all(hashlib.sha256(z.read(n)).hexdigest()==r['sha256'] for n,r in json.loads(z.read('manifest.json'))['files'].items())
assert json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']
print('EXTRA_ENCOUNTERS_SAVED_VERIFIED: four actors, original preserved, placements saved, checkpoint intact, PIE passed.')
