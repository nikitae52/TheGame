import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_content_dir())/'Developers/Codex/HUDMenus'
out.mkdir(exist_ok=True)
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],'blueprints':{}}
paths=['/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController','/Game/Prototype/UI/WBP_RecruitmentMenu','/Game/Prototype/NPC/BP_RecruiterNPC','/Game/UI/RecruitmentShop/WBP_RecruitmentShop']
paths.extend(p for p in unreal.EditorAssetLibrary.list_assets('/Game',True,False) if '/WBP_Spellbook.' in p)
for p in paths:
    bp=unreal.load_asset(p)
    if not bp:continue
    item={'graphs':{}}
    for gr in unreal.BlueprintEditorLibrary.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
        item['graphs'][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(pin.get_pin_name()),'value':pin.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in pin.list_connected_pins()]} for pin in n.list_all_pins()]} for n in g.list_all_nodes()]
    r['blueprints'][p]=item
(out/'menus_before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Inspected menus',list(r['blueprints']),{k:r[k] for k in ('playing','dirty_content','dirty_maps')})
