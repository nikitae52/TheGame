"""Read-only asset, rollback, source-scope and gameplay evidence check."""
import unreal,json,zipfile,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/SaveLoad';checks={};errors={};counts={}
def check(n,v):checks[n]=bool(v);assert v,n
check('not_in_play',not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
for name,parent,required in [
    ('WBP_SaveLoadMenu',unreal.TGSaveMenuWidget,['Text_Title','Text_Message','Text_Slot1','Text_Slot2','Text_Slot3','Text_Quick','Btn_Slot1','Btn_Slot2','Btn_Slot3','Btn_Quick','Btn_Save','Btn_Load','Btn_Close','Btn_MainMenu','ConfirmPanel','Text_Confirm','Btn_Confirm','Btn_Cancel']),
    ('WBP_SaveStatus',unreal.TGSaveStatusWidget,['Text_Message'])]:
    bp=unreal.load_asset('/Game/Prototype/UI/Save/'+name)
    tree=next(t for t in unreal.ObjectIterator(unreal.WidgetTree) if t.get_outer()==bp)
    widgets={w.get_name():w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
    check(name+'_correct_parent',isinstance(unreal.get_default_object(bp.generated_class()),parent))
    check(name+'_designer_controls',all(n in widgets for n in required))
    text=[w for w in widgets.values() if isinstance(w,unreal.TextBlock)]
    check(name+'_readable_wrapping',all(w.get_editor_property('auto_wrap_text') and w.get_editor_property('wrap_text_at')==0 for w in text))
    errors[name]={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    check(name+'_no_graph_errors',not any(errors[name].values()))
for name in ['runtime','fresh','final_runtime']:
    report=json.loads((out/(name+'.json')).read_text(encoding='utf-8'));counts[name]=len(report['checks'])
    check(name+'_gameplay_passed',report['passed'] and all(report['checks'].values()))
build=(root/'Saved/SaveLoadBuild.txt').read_bytes()
check('final_native_build_succeeded','Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace'))
changed=[]
with zipfile.ZipFile(root/'docs/rollback/before_save_load_2026-11-23.zip') as archive:
    manifest=json.loads(archive.read('manifest.json'))['files']
    check('rollback_archive_intact',archive.testzip() is None and all(hashlib.sha256(archive.read(n)).hexdigest()==m['sha256'] for n,m in manifest.items()))
    for n,m in manifest.items():
        if hashlib.sha256((root/n).read_bytes()).hexdigest()!=m['sha256']:changed.append(n)
    expected={
        'Source/TheGame/'+p+'/'+n+ext for p,n,extensions in [
            ('Public','TGHeroStateSubsystem',['.h']),('Private','TGHeroStateSubsystem',['.cpp']),
            ('Public','TGQuest',['.h']),('Private','TGQuest',['.cpp']),
            ('Public','JRPGPrototype',['.h']),('Private','JRPGPrototype',['.cpp']),
            ('Private','TGMainMenuWidget',['.cpp']),('Private','TGIntroScreen',['.cpp'])] for ext in extensions}
    check('only_intended_existing_source_changes',set(changed)==expected)
    check('main_menu_art_asset_unchanged','Content/Intro/UI/FantasyMenu/WBP_MainMenu.uasset' not in changed)
check('no_dirty_maps',not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())
check('no_dirty_assets',not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
check('test_saves_restored',not (out/'slot_baseline.json').exists())
baseline=json.loads((out/'last_slot_baseline.json').read_text(encoding='utf-8'))
import base64
folder=root/'Saved/SaveGames/Campaign'
check('test_slot_bytes_match_original',all((folder/n).read_bytes()==base64.b64decode(b) if b is not None else not (folder/n).exists() for n,b in baseline.items()))
data=dict(passed=all(checks.values()),checks=checks,gameplay_check_counts=counts,changed_existing_files=changed,blueprint_errors=errors)
(out/'verification.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
print('SAVE_LOAD_VERIFIED',json.dumps(data))
