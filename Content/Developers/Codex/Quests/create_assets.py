"""Author two editable quests, a non-trading villager, its dialogue and its own Designer."""
import unreal,json
from pathlib import Path
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert all(p.get_name().startswith('/Game/Prototype/Quests/') for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().startswith('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.')
tools=unreal.AssetToolsHelpers.get_asset_tools();E=unreal.BlueprintEditorLibrary
folder='/Game/Prototype/Quests'
def struct(cls,**kwargs):
    o=cls()
    for k,v in kwargs.items():o.set_editor_property(k,v)
    return o
def data(name,cls,path=folder):
    if unreal.EditorAssetLibrary.does_asset_exist(path+'/'+name):return unreal.load_asset(path+'/'+name)
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',cls.static_class())
    return tools.create_asset(name,path,cls,factory)
def compile_save(bp):
    E.compile_blueprint(bp)
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in E.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
def save(asset):assert unreal.EditorAssetLibrary.save_loaded_asset(asset,False)
def target(id,label):return struct(unreal.TGQuestTarget,map=world,target_id=id,label=label)
def objective(id,text,type,targets):return struct(unreal.TGQuestObjective,objective_id=id,text=text,type=type,targets=targets)
T=unreal.TGQuestObjectiveType
main=data('DA_Quest_ClearPatrols',unreal.TGQuestDefinition)
for k,v in dict(quest_id='ClearPatrols',title='Безопасные дороги',description='Разбейте три вражеских отряда, перекрывших дороги. Остальных противников уничтожать для этого задания не требуется.',main_quest=True,auto_start=True,auto_start_map=world,auto_complete=True,gold_reward=750,objectives=[objective('DefeatPatrols','Уничтожить указанные отряды',T.DEFEAT_ENCOUNTER,[target('Navigation_Playground_Encounter_02','Отряд за длинной стеной'),target('Navigation_Playground_Encounter_03','Отряд у северного прохода'),target('Navigation_Playground_Encounter_04','Отряд на восточной дороге')])]).items():main.set_editor_property(k,v)
treasures=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGBuriedTreasure)
treasure=min(treasures,key=lambda a:(a.get_actor_location()-unreal.Vector(-800,-1600,0)).length())
assert (treasure.get_actor_location()-unreal.Vector(-800,-1600,0)).length()<5
side=data('DA_Quest_VillagerTreasure',unreal.TGQuestDefinition)
for k,v in dict(quest_id='VillagerTreasure',title='Забытый тайник',description='Селянин рассказал о старом тайнике к востоку от рекрутера, на южной стороне дороги. Найдите и раскопайте его, затем вернитесь к селянину.',gold_reward=200,objectives=[objective('DigCache','Раскопать тайник селянина',T.COLLECT_TREASURE,[target(treasure.get_editor_property('TreasureId'),'Старый тайник у южной дороги')])]).items():side.set_editor_property(k,v)
for q in [main,side]:
    result=q.validate_quest();assert result is not None,result
    save(q)

conversation=data('DA_VillagerDialogue',unreal.TGDialogueAsset,'/Game/Prototype/Dialogue')
A=unreal.TGDialogueAction;C=unreal.TGDialogueQuestCondition
def choice(text,action=A.CONTINUE,next_id='None',condition=C.ALWAYS,quest=None):
    return struct(unreal.TGDialogueChoice,text=text,action=action,next_node_id=next_id,quest=quest,quest_condition=condition)
def node(id,line,choices):return struct(unreal.TGDialogueNode,node_id=id,speaker='Селянин',line=line,choices=choices)
conversation.set_editor_property('EntryNodeId','Greeting')
conversation.set_editor_property('Nodes',[
    node('Greeting','Здравствуй, путник. Может, поможешь с одним старым тайником?',[
        choice('Что за тайник?',next_id='Offer',condition=C.AVAILABLE,quest=side),
        choice('Напомни, где искать тайник.',next_id='Reminder',condition=C.ACTIVE,quest=side),
        choice('Я раскопал тайник.',A.TURN_IN_QUEST,'Thanks',quest=side),
        choice('Как дела?',next_id='After',condition=C.COMPLETED,quest=side),
        choice('До свидания.',A.CLOSE)]),
    node('Offer','На южной дороге, восточнее рекрутера, спрятан старый тайник. Подойди ближе и воспользуйся лопатой. Найденное золото оставь себе; когда вернёшься, я дам ещё 200 золотых за помощь.',[
        choice('Хорошо, я найду его.',A.ACCEPT_QUEST,'Accepted',quest=side),
        choice('Пока не готов.',next_id='Greeting')]),
    node('Accepted','Спасибо! Задание записано в журнал. Если тайник уже найден, просто расскажи мне об этом.',[choice('Вернуться к разговору.',next_id='Greeting')]),
    node('Reminder','Ищи восточнее рекрутера, на южной дороге. Когда окажешься рядом, появится золотой огонёк, а лопата станет доступна.',[choice('Понятно.',next_id='Greeting')]),
    node('Thanks','Спасибо за помощь! Вот обещанные 200 золотых. Золото из тайника тоже остаётся у тебя.',[choice('До свидания.',A.CLOSE)]),
    node('After','Благодаря тебе одним забытым делом стало меньше. Удачной дороги!',[choice('До свидания.',A.CLOSE)])])
assert conversation.validate_dialogue() is not None
save(conversation)

# Separate editable Designer for all non-trading dialogue NPCs.
menu_path='/Game/Prototype/UI/ContextMenu/WBP_NPCContextMenu'
assert not unreal.EditorAssetLibrary.does_asset_exist(menu_path)
menu=unreal.EditorAssetLibrary.duplicate_asset('/Game/Prototype/UI/ContextMenu/WBP_EnemyContextMenu',menu_path)
base=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_ContextMenuBase')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
entry=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
g.remove_nodes([n for n in g.list_all_nodes() if n!=entry])
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(menu)
old=[w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree]
for w in old:assert w.rename('OldNPCMenu_'+unreal.Object.get_name(w),unreal.find_object(None,'/Engine/Transient'))
def widget(cls,name):
    w=cls(outer=tree,name=name);unreal.TGWidgetEditingLibrary.set_designer_variable(w,True);return w
def label(name,text,size):
    w=widget(unreal.TextBlock,name);w.set_text(text)
    w.set_font(struct(unreal.SlateFontInfo,font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=size))
    w.set_color_and_opacity(struct(unreal.SlateColor,specified_color=unreal.LinearColor(1,.9,.7,1)))
    return w
root=widget(unreal.CanvasPanel,'ContextRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,root)
dismiss=widget(unreal.Button,'Btn_Dismiss');transparent=unreal.ButtonStyle()
for prop in ['normal','hovered','pressed']:transparent.set_editor_property(prop,struct(unreal.SlateBrush,draw_as=unreal.SlateBrushDrawType.NO_DRAW_TYPE))
dismiss.set_style(transparent)
s=root.add_child_to_canvas(dismiss);s.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(0,0),maximum=unreal.Vector2D(1,1)));s.set_offsets(unreal.Margin())
popup=widget(unreal.Border,'Popup');popup.set_brush_color(unreal.LinearColor(.025,.04,.065,.98));popup.set_padding(unreal.Margin(8,8,8,8))
root.add_child_to_canvas(popup).set_size(unreal.Vector2D(230,104))
column=widget(unreal.VerticalBox,'MenuContent');popup.set_content(column)
column.add_child_to_vertical_box(label('Title_NPC','Селянин',14)).set_padding(unreal.Margin(4,0,4,8))
talk=widget(unreal.Button,'Btn_Talk');talk.set_background_color(unreal.LinearColor(.12,.18,.27,1));talk.set_content(label('Text_Talk','Поговорить',16))
column.add_child_to_vertical_box(talk).set_size(struct(unreal.SlateChildSize,value=1,size_rule=unreal.SlateSizeRule.FILL))
E.remove_unused_variables(menu);E.compile_blueprint(menu)
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
entry=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
initialize=g.add_call_function_node(base.generated_class().get_path_name()+':InitializeMenu');initialize.set_node_pos(unreal.IntPoint(450,0))
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(ap,bp)
wire(entry,'then',initialize,'execute')
for i,(name,param) in enumerate([('Popup','Popup'),('Btn_Talk','ActionButton'),('Text_Talk','Caption'),('Btn_Dismiss','DismissButton')]):
    ref=g.add_get_member_variable_node(name);ref.set_node_pos(unreal.IntPoint(0,150+i*120));wire(ref,name,initialize,param)
compile_save(menu)

# Native components provide interaction only; presentation and data live in this child Blueprint.
name='BP_QuestVillager';npc_path='/Game/Prototype/NPC/'+name
if unreal.EditorAssetLibrary.does_asset_exist(npc_path):npc=unreal.load_asset(npc_path)
else:
    factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.TGQuestVillager.static_class())
    npc=tools.create_asset(name,'/Game/Prototype/NPC',unreal.Blueprint,factory)
E.compile_blueprint(npc);cdo=unreal.get_default_object(npc.generated_class())
cdo.set_editor_property('Dialogue',conversation)
cdo.set_editor_property('DialogueWidgetClass',unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/Dialogue/WBP_Dialogue'))
cdo.set_editor_property('DisplayName','Селянин');cdo.set_editor_property('QuestOffers',[side])
recruiter=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGRecruiter)[0]
meshes=[m for m in recruiter.get_components_by_class(unreal.SkeletalMeshComponent) if m.get_editor_property('skeletal_mesh_asset')]
assert meshes,'Recruiter has no reusable presentation mesh'
src=meshes[0];mesh_path=src.get_editor_property('skeletal_mesh_asset').get_path_name();dst=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
dst.set_skeletal_mesh_asset(src.get_editor_property('skeletal_mesh_asset'))
dst.set_anim_instance_class(src.get_editor_property('anim_class'))
for i,material in enumerate(src.get_materials()):dst.set_material(i,material)
prompt=cdo.get_component_by_class(unreal.WidgetComponent)
prompt.set_editor_property('widget_class',unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/WBP_InteractionPrompt'))
compile_save(npc)
villager=actors.spawn_actor_from_class(npc.generated_class(),unreal.Vector(-1450,-2100,0),unreal.Rotator(yaw=160))
villager.set_actor_label('Navigation_QuestVillager');villager.set_folder_path('NavigationTest/Gameplay/NPC')
setup=actors.spawn_actor_from_class(unreal.TGQuestSetup.static_class(),unreal.Vector(-1450,-2250,0),unreal.Rotator())
setup.set_actor_label('Navigation_QuestSetup');setup.set_folder_path('NavigationTest/Gameplay/Quests')
setup.set_editor_property('Quests',[main,side]);setup.set_editor_property('EditQuest',main)
assert levels.save_current_level()
# Refresh existing Blueprint call sites after the common interaction parent / parameter changes.
for path in ['/Game/Prototype/UI/Dialogue/WBP_DialogueChoice','/Game/Prototype/UI/Dialogue/WBP_Dialogue','/Game/Prototype/NPC/BP_RecruiterNPC','/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController']:
    compile_save(unreal.load_asset(path))
report={'main':main.get_path_name(),'side':side.get_path_name(),'villager':villager.get_actor_label(),'villager_location':[-1450,-2100,0],'treasure_id':str(treasure.get_editor_property('TreasureId')),'reused_mesh':mesh_path,'main_reward':750,'side_reward':200,'menu':menu_path}
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
(out/'assets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('QUEST_ASSETS_CREATED',json.dumps(report))
