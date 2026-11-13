import unreal,json
from pathlib import Path
bp=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree')
button=unreal.find_object(tree,'Btn_Close');slot=button.get_editor_property('slot')
background=unreal.find_object(tree,'Image_ShopBackground').get_editor_property('slot')
old=slot.get_position();size=slot.get_size();origin=background.get_position();bounds=background.get_size()
# Place the wax seal over the ornamental corner, with its center 20 units
# left of the outer right edge and 36 units below the upper edge.
target=unreal.Vector2D(origin.x+bounds.x-20-size.x/2,origin.y+36-size.y/2)
slot.set_position(target)
assert slot.get_z_order()>unreal.find_object(tree,'UnitProfile').get_editor_property('slot').get_z_order()
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
for name in unreal.BlueprintEditorLibrary.list_graph_names(bp):
    graph=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,name)
    if graph:assert not graph.list_all_nodes(),name
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
report={'button':'Btn_Close','before':[old.x,old.y],'after':[target.x,target.y],'size_unchanged':[size.x,size.y],'z_order_unchanged':slot.get_z_order(),'no_handlers_added':True}
Path(unreal.Paths.project_dir(),'Content/UI/RecruitmentShop/_Review/CloseCorner/layout_check.json').write_text(json.dumps(report,indent=2))
print('CLOSE_CORNER_SAVED',report)
