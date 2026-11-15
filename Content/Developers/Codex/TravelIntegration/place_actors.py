"""Add existing encounter/recruitment actors to the navigation playground only."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TravelIntegration'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert not levels.is_in_play_in_editor()
assert '/NavigationTest/Maps/L_NavigationPlayground.' in world.get_path_name()
encounter_cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
recruiter_cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/NPC/BP_RecruiterNPC')
existing_recruiters=[a for a in actors.get_all_level_actors() if a.get_class()==recruiter_cls]
existing_enemies=[a for a in actors.get_all_level_actors() if a.get_class()==encounter_cls]
assert all(a.get_actor_label()=='Navigation_Recruiter_Green' for a in existing_recruiters)
assert all(a.get_actor_label()=='Navigation_Encounter_Red' for a in existing_enemies)
assert len(existing_recruiters)<=1 and len(existing_enemies)<=1
manny=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
idle=unreal.load_asset('/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle')
green=unreal.load_asset('/Game/Prototype/NavigationTest/Materials/M_Reachable')
red=unreal.load_asset('/Game/Prototype/NavigationTest/Materials/M_Unreachable')
assert manny and idle and green and red
with unreal.ScopedEditorTransaction('Place recruitment NPC and encounter on navigation playground'):
    recruiter=existing_recruiters[0] if existing_recruiters else actors.spawn_actor_from_class(recruiter_cls,unreal.Vector(-1800,-1500,0),unreal.Rotator(yaw=-145))
    recruiter.set_actor_label('Navigation_Recruiter_Green')
    recruiter.set_folder_path('NavigationTest/Gameplay')
    recruiter.set_actor_scale3d(unreal.Vector(1,1,1))
    meshes=recruiter.get_components_by_class(unreal.SkeletalMeshComponent)
    body=next(c for c in meshes if c.get_name().startswith('NPCMesh'))
    fallback=body.get_editor_property('skeletal_mesh_asset') is None or body.get_editor_property('skeletal_mesh_asset')==manny
    if fallback:
        body.modify();body.set_skeletal_mesh_asset(manny);body.play_animation(idle,True)
        for c in meshes:
            if c!=body:c.set_visibility(False,True);c.set_hidden_in_game(True,True)
    capsule=next(c for c in recruiter.get_components_by_class(unreal.CapsuleComponent) if c.get_name().startswith('body_colision'))
    capsule.set_capsule_size(33,90,False)
    capsule.set_relative_location(unreal.Vector(0,0,90),False,False)
    zone=next(c for c in recruiter.get_components_by_class(unreal.SphereComponent) if c.get_name().startswith('InterractionZone'))
    ignore_response=zone.get_collision_response_to_channel(unreal.CollisionChannel.ECC_WORLD_STATIC)
    capsule.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,ignore_response)
    zone.set_sphere_radius(225,False)
    zone.set_relative_location(unreal.Vector(0,0,90),False,False)
    for c in recruiter.get_components_by_class(unreal.WidgetComponent):
        c.set_relative_location(unreal.Vector(0,0,220),False,False)
    enemy=existing_enemies[0] if existing_enemies else actors.spawn_actor_from_class(encounter_cls,unreal.Vector(1500,-1800,88),unreal.Rotator(yaw=180))
    enemy.set_actor_label('Navigation_Encounter_Red')
    enemy.set_folder_path('NavigationTest/Gameplay')
    enemy.set_editor_property('EncounterId',unreal.Name('Navigation_Playground_Encounter_01'))
    for label,text,location,color in (
        ('Navigation_Recruiter_Label','RECRUITER [E]',(-1800,-1500,240),unreal.Color(90,240,120,255)),
        ('Navigation_Encounter_Label','ENCOUNTER',(1500,-1800,260),unreal.Color(255,100,90,255))):
        if not any(a.get_actor_label()==label for a in actors.get_all_level_actors()):
            sign=actors.spawn_actor_from_class(unreal.TextRenderActor,unreal.Vector(*location),unreal.Rotator(pitch=40,yaw=-145))
            sign.set_actor_label(label);sign.set_folder_path('NavigationTest/Gameplay')
            sign.text_render.set_text(text);sign.text_render.set_world_size(30)
            sign.text_render.set_text_render_color(color)
    assert levels.save_current_level()
r={'world':world.get_path_name(),'recruiter':{'name':recruiter.get_name(),'location':[-1800,-1500,0],'test_instance_manny_fallback':fallback},
   'encounter':{'name':enemy.get_name(),'location':[1500,-1800,88],'id':'Navigation_Playground_Encounter_01'},
   'original_blueprints_modified':False}
(out/'placed.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r))
