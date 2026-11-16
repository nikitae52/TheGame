import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TravelIntegration'
r={}
for label,path in [('controller','/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController'),('menu','/Game/Prototype/UI/WBP_RecruitmentMenu')]:
    bp=unreal.load_asset(path);cls=bp.generated_class()
    info={'bindings':[],'functions':sorted({o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==cls and o.get_class().get_name()=='Function'})}
    try:
        objects=[]
        for name in ('InputKeyDelegateBinding','ComponentDelegateBinding'):
            typ=type(unreal.get_default_object(unreal.load_class(None,'/Script/Engine.'+name)))
            objects.extend(o for o in unreal.ObjectIterator(typ) if o.get_outer()==cls)
        for obj in objects:
            item={'class':obj.get_class().get_name()}
            for prop in ('InputKeyDelegateBindings','ComponentDelegateBindings'):
                try:
                    item[prop]=[]
                    for s in obj.get_editor_property(prop):
                        entry={'function':str(s.get_editor_property('FunctionNameToBind')),'raw':str(s)}
                        item[prop].append(entry)
                except Exception:pass
            info['bindings'].append(item)
    except Exception as ex:info['error']=str(ex)
    r[label]=info
lib=type(unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetBlueprintLibrary')))
r['widgets_api']=str(lib.get_all_widgets_of_class.__doc__)
(out/'bindings.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:{'functions':v.get('functions',[])} for k,v in r.items() if isinstance(v,dict)}))
