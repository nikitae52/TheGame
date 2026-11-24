"""Add three existing encounter instances to distinct reachable routes on the test level."""
import unreal,json,zipfile,hashlib,math
from pathlib import Path
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert not levels.is_in_play_in_editor()
assert all(p.get_name()=='/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground' for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert world.get_path_name().startswith('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.')
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
backup=root/'docs/rollback/before_extra_encounters_2026-11-21.zip'
rel='Content/Prototype/NavigationTest/Maps/L_NavigationPlayground.umap'
data=(root/rel).read_bytes()
if not backup.exists():
    with zipfile.ZipFile(backup,'x',zipfile.ZIP_DEFLATED) as z:
        z.writestr(rel,data);z.writestr('manifest.json',json.dumps({'files':{rel:{'sha256':hashlib.sha256(data).hexdigest(),'size':len(data)}}},indent=2))
cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
before=unreal.GameplayStatics.get_all_actors_of_class(world,cls)
source=next(a for a in before if str(a.get_editor_property('EncounterId'))=='Navigation_Playground_Encounter_01')
placements=[
    ('Navigation_Encounter_02_BehindWall','Navigation_Playground_Encounter_02',(-1900,350,88),-90),
    ('Navigation_Encounter_03_NorthPassage','Navigation_Playground_Encounter_03',(-730,2190,88),-90),
    ('Navigation_Encounter_04_EastRoute','Navigation_Playground_Encounter_04',(2200,700,88),180),
]
ids={str(a.get_editor_property('EncounterId')) for a in before}
assert len(ids)==len(before)
assert ids.issubset({'Navigation_Playground_Encounter_01'}|{id for _,id,_,_ in placements})
start=unreal.NavigationSystemV1.project_point_to_navigation(world,unreal.Vector(-2400,-1900,0),None,None,unreal.Vector(50,50,200))
assert start is not None
planned=[]
for label,id,xyz,yaw in placements:
    goal=unreal.NavigationSystemV1.project_point_to_navigation(world,unreal.Vector(xyz[0],xyz[1],0),None,None,unreal.Vector(50,50,200))
    assert goal is not None and abs(goal.x-xyz[0])<30 and abs(goal.y-xyz[1])<30,(label,goal)
    path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,start,goal)
    assert path and path.is_valid() and not path.is_partial(),label
    planned.append({'label':label,'id':id,'location':xyz,'navigation_goal':[goal.x,goal.y,goal.z],'path_points':[[p.x,p.y,p.z] for p in path.path_points]})
with unreal.ScopedEditorTransaction('Add three encounters along navigation playground routes'):
    for (label,id,xyz,yaw),record in zip(placements,planned):
        enemy=next((a for a in before if str(a.get_editor_property('EncounterId'))==id),None)
        if enemy:
            assert enemy.get_actor_label()==label and (enemy.get_actor_location()-unreal.Vector(*xyz)).length()<1
        else:
            enemy=actors.duplicate_actor(source,world,unreal.Vector(*xyz)-source.get_actor_location());assert enemy
        enemy.set_actor_label(label);enemy.set_folder_path('NavigationTest/Gameplay/Encounters')
        enemy.set_actor_rotation(unreal.Rotator(0,yaw,0),False)
        enemy.set_editor_property('EncounterId',id)
        record['actor_name']=enemy.get_name()
    assert levels.save_current_level()
all_enemies=unreal.GameplayStatics.get_all_actors_of_class(world,cls)
assert len(all_enemies)==4
assert len({str(a.get_editor_property('EncounterId')) for a in all_enemies})==len(all_enemies)
out=root/'Content/Developers/Codex/EncounterPlacement'
(out/'placements.json').write_text(json.dumps({'map':world.get_path_name(),'before':1,'after':len(all_enemies),'placements':planned},indent=2),encoding='utf-8')
print('EXTRA_ENCOUNTERS_PLACED',json.dumps(planned))
