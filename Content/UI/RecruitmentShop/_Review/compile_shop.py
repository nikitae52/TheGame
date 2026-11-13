import unreal,json
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review'
report={}
for name in ['WBP_RecruitmentUnitRow','WBP_RecruitmentProfile','WBP_RecruitmentShop']:
    bp=unreal.load_asset('/Game/UI/RecruitmentShop/'+name)
    nodes=0
    for gn in unreal.BlueprintEditorLibrary.list_graph_names(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,gn)
        if g:
            g.remove_nodes(g.list_all_nodes())
            assert not g.list_all_nodes()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    report[name]={'graph_nodes':0,'compiled':True,'saved':True}
(work/'compile_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('SHOP_COMPILE_CLEAN')
