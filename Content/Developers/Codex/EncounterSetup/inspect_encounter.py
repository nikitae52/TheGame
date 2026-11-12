import unreal, json
from pathlib import Path
root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()
out = root / 'Developers/Codex/EncounterSetup'
bp = unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
e = unreal.BlueprintEditorLibrary
p = unreal.BlueprintGraphPinLibrary
report = {'project': unreal.Paths.project_dir(), 'api': {}}
for cls in (e, p, unreal.LevelEditorSubsystem, unreal.AutomationLibrary):
    report['api'][cls.__name__] = {n: str(getattr(cls,n).__doc__) for n in dir(cls) if any(s in n for s in ('node','pin','graph','function','event','play','screenshot')) and not n.startswith('_')}
report['classes'] = [n for n in dir(unreal) if any(x in n for x in ('AIMove','NavMesh','EditorUtility','BlueprintGraph','GraphNode'))]
report['graphs'] = []
if bp:
    report['generated_class'] = str(bp.generated_class())
    report['status'] = str(bp.get_editor_property('status'))
    for g in e.list_graphs(bp):
        nodes = []
        for n in unreal.ObjectIterator(unreal.K2Node):
            if n.get_outer() == g:
                nodes.append({'name':n.get_name(),'title':e.get_node_title(n),'class':n.get_class().get_name(),'pins':[{'name':str(p.get_pin_name(pin)),'value':p.get_pin_value(pin),'links':[p.get_owning_node(c).get_name()+'.'+str(p.get_pin_name(c)) for c in p.list_connected_pins(pin)]} for pin in e.list_all_pins(n)]})
        report['graphs'].append({'name':g.get_name(),'path':g.get_path_name(),'nodes':nodes})
    cdo=unreal.get_default_object(bp.generated_class())
    report['defaults']={n:str(cdo.get_editor_property(n)) for n in ('ai_controller_class','auto_possess_ai','auto_possess_player')}
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
report['world']=world.get_path_name()
report['actors']=[{'name':a.get_name(),'label':a.get_actor_label(),'class':a.get_class().get_path_name(),'location':str(a.get_actor_location()),'scale':str(a.get_actor_scale3d())} for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if any(x in a.get_class().get_name() for x in ('Encounter','NavMesh','Recast','PlayerStart'))]
(out/'inspection.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('Encounter inspection written:',str(out/'inspection.json'))
