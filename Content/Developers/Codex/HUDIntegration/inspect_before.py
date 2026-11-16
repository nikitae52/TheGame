import unreal,json,shutil,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HUDIntegration';out.mkdir(parents=True,exist_ok=True)
r={'world':unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(),
   'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'widgets':{},'asset_hashes':{}}
for path in ('/Game/UI/OpenWorld/WBP_OpenWorldUI','/Game/UI/OpenWorld/Army/WBP_HeroArmyPanel','/Game/UI/OpenWorld/Army/WBP_ArmyUnitSlot'):
    asset=unreal.load_asset(path)
    assert asset,path
    r['widgets'][path]={'status':str(asset.get_editor_property('status')),'graphs':{}}
    for gr in unreal.BlueprintEditorLibrary.list_graphs(asset):
        g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
        r['widgets'][path]['graphs'][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title()} for n in g.list_all_nodes()]
    file=root/'Content'/Path(path.removeprefix('/Game/')+'.uasset')
    r['asset_hashes'][file.relative_to(root).as_posix()]=hashlib.sha256(file.read_bytes()).hexdigest()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
r['controller_graphs']={}
for gr in unreal.BlueprintEditorLibrary.list_graphs(bp):
    g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
    r['controller_graphs'][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
for rel in ('Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset','Source/TheGame/Private/JRPGPrototype.cpp','Source/TheGame/Public/QuestJournal/TGQuestJournalPresenter.h','Source/TheGame/Private/QuestJournal/TGQuestJournalPresenter.cpp'):
    dest=out/(Path(rel).name+'.before.bak')
    if not dest.exists():shutil.copy2(root/rel,dest)
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:r[k] for k in ('world','playing','dirty_maps','dirty_assets')}))
print('HUD assets inspected; panel functions:',list(r['widgets']['/Game/UI/OpenWorld/Army/WBP_HeroArmyPanel']['graphs']))
