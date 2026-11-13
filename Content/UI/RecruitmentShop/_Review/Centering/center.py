import unreal,json
from pathlib import Path
D='/Game/UI/RecruitmentShop';EA=unreal.EditorAssetLibrary;BL=unreal.BlueprintEditorLibrary
row=unreal.load_asset(D+'/WBP_RecruitmentUnitRow');rt=unreal.find_object(row,'WidgetTree')
row_slot=unreal.find_object(rt,'Image_RowFrame').get_editor_property('slot')
row_y=row_slot.get_position().y;row_height=row_slot.get_size().y
bp=unreal.load_asset(D+'/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree');report={}
for unit in ['Archer','CityGuard','Militia']:
    frame=unreal.find_object(tree,'MiniPortraitFrame_'+unit);slot=frame.get_editor_property('slot')
    pos=slot.get_position();height=slot.get_size().y
    new_y=row_y+(row_height-height)/2;delta=new_y-pos.y
    slot.set_position(unreal.Vector2D(pos.x,new_y))
    portrait=unreal.find_object(tree,'MiniPortrait_'+unit+'_Clip');ps=portrait.get_editor_property('slot');pp=ps.get_position()
    ps.set_position(unreal.Vector2D(pp.x,pp.y+delta))
    top=new_y-row_y;bottom=row_y+row_height-new_y-height
    assert abs(top-bottom)<.0001
    assert abs(ps.get_position().y-new_y)<.0001
    report[unit]={'old_y':pos.y,'new_y':new_y,'top_margin':top,'bottom_margin':bottom,'frame_height':height,'row_height':row_height}
BL.compile_blueprint(bp)
for name in BL.list_graph_names(bp):
    graph=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,name)
    if graph:assert not graph.list_all_nodes(),name
assert EA.save_loaded_asset(bp,False)
Path(unreal.Paths.project_dir(),'Content/UI/RecruitmentShop/_Review/Centering/layout_check.json').write_text(json.dumps(report,indent=2))
print('CENTERING_SAVED',report)
