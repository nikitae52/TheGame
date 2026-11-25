import unreal,json,zipfile,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/Quests'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
checks={}
def check(n,v):checks[n]=bool(v);assert v,n
def valid(q):return q.validate_quest() is not None
main=unreal.load_asset('/Game/Prototype/Quests/DA_Quest_ClearPatrols')
side=unreal.load_asset('/Game/Prototype/Quests/DA_Quest_VillagerTreasure')
check('authored_definitions_valid',valid(main) and valid(side))
bad=unreal.TGQuestDefinition()
check('empty_definition_rejected',not valid(bad))
def reset_bad():
    for p in ['QuestId','Title','Objectives','GoldReward','bAutoStart','AutoStartMap']:bad.set_editor_property(p,main.get_editor_property(p))
reset_bad();bad.set_editor_property('QuestId','None');check('empty_id_rejected',not valid(bad))
reset_bad();bad.set_editor_property('GoldReward',-1);check('negative_reward_rejected',not valid(bad))
reset_bad();bad.set_editor_property('AutoStartMap',None);check('auto_start_needs_map',not valid(bad))
reset_bad();bad.set_editor_property('Objectives',[]);check('empty_objectives_rejected',not valid(bad))
reset_bad();obj=bad.objectives[0].copy();obj.set_editor_property('Targets',[]);bad.set_editor_property('Objectives',[obj]);check('empty_targets_rejected',not valid(bad))
reset_bad();obj=bad.objectives[0].copy();obj.set_editor_property('Targets',[obj.targets[0],obj.targets[0]]);bad.set_editor_property('Objectives',[obj]);check('duplicate_targets_rejected',not valid(bad))
reset_bad();obj=bad.objectives[0].copy();target=obj.targets[0].copy();target.set_editor_property('Map',None);obj.set_editor_property('Targets',[target]);bad.set_editor_property('Objectives',[obj]);check('target_without_map_rejected',not valid(bad))
reset_bad();obj=bad.objectives[0].copy();target=obj.targets[0].copy();target.set_editor_property('TargetId','None');obj.set_editor_property('Targets',[target]);bad.set_editor_property('Objectives',[obj]);check('target_without_id_rejected',not valid(bad))
reset_bad();bad.set_editor_property('Objectives',[bad.objectives[0],bad.objectives[0]]);check('duplicate_objective_ids_rejected',not valid(bad))
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
enemies=unreal.GameplayStatics.get_all_actors_of_class(world,enemy_class)
treasures=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGBuriedTreasure)
for quest in [main,side]:
    for objective in quest.objectives:
        candidates=enemies if objective.type==unreal.TGQuestObjectiveType.DEFEAT_ENCOUNTER else treasures
        prop='EncounterId' if objective.type==unreal.TGQuestObjectiveType.DEFEAT_ENCOUNTER else 'TreasureId'
        for target in objective.targets:
            check('unique_live_target_'+str(target.target_id),len([a for a in candidates if a.get_editor_property(prop)==target.target_id])==1)
            check('correct_map_'+str(target.target_id),target.get_editor_property('Map')==world)
check('main_targets_exactly_three_new_encounters',{str(t.target_id) for t in main.objectives[0].targets}=={'Navigation_Playground_Encounter_02','Navigation_Playground_Encounter_03','Navigation_Playground_Encounter_04'})
check('side_target_is_south_cache',str(side.objectives[0].targets[0].target_id)=='Playground_Treasure_South')
villagers=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGQuestVillager)
check('one_non_trading_villager',len(villagers)==1 and not isinstance(villagers[0],unreal.TGRecruiter))
check('villager_offers_side_quest',list(villagers[0].quest_offers)==[side])
check('villager_dialogue_valid',villagers[0].dialogue.validate_dialogue() is not None)
errors={}
for path in ['/Game/Prototype/NPC/BP_QuestVillager','/Game/Prototype/NPC/BP_RecruiterNPC','/Game/Prototype/UI/ContextMenu/WBP_NPCContextMenu','/Game/Prototype/UI/Dialogue/WBP_Dialogue','/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController']:
    bp=unreal.load_asset(path)
    errors[path]={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
check('no_blueprint_errors',not any(any(e.values()) for e in errors.values()))
journal=unreal.load_asset('/Game/UI/QuestJournal/WBP_QuestJournal')
tree=next(t for t in unreal.ObjectIterator(unreal.WidgetTree) if t.get_outer()==journal)
controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
check('journal_live_text_wraps_to_actual_width',all(controls[n].get_editor_property('wrap_text_at')==0 and controls[n].get_editor_property('auto_wrap_text') for n in ['Text_Objectives','Text_Description','Text_Reward']))
with zipfile.ZipFile(root/'docs/rollback/before_quest_journal_wrap_2026-11-22.zip') as z:
    check('journal_checkpoint_intact',z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==m['sha256'] for n,m in json.loads(z.read('manifest.json'))['files'].items()))
with zipfile.ZipFile(root/'docs/rollback/before_quests_2026-11-22.zip') as z:
    check('checkpoint_intact',z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==m['sha256'] for n,m in json.loads(z.read('manifest.json'))['files'].items()))
for file in ['runtime.json','edge_cases.json','authoring.json']:
    r=json.loads((out/file).read_text(encoding='utf-8'));check(file+'_passed',r['passed'] and all(r['checks'].values()))
build=(root/'Saved/QuestBuild.txt').read_bytes()
check('native_build_succeeded','Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace'))
check('no_dirty_maps',not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())
check('no_dirty_assets',not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
(out/'verification.json').write_text(json.dumps({'passed':all(checks.values()),'checks':checks,'blueprint_errors':errors},indent=2),encoding='utf-8')
print('QUEST_VERIFIED',json.dumps(checks))
