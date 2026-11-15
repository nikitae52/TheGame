import unreal, json, shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/CameraModes'
assert root.name=='FriendGame'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
for rel in ('Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset','Content/Prototype/UI/WBP_RecruitmentMenu.uasset'):
    dest=out/(Path(rel).name+'.before.bak')
    if not dest.exists(): shutil.copy2(root/rel,dest)
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
assert not any(str(g.get_name())=='ToggleExplorationView' for g in unreal.BlueprintEditorLibrary.list_graphs(bp)), 'Already prepared'
e=unreal.BlueprintEditorLibrary
with unreal.ScopedEditorTransaction('Prepare exploration camera mode functions'):
    bp.modify()
    vg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    for name,typ,default in (
        ('IsTopDownView',e.get_basic_type_by_name('bool'),'false'),
        ('SavedThirdPersonArmLength',e.get_basic_type_by_name('real'),'230.0'),
        ('SavedThirdPersonRotation',e.get_struct_type(unreal.Rotator.static_struct()),'(Pitch=0,Yaw=0,Roll=0)'),
        ('ExplorationCameraBoom',e.get_object_reference_type(unreal.SpringArmComponent),''),
        ('TopDownArmLength',e.get_basic_type_by_name('real'),'1100.0'),
        ('TopDownPitch',e.get_basic_type_by_name('real'),'-60.0')):
        assert vg.add_member_variable(name,typ,default), name
    for name in ('ToggleExplorationView','ApplyExplorationViewInput'):
        assert e.add_function_graph(bp,name)
    e.compile_blueprint(bp)
    tg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ToggleExplorationView')
    probes={}
    for label,path in (
        ('pawn','/Script/Engine.Controller.K2_GetPawn'),
        ('component','/Script/Engine.Actor.GetComponentByClass'),
        ('rotation','/Script/Engine.Controller.GetControlRotation'),
        ('set_rotation','/Script/Engine.Controller.SetControlRotation'),
        ('make_rotator','/Script/Engine.KismetMathLibrary.MakeRotator'),
        ('break_rotator','/Script/Engine.KismetMathLibrary.BreakRotator'),
        ('stop','/Script/Engine.Controller.StopMovement'),
        ('ignore','/Script/Engine.Controller.SetIgnoreLookInput')):
        n=tg.add_call_function_node(path)
        assert n,path
        probes[label]=n
    n=tg.create_node_from_name('Utilities|Casting|CastToSpringArmComponent',unreal.Vector2D(500,0),[])
    assert n
    probes['cast']=n
    ag=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ApplyExplorationViewInput')
    for label,path in (
        ('gameui','/Script/UMG.WidgetBlueprintLibrary.SetInputMode_GameAndUIEx'),
        ('game','/Script/UMG.WidgetBlueprintLibrary.SetInputMode_GameOnly')):
        n=ag.add_call_function_node(path)
        assert n,path
        probes[label]=n
    r={k:{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value()} for p in n.list_all_pins()]} for k,n in probes.items()}
    r['entries']={name:[{'name':n.get_name(),'title':n.get_node_title(),'pins':[str(p.get_pin_name()) for p in n.list_all_pins()]} for n in unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,name).list_all_nodes()] for name in ('ToggleExplorationView','ApplyExplorationViewInput')}
    (out/'prepared.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Prepared camera variables and two Blueprint functions; not saved yet. Probe pins written.')
