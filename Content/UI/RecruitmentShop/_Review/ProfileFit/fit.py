import unreal,json
from pathlib import Path
bp=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree')
profile=unreal.find_object(tree,'UnitProfile');slot=profile.get_editor_property('slot')
background=unreal.find_object(tree,'Image_ShopBackground');bs=background.get_editor_property('slot')
origin=bs.get_position();size=bs.get_size();logical=slot.get_size();old=slot.get_position();scale=profile.get_editor_property('render_transform').scale
report={'before':{'position':[old.x,old.y],'scale':[scale.x,scale.y]},'background_bounds':[origin.x,origin.y,size.x,size.y]}
# Source panel is 1356x819. The inner gold bands lie at y=21..24,
# y=801..806 and x=1337..1340. Land within these bands so there is no blue seam.
left=old.x;top=origin.y+21;right=origin.x+size.x-17;bottom=origin.y+size.y-16
assert right>left and bottom>top
profile.set_render_transform_pivot(unreal.Vector2D(0,0))
profile.set_render_translation(unreal.Vector2D(0,0))
profile.set_render_scale(unreal.Vector2D((right-left)/logical.x,(bottom-top)/logical.y))
slot.set_position(unreal.Vector2D(left,top))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
for name in unreal.BlueprintEditorLibrary.list_graph_names(bp):
    g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,name)
    if g:assert not g.list_all_nodes(),name
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
report['after']={'bounds':[left,top,right,bottom],'rendered_size':[right-left,bottom-top],'scale':[(right-left)/logical.x,(bottom-top)/logical.y],'left_edge_unchanged':left==old.x,'clipping_added':False}
Path(unreal.Paths.project_dir(),'Content/UI/RecruitmentShop/_Review/ProfileFit/layout_check.json').write_text(json.dumps(report,indent=2))
print('PROFILE_FIT_SAVED',report)
