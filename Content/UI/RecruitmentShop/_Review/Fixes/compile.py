import unreal,json
from pathlib import Path
report={}
for name in ['WBP_RecruitmentUnitRow','WBP_RecruitmentShop']:
    bp=unreal.load_asset('/Game/UI/RecruitmentShop/'+name)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    for gn in unreal.BlueprintEditorLibrary.list_graph_names(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,gn)
        if g:assert not g.list_all_nodes(),gn
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    report[name]='compiled, no graph nodes'
Path(unreal.Paths.project_dir(),'Content/UI/RecruitmentShop/_Review/Fixes/compile.json').write_text(json.dumps(report,indent=2))
print('FIXES_COMPILED_CLEAN')
