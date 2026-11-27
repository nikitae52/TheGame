"""Mountain Traverse gameplay pass. Executed by create_unreal_blockout with its editor context."""
site_positions={k:unreal.Vector(*p) for k,p in json.loads((SOURCE/'site_positions.json').read_text()).items()}


def properties(obj, **values):
    for key,value in values.items():
        obj.set_editor_property(key,value)
    return obj


def site_material(role, color, glow):
    name='M_MT_'+role
    path=FOLDER+'/Materials'
    if assets.does_asset_exist(path+'/'+name):
        return assets.load_asset(path+'/'+name)
    material=tools.create_asset(name,path,unreal.Material,unreal.MaterialFactoryNew())
    lib=unreal.MaterialEditingLibrary
    for slot,rgb in [(unreal.MaterialProperty.MP_BASE_COLOR,color),(unreal.MaterialProperty.MP_EMISSIVE_COLOR,glow)]:
        node=lib.create_material_expression(material,unreal.MaterialExpressionConstant3Vector)
        node.set_editor_property('constant',unreal.LinearColor(*rgb,1))
        lib.connect_material_property(node,'',slot)
    rough=properties(lib.create_material_expression(material,unreal.MaterialExpressionConstant),r=.84 if role in ('Basalt','GrottoStone') else .34)
    lib.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(material)
    return material


for role,color,glow in [
    ('Basalt',(.054,.022,.074),(.012,.002,.018)),
    ('Amethyst',(.13,.015,.31),(.31,.019,.84)),
    ('Violet',(.31,.033,.55),(.68,.042,1.40)),
    ('Lilac',(.54,.19,.73),(.98,.27,1.76)),
    ('Vein',(.70,.38,.94),(5.1,1.8,9.3)),
]:
    palette[role]=site_material(role,color,glow)
weathered_path=FOLDER+'/Winter/M_MT_SnowAndRock'
palette['Weathered']=assets.load_asset(weathered_path) if assets.does_asset_exist(weathered_path) else palette['Stone']
grotto=import_mesh('SM_MT_CrystalGrotto',True)
outcrop_path=FOLDER+'/Meshes/SM_MT_ArcaneOutcrop'
new_outcrop=not assets.does_asset_exist(outcrop_path)
outcrop=import_mesh('SM_MT_ArcaneOutcrop',True) if new_outcrop else assets.load_asset(outcrop_path)
seal=import_mesh('SM_MT_CrystalSeal',True)
spent=import_mesh('SM_MT_SpentCrystal',False)
chip=import_mesh('SM_MT_FlyingShard',False)
rock=spawn(unreal.StaticMeshActor,'Crystal_Grotto','01 Terrain',unreal.Vector(6300,6000,4700))
rock.static_mesh_component.set_static_mesh(grotto)
rock.static_mesh_component.set_collision_profile_name('BlockAll')
rock.static_mesh_component.set_material(0,site_material('GrottoStone',(.21,.24,.28),(.014,.018,.024)))
for name,pos,strength,radius in [('Grotto_EntranceDaylight',(3970,5930,5250),145,2150),
                                 ('Grotto_ChamberDaylight',(5540,6360,5390),95,2300)]:
    daylight=spawn(unreal.PointLight,name,'01 Terrain',unreal.Vector(*pos))
    daylight.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    daylight.light_component.set_light_color(unreal.LinearColor(.75,.82,1.0,1))
    daylight.light_component.set_intensity(strength)
    daylight.light_component.set_editor_property('attenuation_radius',radius)
    daylight.light_component.set_editor_property('cast_shadows',False)
assert assets.save_loaded_asset(rock.static_mesh_component.get_material(0),True)
light=spawn(unreal.PointLight,'Grotto_CrystalBounce','04 Encounter and Crystal Sites',site_positions['Crystal_03_Cluster']+unreal.Vector(-240,-70,315))
light.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
light.light_component.set_light_color(unreal.LinearColor(.56,.25,1.0,1))
light.light_component.set_intensity(14)
light.light_component.set_editor_property('source_radius',85)
light.light_component.set_editor_property('attenuation_radius',1000)
light.light_component.set_editor_property('cast_shadows',False)
exit_fill=spawn(unreal.PointLight,'Grotto_ReturnDaylight','01 Terrain',unreal.Vector(7200,4900,5310))
exit_fill.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
exit_fill.light_component.set_light_color(unreal.LinearColor(.57,.71,1,1))
exit_fill.light_component.set_intensity(24)
exit_fill.light_component.set_editor_property('attenuation_radius',1500)
exit_fill.light_component.set_editor_property('cast_shadows',False)
for mesh in [spent,chip,grotto,seal]+([outcrop] if new_outcrop else []):
    assert assets.save_loaded_asset(mesh,False)

prefab_name='BP_ArcaneCrystalCluster'
prefab_path=FOLDER+'/Blueprints/'+prefab_name
hint_path=FOLDER+'/UI/WBP_CrystalHint'
if not assets.does_asset_exist(hint_path):
    factory=properties(unreal.WidgetBlueprintFactory(),parent_class=unreal.UserWidget.static_class())
    ui=tools.create_asset('WBP_CrystalHint',FOLDER+'/UI',unreal.WidgetBlueprint,factory)
    tree=unreal.TGWidgetEditingLibrary.get_designer_tree(ui)
    frame=unreal.Border(outer=tree,name='HintPanel')
    frame.set_brush_color(unreal.LinearColor(.023,.009,.045,.90))
    frame.set_padding(unreal.Margin(10,5,10,5))
    frame.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    frame.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    caption=unreal.TextBlock(outer=tree,name='HintText')
    caption.set_text('Щоб знищити кристал - переможіть противника поруч')
    caption.set_editor_property('justification',unreal.TextJustify.CENTER)
    caption.set_auto_wrap_text(True)
    caption.set_font(properties(unreal.SlateFontInfo(),font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=15))
    frame.set_content(caption)
    unreal.TGWidgetEditingLibrary.set_designer_root(tree,frame)
    unreal.BlueprintEditorLibrary.compile_blueprint(ui)
    assert assets.save_loaded_asset(ui,False)
if assets.does_asset_exist(prefab_path):
    prefab=unreal.load_asset(prefab_path)
    if not isinstance(unreal.get_default_object(prefab.generated_class()),unreal.TGGuardedCrystal):
        unreal.BlueprintEditorLibrary.reparent_blueprint(prefab,unreal.TGGuardedCrystal.static_class())
        unreal.BlueprintEditorLibrary.compile_blueprint(prefab)
        existing.update({a.get_actor_label():a for a in actors.get_all_level_actors()})
else:
    factory=properties(unreal.BlueprintFactory(),parent_class=unreal.TGGuardedCrystal.static_class())
    prefab=tools.create_asset(prefab_name,FOLDER+'/Blueprints',unreal.Blueprint,factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(prefab)
prefab.modify()
cdo=unreal.get_default_object(prefab.generated_class())
cdo.modify()
properties(cdo,fragment_mesh=chip)
cdo.rubble.set_static_mesh(spent)
cdo.hint.set_editor_property('widget_class',assets.load_blueprint_class(hint_path))
template=cdo.static_mesh_component
template.modify()
template.set_static_mesh(outcrop)
template.set_collision_profile_name('BlockAll')
assert assets.save_loaded_asset(prefab,False)
for suffix in 'ABC':
    decoration=existing.get('Patrol_'+suffix+'_Shards')
    if decoration and decoration.get_class()==prefab.generated_class():
        assert actors.destroy_actor(decoration)
main_crystals=[]
for label,suffix,width,height,yaw in [('Crystal_01_Cluster','A',2.15,3.6,25),('Crystal_02_Cluster','B',2.4,4.1,148),
                                      ('Crystal_03_Cluster','C',1.0,1.0,16)]:
    instance=spawn(prefab.generated_class(),label,'04 Encounter and Crystal Sites',site_positions[label],unreal.Rotator(yaw=yaw))
    instance.set_actor_scale3d(unreal.Vector(width,width,height))
    instance.rubble.modify()
    instance.rubble.set_static_mesh(spent)
    properties(instance,guardian_id='MT_Patrol_'+suffix,glow_light=light if suffix=='C' else None)
    instance.static_mesh_component.set_static_mesh(seal if suffix=='C' else outcrop)
    instance.rubble.set_relative_scale3d(unreal.Vector(3.2,3.2,1.6) if suffix=='C' else unreal.Vector(1,1,1))
    main_crystals.append(instance)

growth_script=ROOT/'LevelReferences/place_crystal_growths.py'
exec(compile(growth_script.read_text(encoding='utf-8'),str(growth_script),'exec'))
palette['GrowthHalo']=growth_halo_material(FOLDER+'/Materials')
growth_visual=import_mesh('SM_MT_ArcaneGrowth',False)
growth_nanite=growth_visual.get_editor_property('nanite_settings')
if growth_nanite.get_editor_property('enabled'):
    growth_nanite.set_editor_property('enabled',False)
    growth_visual.set_editor_property('nanite_settings',growth_nanite)
assert assets.save_loaded_asset(growth_visual,False)
playable_relief=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='Playable_Relief')
print('Crystal growths per patrol:',place_crystal_growths(world,rock,playable_relief,main_crystals,outcrop,growth_visual))

upper,lower=site_positions['Drop_Upper'],site_positions['Drop_Lower']
link=spawn(unreal.NavLinkProxy,'Grotto_OneWayDrop','03 Route and Overlook',upper)
point=properties(unreal.NavigationLink(),left=unreal.Vector(0,0,10),right=lower-upper+unreal.Vector(0,0,10),
                 direction=unreal.NavLinkDirection.LEFT_TO_RIGHT,snap_radius=110)
link.set_editor_property('point_links',[point])


def bp_actor(bp,label,site,yaw=0,height=0):
    cls=assets.load_blueprint_class('/Game/Prototype/'+bp)
    return spawn(cls,label,'06 Gameplay',landmarks[site]+unreal.Vector(0,0,height),unreal.Rotator(yaw=yaw))


def dressed(actor,path,height,idle=None):
    body=next(c for c in actor.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name() in ('NPCMesh','VillagerMesh'))
    mesh=unreal.load_asset(path)
    body.modify()
    body.set_skeletal_mesh_asset(mesh)
    body.set_editor_property('override_materials',[])
    scale=height/(2*mesh.get_bounds().box_extent.z)
    body.set_relative_scale3d(unreal.Vector(scale,scale,scale))
    body.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    body.set_editor_property('animation_data',properties(unreal.SingleAnimationPlayData(),
        anim_to_play=unreal.load_asset(idle) if idle else None,saved_looping=True,saved_playing=True))


recruiter=bp_actor('NPC/BP_RecruiterNPC','Camp_RecruitingOfficer','Camp_Recruiter',35)
dressed(recruiter,'/Game/Characters/Archer/Ranger_mesh/SK_RoyalGuard_Body',182,
        '/Game/Characters/Archer/Ranger_mesh/Animations/royal_idle')
officer_body=next(c for c in recruiter.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name()=='NPCMesh')
officer_body.set_relative_rotation(unreal.Rotator(yaw=-90),False,True)
villager=bp_actor('NPC/BP_QuestVillager','Camp_TreasureQuestGiver','Camp_DigNPC',160)
dressed(villager,'/Game/Characters/Peasant/body',149)

def dress_camp(actor):
    # Reuse the battle unit's modular face, socket and card meshes on this placed NPC.
    table=unreal.load_asset('/Game/DT_HumanUnits')
    rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    row=next(r for r in rows if r['Name']=='Human_Peasant')
    face=row['AppearanceProfiles'][0]
    sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    api=unreal.SubobjectDataBlueprintFunctionLibrary
    def add(parent,cls,name,asset,transform,socket='None'):
        handles=sub.k2_gather_subobject_data_for_instance(actor)
        handle=next(h for h in handles if api.get_object(api.get_data(h))==parent)
        comp=next((c for c in actor.get_components_by_class(cls) if c.get_name()==name),None)
        if not comp:
            child,why=sub.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=handle,new_class=cls))
            assert api.is_handle_valid(child),why
            sub.rename_subobject(child,unreal.Text(name))
            comp=api.get_object(api.get_data(child))
        comp.modify()
        mesh=unreal.load_asset(asset.split("'")[1])
        if cls==unreal.SkeletalMeshComponent:
            comp.set_skeletal_mesh_asset(mesh)
        else:
            comp.set_static_mesh(mesh)
        comp.set_collision_profile_name('NoCollision')
        comp.set_editor_property('can_ever_affect_navigation',False)
        rule=unreal.AttachmentRule.KEEP_RELATIVE
        comp.attach_to_component(parent,socket,rule,rule,rule,False)
        tr=unreal.Transform()
        for field,struct_type in [('Translation',unreal.Vector),('Rotation',unreal.Quat),('Scale3D',unreal.Vector)]:
            values=transform[field]
            tr.set_editor_property({'Translation':'translation','Rotation':'rotation','Scale3D':'scale3d'}[field],
                                   struct_type(*(values[k] for k in ('XYZW' if field=='Rotation' else 'XYZ'))))
        comp.set_relative_transform(tr,False,True)
        return comp
    actor.modify()
    body=next(c for c in actor.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name()=='VillagerMesh')
    head=add(body,unreal.SkeletalMeshComponent,'VillagerFace',face['HeadMesh'],row['SkeletalHeadTransform'],'neck_01')
    for key,name in [('CompatibleHairs','VillagerHair'),('CompatibleEyebrows','VillagerBrows')]:
        part=next((v for v in face[key] if v['Mesh']!='None'),None)
        if part: add(head,unreal.StaticMeshComponent,name,part['Mesh'],part['RelativeOffset'])


dress_camp(villager)
fill=spawn(unreal.PointLight,'Camp_OfficerFill','02 Camp',unreal.Vector(-4430,-9375,760))
fill.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
fill.light_component.set_light_color(unreal.LinearColor(1,.85,.68,1))
fill.light_component.set_intensity(32)
fill.light_component.set_editor_property('source_radius',110)
fill.light_component.set_editor_property('attenuation_radius',650)
treasure=bp_actor('Treasure/BP_BuriedTreasure','Cache_EndOfSpur','Dig_Shelf')
properties(treasure,treasure_id='MT_DigCache',gold_amount=500)
monster_script = ROOT/'LevelReferences/place_monster_encounters.py'
exec(compile(monster_script.read_text(encoding='utf-8'),str(monster_script),'exec'))
monster_rows = prepare_monster_rows()
wire_patrol_battle_start()
existing.update({a.get_actor_label():a for a in actors.get_all_level_actors()})
for suffix,yaw in [('A',-113),('B',-65),('C',-159)]:
    enemy=bp_actor('Encounters/BP_WorldEncounter','MountainPatrol_'+suffix,'Encounter_'+suffix,yaw,90)
    enemy.set_actor_location(site_positions['Guardian_'+suffix]+unreal.Vector(0,0,90),False,True)
    properties(enemy,EncounterId='MT_Patrol_'+suffix)
    configure_monster_patrol(enemy,suffix,monster_rows)

training_script = ROOT/'LevelReferences/place_training_encounter.py'
exec(compile(training_script.read_text(encoding='utf-8'),str(training_script),'exec'))
place_training_encounter(landmarks['Encounter_A'],monster_rows)

def data_asset(name,cls):
    directory=FOLDER+'/Quests'
    if assets.does_asset_exist(directory+'/'+name):
        return unreal.load_asset(directory+'/'+name)
    factory=properties(unreal.DataAssetFactory(),data_asset_class=cls.static_class())
    return tools.create_asset(name,directory,cls,factory)


def target(id,label):
    return properties(unreal.TGQuestTarget(),map=world,target_id=id,label=label)


types=unreal.TGQuestObjectiveType
main_quest=data_asset('DA_MT_ClearPatrols',unreal.TGQuestDefinition)
side_quest=data_asset('DA_MT_BuriedCache',unreal.TGQuestDefinition)
properties(main_quest,quest_id='MT_ClearPatrols',title='Очищення перевалу',
    description='Три арканні кристали отруюють перевал. Кожен живиться силою свого вартового загону. Переможіть вартових біля кожного кристала, щоб звільнити ці землі.',
    main_quest=True,auto_start=True,auto_start_map=world,auto_complete=True,gold_reward=750,
    objectives=[properties(unreal.TGQuestObjective(),objective_id='DefeatPatrols',text='Знищити кристали й очистити перевал',
        type=types.DEFEAT_ENCOUNTER,targets=[target('MT_Patrol_'+suffix,label) for suffix,label in
        [('A','Кристал на нижній полиці'),('B','Кристал західного кряжа'),('C','Кристал у печері')]])])
properties(side_quest,quest_id='MT_BuriedCache',title='Схованка за табором',
    description='Від селянина рушайте вузькою бічною стежкою на схід. Розкопайте схованку на галявині в кінці стежки та поверніться до нього.',
    gold_reward=200,objectives=[properties(unreal.TGQuestObjective(),objective_id='DigCache',
    text='Розкопати схованку в кінці бічної стежки',type=types.COLLECT_TREASURE,targets=[target('MT_DigCache','Стара схованка')])])
dialogue=data_asset('DA_MT_VillagerDialogue',unreal.TGDialogueAsset)
A=unreal.TGDialogueAction
C=unreal.TGDialogueQuestCondition
def choice(text,action=A.CONTINUE,next_id='None',condition=C.ALWAYS,quest=None):
    return properties(unreal.TGDialogueChoice(),text=text,action=action,next_node_id=next_id,quest_condition=condition,quest=quest)
def node(id,line,*choices):
    return properties(unreal.TGDialogueNode(),node_id=id,line=line,speaker='Селянин',choices=list(choices))
hint='За моєю спиною стежка звертає на схід. Іди нею до кінця. На галявині діставай лопату.'
properties(dialogue,entry_node_id='Greeting',nodes=[
    node('Greeting','Доброго дня, мандрівнику. Маєш хвилинку?',
         choice('Чим допомогти?',next_id='Offer',condition=C.AVAILABLE,quest=side_quest),
         choice('Нагадай дорогу.',next_id='Trail',condition=C.ACTIVE,quest=side_quest),
         choice('Я знайшов схованку.',A.TURN_IN_QUEST,'Thanks',quest=side_quest),
         choice('Бувай.',A.CLOSE)),
    node('Offer','Колись я закопав за табором золото. '+hint+' Золото твоє, а за звістку дам ще двісті.',
         choice('Я пошукаю.',A.ACCEPT_QUEST,'Trail',quest=side_quest),choice('Іншим разом.',A.CLOSE)),
    node('Trail',hint,choice('Зрозуміло.',A.CLOSE)),
    node('Thanks','Дякую! Ось обіцяні двісті золотих.',choice('До зустрічі.',A.CLOSE))])
properties(villager,display_name='Селянин',dialogue=dialogue,quest_offers=[side_quest])
for asset in [main_quest,side_quest,dialogue]:
    assert (asset.validate_dialogue() if asset==dialogue else asset.validate_quest()) is not None
    assert assets.save_loaded_asset(asset,False)
setup=spawn(unreal.TGQuestSetup,'Mountain_QuestSetup','06 Gameplay',landmarks['Camp_DigNPC'])
properties(setup,quests=[main_quest,side_quest],edit_quest=main_quest)
