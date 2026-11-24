"""Editable result Designer, configurable buried-treasure Blueprint, two test-map placements."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
tools=unreal.AssetToolsHelpers.get_asset_tools()
E=unreal.BlueprintEditorLibrary
folder='/Game/Prototype/Treasure'
def struct(cls,**props):
    obj=cls()
    for k,v in props.items():obj.set_editor_property(k,v)
    return obj
def material(name,color,glow=False):
    assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/'+name)
    m=tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    expression=unreal.MaterialEditingLibrary.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-200,0)
    expression.set_editor_property('constant',color)
    prop=unreal.MaterialProperty.MP_EMISSIVE_COLOR if glow else unreal.MaterialProperty.MP_BASE_COLOR
    assert unreal.MaterialEditingLibrary.connect_material_property(expression,'',prop)
    if glow:m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    else:
        rough=unreal.MaterialEditingLibrary.create_material_expression(m,unreal.MaterialExpressionConstant,-200,200)
        rough.set_editor_property('r',.95);unreal.MaterialEditingLibrary.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
    return m
signal=material('M_TreasureSignal',unreal.LinearColor(4,1.8,.12,1),True)
earth=material('M_ExcavatedEarth',unreal.LinearColor(.065,.025,.009,1))
factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.TGBuriedTreasure.static_class())
assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/BP_BuriedTreasure')
bp=tools.create_asset('BP_BuriedTreasure',folder,unreal.Blueprint,factory)
E.compile_blueprint(bp)
cdo=unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('SignalMaterial',signal);cdo.set_editor_property('ExcavationMaterial',earth)
E.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)

ui='/Game/Prototype/UI/Treasure'
factory=unreal.WidgetBlueprintFactory();factory.set_editor_property('parent_class',unreal.TGTreasureFoundWidget.static_class())
assert not unreal.EditorAssetLibrary.does_asset_exist(ui+'/WBP_TreasureFound')
window=tools.create_asset('WBP_TreasureFound',ui,unreal.WidgetBlueprint,factory)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(window)
def widget(cls,name):
    w=cls(outer=tree,name=name);unreal.TGWidgetEditingLibrary.set_designer_variable(w,True);return w
def label(name,text,size,color=None):
    w=widget(unreal.TextBlock,name);w.set_text(text)
    w.set_font(struct(unreal.SlateFontInfo,font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=size))
    w.set_color_and_opacity(struct(unreal.SlateColor,specified_color=color or unreal.LinearColor(.95,.88,.70,1)))
    w.set_editor_property('justification',unreal.TextJustify.CENTER);w.set_auto_wrap_text(True);return w
root=widget(unreal.CanvasPanel,'TreasureRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,root)
shade=widget(unreal.Border,'Shade');shade.set_brush_color(unreal.LinearColor(0,0,0,.45))
shade.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
slot=root.add_child_to_canvas(shade);slot.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(0,0),maximum=unreal.Vector2D(1,1)));slot.set_offsets(unreal.Margin(0,0,0,0))
frame=widget(unreal.Border,'Frame');frame.set_brush_color(unreal.LinearColor(.55,.39,.13,1));frame.set_padding(unreal.Margin(2,2,2,2))
slot=root.add_child_to_canvas(frame);slot.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(.5,.5),maximum=unreal.Vector2D(.5,.5)))
slot.set_alignment(unreal.Vector2D(.5,.5));slot.set_position(unreal.Vector2D(0,0));slot.set_size(unreal.Vector2D(510,325))
body=widget(unreal.Border,'Body');body.set_brush_color(unreal.LinearColor(.025,.04,.065,.99));body.set_padding(unreal.Margin(24,20,24,20));frame.set_content(body)
column=widget(unreal.VerticalBox,'Content');body.set_content(column)
title_size=widget(unreal.SizeBox,'TitleSize');title_size.set_height_override(40)
title_size.set_content(label('Text_Title','Клад найден!',26,unreal.LinearColor(1,.78,.33,1)))
column.add_child_to_vertical_box(title_size).set_padding(unreal.Margin(0,0,0,14))
coins=widget(unreal.Image,'Image_Coins');coins.set_brush_from_texture(unreal.load_asset('/Game/UI/RecruitmentShop/Textures/T_Shop_Coins'),True)
coin_size=widget(unreal.SizeBox,'CoinSize');coin_size.set_width_override(80);coin_size.set_height_override(65)
coin_scale=widget(unreal.ScaleBox,'CoinScale');coin_size.set_content(coin_scale);coin_scale.set_content(coins)
coin_slot=column.add_child_to_vertical_box(coin_size);coin_slot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
reward=label('Text_Reward','Найдено золото: 250',22);s=column.add_child_to_vertical_box(reward);s.set_padding(unreal.Margin(0,12,0,12));s.set_size(struct(unreal.SlateChildSize,value=1,size_rule=unreal.SlateSizeRule.FILL));s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
close=widget(unreal.Button,'Btn_Close');close.set_background_color(unreal.LinearColor(.32,.24,.09,1));close.set_content(label('Text_Close','Продолжить',18));close.get_content_slot().set_padding(unreal.Margin(12,10,12,10));column.add_child_to_vertical_box(close)
E.compile_blueprint(window)
errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in E.list_graphs(window)}
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(window,False)

world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().startswith('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.')
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert not unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGBuriedTreasure)
placed=[]
for id,position,gold in [('Playground_Treasure_Start',(-2200,-1900,0),250),('Playground_Treasure_South',(-800,-1600,0),500)]:
    actor=actors.spawn_actor_from_class(bp.generated_class(),unreal.Vector(*position))
    actor.set_actor_label('Treasure - '+id)
    actor.set_folder_path('Gameplay/Treasures')
    actor.set_editor_property('TreasureId',id);actor.set_editor_property('GoldAmount',gold)
    placed.append({'id':id,'position':position,'gold':gold})
assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Treasure'
(out/'treasure_assets.json').write_text(json.dumps({'blueprint':bp.get_path_name(),'result_widget':window.get_path_name(),'placements':placed,'ui_errors':errors},indent=2),encoding='utf-8')
print('TREASURE_ASSETS_CREATED',json.dumps(placed))
