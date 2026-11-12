"""Minimal visible Blueprint chase, with navigation for the exploration map."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()
out=root/'Developers/Codex/EncounterSetup'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(), 'Stop Play before editing'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
e=unreal.BlueprintEditorLibrary
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
begin=g.find_event_node('ReceiveBeginPlay')
move=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_AIMoveTo))
with unreal.ScopedEditorTransaction('Add simple encounter pursuit'):
    bp.modify()
    delay=g.add_call_function_node('/Script/Engine.KismetSystemLibrary.Delay')
    player=g.add_call_function_node('/Script/Engine.GameplayStatics.GetPlayerCharacter')
    selfnode=g.create_node_from_name('Utilities|Self-Reference',unreal.Vector2D(350,240),[])
    if not selfnode:
        choices=[n for n in g.list_available_nodes([]) if 'Self-Reference' in n or 'referencetoself' in n.lower()]
        assert choices, 'Self node action unavailable'
        selfnode=g.create_node_from_name(choices[0],unreal.Vector2D(350,240),[])
    assert selfnode
    assert delay.find_input_pin('Duration').set_pin_value('0.3')
    assert move.find_input_pin('AcceptanceRadius').set_pin_value('120.0')
    assert move.find_input_pin('bStopOnOverlap').set_pin_value('true')
    assert begin.find_then_pin().try_create_connection(delay.find_execute_pin())
    assert delay.find_then_pin().try_create_connection(move.find_execute_pin())
    assert selfnode.find_output_pin('self').try_create_connection(move.find_input_pin('Pawn'))
    assert player.find_result_pin().try_create_connection(move.find_input_pin('TargetActor'))
    # Retry after arriving or a failed request so following resumes when the hero moves.
    assert move.find_output_pin('OnSuccess').try_create_connection(delay.find_execute_pin())
    assert move.find_output_pin('OnFail').try_create_connection(delay.find_execute_pin())
    for node,pos in ((begin,(0,0)),(delay,(320,0)),(move,(680,0)),(selfnode,(320,230)),(player,(300,350))):
        node.set_node_pos(unreal.IntPoint(*pos))
    for n in g.list_all_nodes():
        if n not in (begin,delay,move,selfnode,player): n.set_node_pos(unreal.IntPoint(0,750 if 'Tick' in n.get_node_title() else 950))
    g.add_comment_node('FOLLOW PLAYER | Retry every 0.3s after arrival / failure',unreal.Vector2D(-40,-100),unreal.Vector2D(1080,630))
    cdo=unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('ai_controller_class',unreal.AIController)
    cdo.set_editor_property('auto_possess_ai',unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
    cdo.set_editor_property('use_controller_rotation_yaw',False)
    cdo.character_movement.set_editor_property('orient_rotation_to_movement',True)
    cdo.character_movement.set_editor_property('max_walk_speed',250.0)
    e.compile_blueprint(bp)
    assert not g.list_nodes_with_errors(), 'Blueprint compiler errors'
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert '/Game/Prototype/Maps/L_Exploration.' in world.get_path_name()
navs=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.NavMeshBoundsVolume)]
with unreal.ScopedEditorTransaction('Add exploration navigation bounds'):
    if navs: nav=navs[0]
    else:
        nav=actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(500,0,150))
        assert nav
        nav.set_actor_label('NavMesh_Exploration')
        nav.set_actor_scale3d(unreal.Vector(16,14,3))
    bounds=nav.get_actor_bounds(False)
    navsys=unreal.NavigationSystemV1.get_navigation_system(world)
    if navsys: navsys.on_navigation_bounds_updated(nav)
    unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
assert level.save_current_level()
e.refresh_open_editors_for_blueprint(bp)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([bp])
report={'blueprint_status':str(bp.get_editor_property('status')),'nav_bounds':str(bounds),'nav_system':str(navsys),'nodes':[{'title':n.get_node_title(),'name':n.get_name(),'position':str(n.get_node_pos()),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]}
(out/'applied.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('Chase graph compiled and saved; navigation bounds:',bounds)
