import unreal,json
from pathlib import Path
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
npcs=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)
setups=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestSetup)
print('QUEST_ACTORS',[(a.get_actor_label(),str(a.get_actor_location())) for a in npcs+setups])
print('QUEST_DIRTY',[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
assert len(npcs)==len(setups)==1
npc=npcs[0]
report={'main':'/Game/Prototype/Quests/DA_Quest_ClearPatrols','side':'/Game/Prototype/Quests/DA_Quest_VillagerTreasure','villager':npc.get_actor_label(),'villager_location':[-1450,-2100,0],'treasure_id':str(unreal.load_asset('/Game/Prototype/Quests/DA_Quest_VillagerTreasure').objectives[0].targets[0].target_id),'reused_mesh':npc.get_component_by_class(unreal.SkeletalMeshComponent).get_editor_property('skeletal_mesh_asset').get_path_name(),'main_reward':750,'side_reward':200,'menu':'/Game/Prototype/UI/ContextMenu/WBP_NPCContextMenu'}
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
(out/'assets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('QUEST_ASSETS',json.dumps(report))
