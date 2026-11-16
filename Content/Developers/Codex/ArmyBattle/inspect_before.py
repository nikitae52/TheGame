import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/ArmyBattle'
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'encounter_graphs':{},'scenarios':{},'hashes':{}}
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
for graph in unreal.BlueprintEditorLibrary.list_graphs(bp):
    g=unreal.BlueprintGraphEditor.get_graph_editor(graph)
    r['encounter_graphs'][graph.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[q.get_owning_node().get_name()+'.'+str(q.get_pin_name()) for q in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
registry=unreal.AssetRegistryHelpers.get_asset_registry()
assets=registry.get_assets_by_class(unreal.TopLevelAssetPath('/Script/TheGame','TGBattleScenario'),True)
for asset in assets:
    obj=asset.get_asset();battle=obj.get_editor_property('Battle')
    r['scenarios'][obj.get_path_name()]={'arena':str(battle.get_editor_property('ArenaMap')),
        'allies':[(str(s.get_editor_property('SquadId')),str(s.get_editor_property('UnitId')),s.get_editor_property('Count')) for s in battle.get_editor_property('Allies')],
        'enemies':[(str(s.get_editor_property('SquadId')),str(s.get_editor_property('UnitId')),s.get_editor_property('Count')) for s in battle.get_editor_property('Enemies')]}
for rel in ('Content/Prototype/Encounters/BP_WorldEncounter.uasset','Content/Prototype/NavigationTest/Maps/L_NavigationPlayground.umap','Content/TopDown/Lvl_TopDown.umap','Content/DT_HumanUnits.uasset','Content/BattleConstructor/Scenarios/DA_BattleDemo_Automatic.uasset'):
    r['hashes'][rel]=hashlib.sha256((root/rel).read_bytes()).hexdigest()
assert not r['playing'] and not r['dirty_maps'] and not r['dirty_content'],r
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r['scenarios']))
for graph,nodes in r['encounter_graphs'].items():
    for node in nodes:
        if any(w in node['title'] for w in ('Encounter','Combat','Battle')):print(graph,json.dumps(node))
