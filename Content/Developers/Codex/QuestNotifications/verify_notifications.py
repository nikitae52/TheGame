import unreal,json,hashlib,zipfile
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/QuestNotifications'
checks={}
def check(name,value):checks[name]=bool(value);assert value,name
bp=unreal.load_asset('/Game/Prototype/UI/Quests/WBP_QuestNotification')
tree=next(t for t in unreal.ObjectIterator(unreal.WidgetTree) if t.get_outer()==bp)
controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
check('separate_editable_notification_designer',all(isinstance(controls.get(n),unreal.TextBlock) for n in ['Text_Status','Text_Title','Text_Detail']))
check('no_interactive_controls',not any(isinstance(w,(unreal.Button,unreal.EditableText,unreal.CheckBox)) for w in controls.values()))
check('text_uses_actual_width',all(controls[n].get_editor_property('auto_wrap_text') and controls[n].get_editor_property('wrap_text_at')==0 for n in ['Text_Status','Text_Title','Text_Detail']))
defaults=unreal.get_default_object(bp.generated_class())
check('five_second_readable_duration',defaults.get_editor_property('DisplayDuration')==5 and defaults.get_editor_property('FadeInDuration')+defaults.get_editor_property('FadeOutDuration')<5)
errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
check('no_blueprint_graph_errors',not any(errors.values()))
for name,journal,title,reward in [('DA_Quest_ClearPatrols','Безопасные дороги','Безпечні дороги',750),('DA_Quest_VillagerTreasure','Забытый тайник','Забутий сховок',200)]:
    data=unreal.load_asset('/Game/Prototype/Quests/'+name)
    check(name+'_ukrainian_notice_title',str(data.notification_title)==title)
    check(name+'_existing_journal_title_unchanged',str(data.title)==journal)
    check(name+'_actual_reward_unchanged',data.gold_reward==reward)
runtime=json.loads((out/'runtime.json').read_text(encoding='utf-8'))
check('notification_gameplay_checks_passed',runtime['passed'] and all(runtime['checks'].values()))
build=(root/'Saved/QuestNotificationBuild.txt').read_bytes()
check('native_build_succeeded','Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace'))
with zipfile.ZipFile(root/'docs/rollback/before_quest_notifications_2026-11-23.zip') as z:
    check('checkpoint_intact',z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==m['sha256'] for n,m in json.loads(z.read('manifest.json'))['files'].items()))
check('no_unsaved_maps',not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())
check('no_unsaved_assets',not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
(out/'verification.json').write_text(json.dumps({'passed':all(checks.values()),'checks':checks,'blueprint_errors':errors},indent=2),encoding='utf-8')
print('QUEST_NOTIFICATION_VERIFIED',json.dumps(checks))
