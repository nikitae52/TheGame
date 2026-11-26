"""Author the undead squads and their exploration actors on Mountain Traverse."""
import json

import unreal


ENCOUNTERS = '/Game/Prototype/MountainTraverse/Encounters'
PATROL_BLUEPRINT = '/Game/Prototype/Encounters/BP_WorldEncounter'
TRAINING_SKELETON = 'MT_Training_Skeleton'
PATROLS = {
    'A': (('Skeli',12),('Zombie',25),('Skeli_Archer',8)),
    'B': (('Skeli_Archer',8),('Skeli',22),('Zombie',15)),
    'C': (('Skeli',20),('Skeli_Archer',8),('Zombie',17)),
}


def prepare_monster_rows():
    assets = unreal.EditorAssetLibrary
    table = assets.load_asset('/Game/DT_HumanUnits')
    library = unreal.DataTableFunctionLibrary

    def read(target):
        return json.loads(library.export_data_table_to_json_string(target))

    original = read(table)
    rows = json.loads(json.dumps(original))
    indexed = {row['Name']:row for row in rows}
    peasant = indexed['Human_Peasant']
    melee = "/Script/CoreUObject.Class'/Script/TheGame.TGCombatAction_Melee'"
    for unit in ('Skeli','Skeli_Archer','Zombie'):
        if indexed[unit]['MeleeActionClass'] in ('None',''):
            indexed[unit]['MeleeActionClass'] = melee
    if TRAINING_SKELETON not in indexed:
        student = dict(indexed['Skeli'],Name=TRAINING_SKELETON)
        for field in ('Leadership','MaxHealth','Initiative','Speed','AttackRating','MinDamage','MaxDamage',
                      'AttackRange','ArmorPenetration','CritChance','CritMultiplier','DefenseRating','DodgeChance',
                      'MaxRetaliations','DefaultSquadSize'):
            student[field] = peasant[field]
        indexed[TRAINING_SKELETON] = student
        rows.append(student)
    if rows!=original:
        struct = library.get_data_table_row_struct(table)
        text = json.dumps(rows,ensure_ascii=False)
        scratch = unreal.new_object(unreal.DataTable)
        assert library.fill_data_table_from_json_string(scratch,text,struct) and read(scratch)==rows
        table.modify()
        assert library.fill_data_table_from_json_string(table,text,struct) and read(table)==rows
        assert assets.save_loaded_asset(table,False)
    return indexed


def assign_monster_battle(actor, scenario_name, encounter_id, squads, start_hexes=None):
    assets = unreal.EditorAssetLibrary
    path = ENCOUNTERS+'/'+scenario_name
    scenario = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if scenario:
        battle = scenario.battle
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class',unreal.TGBattleScenario.static_class())
        scenario = unreal.AssetToolsHelpers.get_asset_tools().create_asset(scenario_name,ENCOUNTERS,unreal.TGBattleScenario,factory)
        battle = assets.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic').battle
    assert scenario
    battle.encounter_id = encounter_id
    battle.allies = []
    battle.enemies = [unreal.TGBattleSquad(squad_id=f'{encounter_id}_{index}',unit_id=unit,count=count)
                      for index,(unit,count) in enumerate(squads,1)]
    if start_hexes is not None:
        ally_hexes, enemy_hexes = start_hexes
        layout = battle.layout
        layout.ally_start_hexes = [unreal.TGBattleHex(q=q,r=r) for q,r in ally_hexes]
        layout.enemy_start_hexes = [unreal.TGBattleHex(q=q,r=r) for q,r in enemy_hexes]
        battle.layout = layout
    scenario.modify()
    scenario.battle = battle
    assert assets.save_loaded_asset(scenario,False)
    hover = actor.get_component_by_class(unreal.TGEnemyHoverComponent)
    assert hover
    if hover.get_editor_property('battle_scenario') != scenario:
        hover.modify()
        hover.set_editor_property('battle_scenario',scenario)


def dress_skeleton(actor, row, height):
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    capsule = actor.get_component_by_class(unreal.CapsuleComponent)
    artwork = unreal.load_asset(row['DefaultMesh'].split("'")[1])
    template_class = unreal.load_class(None,row['UnitClass'].split("'")[1])
    template = unreal.get_default_object(template_class).get_component_by_class(unreal.SkeletalMeshComponent)
    assert mesh and capsule and artwork and template and template.anim_class

    actor.modify()
    mesh.modify()
    mesh.set_skeletal_mesh_asset(artwork)
    mesh.set_editor_property('override_materials',[])
    bounds = artwork.get_bounds()
    scale = height/(2*bounds.box_extent.z)
    foot = (bounds.origin.z-bounds.box_extent.z)*scale
    mesh.set_relative_scale3d(unreal.Vector(scale,scale,scale))
    mesh.set_relative_location(unreal.Vector(0,0,2-capsule.get_unscaled_capsule_half_height()-foot),False,True)
    mesh.set_relative_rotation(template.get_editor_property('relative_rotation'),False,True)
    mesh.set_anim_instance_class(template.anim_class)

    socket = 'MainWeapon_Socket'
    assert mesh.does_socket_exist(socket),artwork.get_path_name()
    weapon = next((component for component in actor.get_components_by_class(unreal.StaticMeshComponent)
                   if component.get_name()=='EncounterWeapon'),None)
    if not weapon:
        sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        api = unreal.SubobjectDataBlueprintFunctionLibrary
        handles = sub.k2_gather_subobject_data_for_instance(actor)
        parent = next(handle for handle in handles if api.get_object(api.get_data(handle))==mesh)
        added,reason = sub.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=parent,
            new_class=unreal.StaticMeshComponent))
        assert api.is_handle_valid(added),str(reason)
        assert sub.rename_subobject(added,unreal.Text('EncounterWeapon'))
        weapon = api.get_object(api.get_data(added))
    weapon.modify()
    weapon.set_static_mesh(unreal.load_asset(row['MainWeapon'].split("'")[1]))
    weapon.set_collision_profile_name('NoCollision')
    weapon.set_editor_property('can_ever_affect_navigation',False)
    keep = unreal.AttachmentRule.KEEP_RELATIVE
    weapon.attach_to_component(mesh,socket,keep,keep,keep,False)
    weapon.set_relative_transform(unreal.Transform(),False,True)


def configure_monster_patrol(actor, suffix, rows):
    squads = PATROLS[suffix]
    assign_monster_battle(actor,'DA_MT_Patrol_'+suffix,'MT_Patrol_'+suffix,squads)
    dress_skeleton(actor,rows[squads[0][0]],166.)


def wire_patrol_battle_start():
    assets = unreal.EditorAssetLibrary
    blueprint = assets.load_asset(PATROL_BLUEPRINT)
    graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(blueprint,'EventGraph')
    if any(node.get_node_title().replace(' ','')=='TryStartBattle' for node in graph.list_all_nodes()):
        return
    default = next(node for node in graph.list_all_nodes() if node.get_node_title()=='BeginEncounter')
    old_enter = default.find_input_pin('execute')
    cast_out, = old_enter.list_connected_pins()
    p = default.get_node_pos()
    default.set_node_pos(unreal.IntPoint(p.x+480,p.y+270))
    start = graph.add_call_function_node('/Script/TheGame.TGEnemyHoverComponent.TryStartBattle')
    controller = graph.add_call_function_node('/Script/Engine.GameplayStatics.GetPlayerController')
    hover = graph.add_get_member_variable_node('EnemyHover')
    valid = graph.add_call_function_node('/Script/Engine.KismetSystemLibrary.IsValid')
    branch = graph.add_branch_node()
    for node,offset in ((start,(480,0)),(controller,(215,250)),(hover,(-40,160)),(valid,(190,150)),(branch,(180,0))):
        node.set_node_pos(unreal.IntPoint(p.x+offset[0],p.y+offset[1]))
    hover_out = hover.find_output_pin('EnemyHover')
    assert hover_out.try_create_connection(start.find_input_pin('self'))
    assert hover_out.try_create_connection(valid.find_input_pin('Object'))
    assert controller.find_output_pin('ReturnValue').try_create_connection(start.find_input_pin('PlayerController'))
    assert valid.find_output_pin('ReturnValue').try_create_connection(branch.find_input_pin('Condition'))
    assert cast_out.break_single_pin_link(old_enter)
    assert cast_out.try_create_connection(branch.find_input_pin('execute'))
    assert branch.find_output_pin('then').try_create_connection(start.find_input_pin('execute'))
    assert branch.find_output_pin('else').try_create_connection(old_enter)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    assert not graph.list_nodes_with_errors()
    assert assets.save_loaded_asset(blueprint,False)
