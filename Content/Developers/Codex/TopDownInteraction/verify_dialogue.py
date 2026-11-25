import unreal,json,zipfile,hashlib
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/TopDownInteraction'
checks={};details={}
for name,required in [('WBP_Dialogue',['Text_Speaker','Text_Line','Box_Choices','Btn_Close']),('WBP_DialogueChoice',['Btn_Choice','Text_Choice'])]:
    bp=unreal.load_asset('/Game/Prototype/UI/Dialogue/'+name)
    tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==bp)
    controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
    checks[name+'_designer_saved']=all(n in controls for n in required)
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    checks[name+'_no_errors']=not any(errors.values())
    details[name]={'controls':sorted(controls),'errors':errors}
    if name=='WBP_Dialogue':
        cls=unreal.get_default_object(bp.generated_class()).get_editor_property('ChoiceClass')
        checks['designer_choice_class_assigned']=cls and cls.get_path_name()=='/Game/Prototype/UI/Dialogue/WBP_DialogueChoice.WBP_DialogueChoice_C'
data=unreal.load_asset('/Game/Prototype/Dialogue/DA_RecruiterDialogue')
checks['recruiter_data_saved']=len(data.get_editor_property('Nodes'))==2 and str(data.get_editor_property('EntryNodeId'))=='Greeting'
bp=unreal.load_asset('/Game/Prototype/NPC/BP_RecruiterNPC')
cdo=unreal.get_default_object(bp.generated_class())
checks['npc_data_assigned']=cdo.get_editor_property('Dialogue')==data
checks['npc_designer_class_assigned']=cdo.get_editor_property('DialogueWidgetClass').get_path_name()=='/Game/Prototype/UI/Dialogue/WBP_Dialogue.WBP_Dialogue_C'
menu=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_RecruiterContextMenu')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
titles=[''.join(c for c in n.get_node_title().lower() if c.isalnum()) for n in g.list_all_nodes()]
checks['talk_connected_in_blueprint']=any('talktorecruiter' in t for t in titles) and any('executedialogueaction' in t for t in titles)
checks['talk_graph_no_errors']=not g.list_nodes_with_errors()
for name in ['dialogue_runtime.json','dialogue_data_validation.json','separate_menus_runtime.json']:
    report=json.loads((out/name).read_text(encoding='utf-8'))
    checks[name]=report['passed'] and all(report['checks'].values())
with zipfile.ZipFile(root/'docs/rollback/before_dialogue_2026-11-21.zip') as z:
    m=json.loads(z.read('manifest.json'))
    checks['checkpoint_verified']=z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in m['files'].items())
build=(root/'Saved/DialogueBuild.txt').read_bytes()
checks['native_build_succeeded']='Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace')
checks['no_dirty_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_dirty_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report={'checks':checks,'passed':all(checks.values()),'assets':details}
(out/'dialogue_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],report
print('DIALOGUE_VERIFIED',len(checks),'checks')
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([unreal.load_asset('/Game/Prototype/UI/Dialogue/WBP_Dialogue'),data])
