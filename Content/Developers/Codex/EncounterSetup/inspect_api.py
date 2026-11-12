import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterSetup'
names=['BlueprintGraphEditor','NavigationSystemV1','EditorLevelLibrary','EditorUtilityLibrary','AssetEditorSubsystem','EditorLoadingAndSavingUtils','NavigationSystemModuleConfig']
r={}
for name in names:
    cls=getattr(unreal,name,None)
    if cls:
        r[name]={n:str(getattr(cls,n).__doc__) for n in dir(cls) if not n.startswith('_') and (name=='BlueprintGraphEditor' or any(s in n for s in ('navigation','build','console','editor','asset','play','screenshot','viewport')))}
(out/'api.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('API docs written')
