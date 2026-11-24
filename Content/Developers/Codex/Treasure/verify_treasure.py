"""Saved map / Designer / native build / pre-change checkpoint and PIE results."""
import unreal,json,zipfile,hashlib
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/Treasure'
checks={};details={}
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
treasures=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGBuriedTreasure)
checks['test_map_has_two_treasures']=len(treasures)==2
checks['unique_stable_ids']=all(t.is_identity_unique() for t in treasures) and len({str(t.get_editor_property('TreasureId')) for t in treasures})==2
checks['gold_rewards_configured']=sorted(t.get_editor_property('GoldAmount') for t in treasures)==[250,500]
checks['placed_treasures_inherit_authored_materials']=all(t.get_editor_property('SignalMaterial')==unreal.load_asset('/Game/Prototype/Treasure/M_TreasureSignal') and t.get_editor_property('ExcavationMaterial')==unreal.load_asset('/Game/Prototype/Treasure/M_ExcavatedEarth') for t in treasures)
checks['effects_do_not_block_world']=all(m.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION for t in treasures for m in [t.get_editor_property('Signal'),t.get_editor_property('Excavation')])
window=unreal.load_asset('/Game/Prototype/UI/Treasure/WBP_TreasureFound')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==window)
controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
checks['editable_designer_saved']=all(n in controls for n in ['Text_Reward','Btn_Close','CoinSize','CoinScale','Image_Coins'])
checks['coin_image_has_persistent_size_constraint']=controls['Image_Coins'].get_parent()==controls['CoinScale'] and controls['CoinScale'].get_parent()==controls['CoinSize']
errors={}
for bp in [window,unreal.load_asset('/Game/Prototype/Treasure/BP_BuriedTreasure')]:
    errors[bp.get_name()]={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
checks['no_blueprint_errors']=not any(v for graphs in errors.values() for v in graphs.values())
with zipfile.ZipFile(root/'docs/rollback/before_treasure_2026-11-21.zip') as z:
    manifest=json.loads(z.read('manifest.json'))
    checks['checkpoint_integrity']=z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in manifest['files'].items())
    name='Content/UI/OpenWorld/WBP_OpenWorldUI.uasset'
    checks['original_shovel_designer_unchanged']=hashlib.sha256((root/name).read_bytes()).hexdigest()==manifest['files'][name]['sha256']
build=(root/'Saved/TreasureBuild.txt').read_bytes()
checks['native_build_succeeded']='Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace')
runtime=json.loads((out/'treasure_runtime.json').read_text(encoding='utf-8'))
checks['treasure_runtime_passed']=runtime['passed'] and all(runtime['checks'].values())
dialogue=json.loads((out.parent/'TopDownInteraction/dialogue_runtime.json').read_text(encoding='utf-8'))
checks['dialogue_hire_and_e_regression_passed']=dialogue['passed'] and all(dialogue['checks'].values())
checks['no_dirty_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_dirty_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report={'checks':checks,'passed':all(checks.values()),'errors':errors,'runtime_checks':len(runtime['checks']),'dialogue_checks':len(dialogue['checks']),'designer_controls':sorted(controls)}
(out/'treasure_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],report
print('TREASURE_VERIFIED',json.dumps(report['checks']))
