"""Build editable dialogue Designers and a separate authored conversation, then wire Talk."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
E=unreal.BlueprintEditorLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
folder='/Game/Prototype/UI/Dialogue'
def struct(cls,**props):
    obj=cls()
    for key,val in props.items():obj.set_editor_property(key,val)
    return obj
def new_bp(name,parent):
    assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/'+name)
    factory=unreal.WidgetBlueprintFactory();factory.set_editor_property('parent_class',parent.static_class())
    return tools.create_asset(name,folder,unreal.WidgetBlueprint,factory)
def control(tree,cls,name):
    obj=cls(outer=tree,name=name)
    unreal.TGWidgetEditingLibrary.set_designer_variable(obj,True)
    return obj
def label(tree,name,text,size=18,color=None):
    w=control(tree,unreal.TextBlock,name);w.set_text(text)
    w.set_font(struct(unreal.SlateFontInfo,font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=size))
    w.set_color_and_opacity(struct(unreal.SlateColor,specified_color=color or unreal.LinearColor(.95,.88,.70,1)))
    w.set_auto_wrap_text(True)
    return w
def fill(slot):slot.set_size(struct(unreal.SlateChildSize,value=1.0,size_rule=unreal.SlateSizeRule.FILL));return slot
def stretch(slot,a,b,margin=0):
    slot.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(*a),maximum=unreal.Vector2D(*b)))
    slot.set_offsets(unreal.Margin(margin,margin,margin,margin))
def button_style():
    def brush(color):return struct(unreal.SlateBrush,tint_color=struct(unreal.SlateColor,specified_color=color),draw_as=unreal.SlateBrushDrawType.BOX)
    return struct(unreal.ButtonStyle,
        normal=brush(unreal.LinearColor(.045,.075,.12,1)),
        hovered=brush(unreal.LinearColor(.15,.20,.27,1)),
        pressed=brush(unreal.LinearColor(.24,.18,.075,1)))
def compile_save(bp):
    E.compile_blueprint(bp)
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in E.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)

row=new_bp('WBP_DialogueChoice',unreal.TGDialogueChoiceWidget)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(row)
size=control(tree,unreal.SizeBox,'AnswerSize');size.set_min_desired_height(48)
unreal.TGWidgetEditingLibrary.set_designer_root(tree,size)
button=control(tree,unreal.Button,'Btn_Choice');size.set_content(button);button.set_style(button_style())
text=label(tree,'Text_Choice','Вариант ответа',18);button.set_content(text)
button.get_content_slot().set_padding(unreal.Margin(16,8,16,8))
button.get_content_slot().set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL)
compile_save(row)

bp=new_bp('WBP_Dialogue',unreal.TGDialogueWidget)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
canvas=control(tree,unreal.CanvasPanel,'DialogueRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,canvas)
shade=control(tree,unreal.Border,'SceneShade');shade.set_brush_color(unreal.LinearColor(0,0,0,.25))
shade.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
stretch(canvas.add_child_to_canvas(shade),(0,0),(1,1))
frame=control(tree,unreal.Border,'DialogueFrame');frame.set_brush_color(unreal.LinearColor(.47,.35,.13,1));frame.set_padding(unreal.Margin(2,2,2,2))
stretch(canvas.add_child_to_canvas(frame),(.12,.46),(.88,.96))
panel=control(tree,unreal.Border,'DialoguePanel');panel.set_brush_color(unreal.LinearColor(.025,.04,.065,.99));panel.set_padding(unreal.Margin(24,16,24,16));frame.set_content(panel)
column=control(tree,unreal.VerticalBox,'DialogueColumn');panel.set_content(column)
header=control(tree,unreal.HorizontalBox,'Header');column.add_child_to_vertical_box(header).set_padding(unreal.Margin(0,0,0,10))
speaker=label(tree,'Text_Speaker','Рекрутер',23,unreal.LinearColor(1,.78,.39,1));fill(header.add_child_to_horizontal_box(speaker)).set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
close=control(tree,unreal.Button,'Btn_Close');close.set_style(button_style());close.set_content(label(tree,'Text_Close','Закрыть',14));header.add_child_to_horizontal_box(close)
scroll=control(tree,unreal.ScrollBox,'Scroll_Line');fill(column.add_child_to_vertical_box(scroll)).set_padding(unreal.Margin(0,0,0,10))
line=label(tree,'Text_Line','Реплика собеседника. Текст заполняется из отдельного Dialogue Data Asset.',20)
scroll.add_child(line)
answers=control(tree,unreal.ScrollBox,'Scroll_Choices');fill(column.add_child_to_vertical_box(answers))
choices=control(tree,unreal.VerticalBox,'Box_Choices');answers.add_child(choices)
E.compile_blueprint(bp)
unreal.get_default_object(bp.generated_class()).set_editor_property('ChoiceClass',row.generated_class())
compile_save(bp)

name='DA_RecruiterDialogue';path='/Game/Prototype/Dialogue'
assert not unreal.EditorAssetLibrary.does_asset_exist(path+'/'+name)
factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.TGDialogueAsset.static_class())
data=tools.create_asset(name,path,unreal.TGDialogueAsset,factory)
def choice(text,action,next_id='None'):
    return struct(unreal.TGDialogueChoice,text=text,action=action,next_node_id=next_id)
def node(id,line,choices):return struct(unreal.TGDialogueNode,node_id=id,speaker='Рекрутер',line=line,choices=choices)
A=unreal.TGDialogueAction
data.set_editor_property('EntryNodeId','Greeting')
data.set_editor_property('Nodes',[
    node('Greeting','Нужны надёжные люди в отряд? Я могу подобрать бойцов. Спрашивай, что тебя интересует.',[
        choice('Кто ты?',A.CONTINUE,'About'),
        choice('Нанять войска',A.OPEN_RECRUITMENT),
        choice('До свидания',A.CLOSE)]),
    node('About','Я собираю добровольцев и помогаю командирам набрать отряд. У каждого бойца своя цена, а размер армии ограничен твоим лидерством.',[
        choice('Вернуться к разговору',A.CONTINUE,'Greeting'),
        choice('Покажи, кого можно нанять',A.OPEN_RECRUITMENT),
        choice('До свидания',A.CLOSE)])])
assert unreal.EditorAssetLibrary.save_loaded_asset(data,False)
npc=unreal.load_asset('/Game/Prototype/NPC/BP_RecruiterNPC')
cdo=unreal.get_default_object(npc.generated_class())
cdo.set_editor_property('Dialogue',data);cdo.set_editor_property('DialogueWidgetClass',bp.generated_class())
compile_save(npc)

# Only recruiter Designer gets the extra action; the enemy Designer is independent.
menu=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_RecruiterContextMenu')
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(menu)
controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
assert 'Btn_Talk' not in controls
talk=control(tree,unreal.Button,'Btn_Talk');talk.set_style(controls['Btn_Recruit'].get_editor_property('WidgetStyle'))
talk.set_background_color(unreal.LinearColor(.12,.18,.27,1))
caption=label(tree,'Text_Talk','Поговорить',15);talk.set_content(caption)
slot=controls['MenuContent'].add_child_to_vertical_box(talk);fill(slot);slot.set_padding(unreal.Margin(0,4,0,0))
controls['Popup'].slot.set_size(unreal.Vector2D(230,138))
E.compile_blueprint(menu)
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
construct=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
initialize=construct.find_output_pin('then').list_connected_pins()[0].get_owning_node()
ref=g.add_get_member_variable_node('Btn_Talk');ref.set_node_pos(unreal.IntPoint(600,250))
bind=g.create_node_from_name('Button|Event|BindEventtoOnClicked',unreal.Vector2D(850,0),[ref.find_output_pin('Btn_Talk')],unreal.Button.static_class())
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(ap,bp)
wire(initialize,'then',bind,'execute');wire(ref,'Btn_Talk',bind,'self')
handler=g.add_custom_event_node('TalkToRecruiter');handler.set_node_pos(unreal.IntPoint(0,900))
owner=g.add_call_function_node('/Script/UMG.Widget.GetOwningPlayer');owner.set_node_pos(unreal.IntPoint(0,1120))
comp=g.add_call_function_node('/Script/Engine.Actor.GetComponentByClass');comp.set_node_pos(unreal.IntPoint(260,1120));comp.find_input_pin('ComponentClass').set_pin_value('/Script/TheGame.TGExplorationCameraComponent')
action=g.add_call_function_node('/Script/TheGame.TGExplorationCameraComponent.ExecuteDialogueAction');action.set_node_pos(unreal.IntPoint(600,900))
wire(owner,'ReturnValue',comp,'self');wire(comp,'ReturnValue',action,'self');wire(handler,'then',action,'execute')
delegate=g.create_node_from_name('EventDispatchers|CreateEvent',unreal.Vector2D(600,500),[bind.find_input_pin('Delegate')])
wire(delegate,'OutputDelegate',bind,'Delegate');E.compile_blueprint(menu);E.set_create_delegate_function(delegate,'TalkToRecruiter')
g.add_comment_to_nodes('Talk: release popup input, approach the recruiter, open the authored conversation',[handler,owner,comp,action],45)
compile_save(menu)
print('DIALOGUE_ASSETS_CREATED: WBP_Dialogue / WBP_DialogueChoice / DA_RecruiterDialogue; recruiter Talk connected')
