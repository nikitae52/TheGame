import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/CameraAndPace'
out.mkdir(parents=True,exist_ok=True)
assert root.name=='FriendGame'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(),'Stop PIE before changing camera controls'
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(),'Unsaved map'
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages(),'Unsaved assets'
r={'world':unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(),'assets':{}}
for path in ('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController','/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer'):
    bp=unreal.load_asset(path)
    dest=out/(bp.get_name()+'.uasset.before.bak')
    if not dest.exists():shutil.copy2(root/'Content'/Path(path.removeprefix('/Game/')+'.uasset'),dest)
    r['assets'][path]={'status':str(bp.get_editor_property('status')),'graphs':{}}
    for gr in unreal.BlueprintEditorLibrary.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
        r['assets'][path]['graphs'][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'position':[n.get_node_pos().x,n.get_node_pos().y],'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
for rel in ('Source/TheGame/Public/TGClickNavigationComponent.h','Source/TheGame/Private/TGClickNavigationComponent.cpp'):
    dest=out/(Path(rel).name+'.before.bak')
    if not dest.exists():shutil.copy2(root/rel,dest)
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Saved camera / pace baseline and backups. World:',r['world'])
