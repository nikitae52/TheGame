import unreal
D='/Game/UI/RecruitmentShop'
m=unreal.load_asset(D+'/Materials/M_RecruitmentRowHover')
for o in unreal.ObjectIterator(unreal.MaterialExpressionCustom):
    if o.get_outer()==m:
        o.set_editor_property('code',o.get_editor_property('code').replace('line','edgeLine'))
unreal.MaterialEditingLibrary.recompile_material(m);assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
bp=unreal.load_asset(D+'/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree')
for name,y in [('Label_Minus',0),('Label_Plus',.5),('Label_Max',1),('Text_Quantity',1)]:
    unreal.find_object(tree,name).set_render_translation(unreal.Vector2D(0,y))
unreal.BlueprintEditorLibrary.compile_blueprint(bp);assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
exec(open(str(unreal.Paths.project_dir())+'Content/UI/RecruitmentShop/_Review/Fixes/compile.py',encoding='utf-8').read())
