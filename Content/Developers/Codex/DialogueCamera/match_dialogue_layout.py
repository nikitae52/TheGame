"""Use the shop's exact fitting container and design height; leave the right side for the NPC."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
shop=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentShop')
shop_tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==shop)
sc={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==shop_tree}
fit=sc['ShopScreenFit'];design=sc['ShopDesignSize']
bp=unreal.load_asset('/Game/Prototype/UI/Dialogue/WBP_Dialogue')
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
c={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
assert 'DialogueScreenFit' not in c
def widget(cls,name):
    w=cls(outer=tree,name=name);unreal.TGWidgetEditingLibrary.set_designer_variable(w,True);return w
frame=c['DialogueFrame'];frame.remove_from_parent()
scale=widget(unreal.ScaleBox,'DialogueScreenFit')
scale.set_editor_property('stretch',fit.get_editor_property('stretch'))
scale.set_editor_property('stretch_direction',fit.get_editor_property('stretch_direction'))
slot=c['DialogueRoot'].add_child_to_canvas(scale)
slot.set_anchors(fit.slot.get_anchors());slot.set_offsets(fit.slot.get_offsets());slot.set_alignment(fit.slot.get_alignment())
size=widget(unreal.SizeBox,'DialogueDesignSize')
width=design.get_editor_property('width_override');height=design.get_editor_property('height_override')
size.set_width_override(width);size.set_height_override(height);scale.set_content(size)
size.slot.set_horizontal_alignment(design.slot.get_editor_property('horizontal_alignment'))
size.slot.set_vertical_alignment(design.slot.get_editor_property('vertical_alignment'))
canvas=widget(unreal.CanvasPanel,'DialogueComposition');size.set_content(canvas)
slot=canvas.add_child_to_canvas(frame);slot.set_position(unreal.Vector2D(0,0));slot.set_size(unreal.Vector2D(760,height))
slot.set_alignment(unreal.Vector2D(0,0))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/DialogueCamera'
(out/'layout.json').write_text(json.dumps({'design_width':width,'design_height':height,'dialogue_width':760,'shop_anchors':str(fit.slot.get_anchors()),'errors':errors},indent=2),encoding='utf-8')
print('Dialogue and shop now share the exact fit anchors and 1356 x 819 design size')
