import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/ClickNavigation'
out.mkdir(parents=True,exist_ok=True)
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
r={'playing':level.is_in_play_in_editor(),'world':unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(),
   'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_assets':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]}
for path in ('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController','/Game/Prototype/UI/WBP_RecruitmentMenu'):
    bp=unreal.load_asset(path)
    r[path]={'status':str(bp.get_editor_property('status')),'graphs':{}}
    for graph in unreal.BlueprintEditorLibrary.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(graph)
        r[path]['graphs'][graph.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
    if not r['dirty_maps'] and not r['dirty_assets'] and not r['playing']:
        src=root/'Content'/Path(path.removeprefix('/Game/')+'.uasset')
        dest=out/(src.name+'.before.bak')
        if not dest.exists():shutil.copy2(src,dest)
r['subobject_api']={n:str(getattr(unreal.SubobjectDataSubsystem,n).__doc__) for n in dir(unreal.SubobjectDataSubsystem) if any(s in n for s in ('add_new','rename_sub','attach_sub'))}
r['shutdown_doc']=str(unreal.SystemLibrary.quit_editor.__doc__)
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in r.items() if k in ('playing','world','dirty_maps','dirty_assets')}))
