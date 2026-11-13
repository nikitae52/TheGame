import unreal
from pathlib import Path
VIS=unreal.SlateVisibility
def widget(tree,cls,name):
    o=unreal.find_object(tree,name) or unreal.new_object(cls,outer=tree,name=name)
    o.set_visibility(VIS.HIT_TEST_INVISIBLE if cls in [unreal.Image,unreal.Border] else VIS.SELF_HIT_TEST_INVISIBLE)
    return o
def place(c,o,p,s,z=0):
    slot=c.add_child_to_canvas(o);slot.set_position(unreal.Vector2D(*p));slot.set_size(unreal.Vector2D(*s));slot.set_z_order(z);return slot
def nine_slice(tree,parent,name,tex,source_size,size,position=(0,0),fraction=.22):
    canvas=widget(tree,unreal.CanvasPanel,name);place(parent,canvas,position,size,0)
    sw,sh=source_size;dw,dh=size;scale=min(dw/sw,dh/sh)
    sx=[0,sw*fraction,sw*(1-fraction),sw];sy=[0,sh*fraction,sh*(1-fraction),sh]
    dx=[0,sx[1]*scale,dw-sx[1]*scale,dw];dy=[0,sy[1]*scale,dh-sy[1]*scale,dh]
    for iy in range(3):
        for ix in range(3):
            clip=widget(tree,unreal.CanvasPanel,f'{name}_Clip_{ix}_{iy}');clip.set_clipping(unreal.WidgetClipping.CLIP_TO_BOUNDS_ALWAYS)
            cw=dx[ix+1]-dx[ix];ch=dy[iy+1]-dy[iy]
            place(canvas,clip,(dx[ix],dy[iy]),(cw,ch))
            im=widget(tree,unreal.Image,f'{name}_Image_{ix}_{iy}')
            im.set_brush(unreal.WidgetLibrary.make_brush_from_texture(tex,sw,sh))
            scalex=cw/(sx[ix+1]-sx[ix]);scaley=ch/(sy[iy+1]-sy[iy])
            place(clip,im,(-sx[ix]*scalex,-sy[iy]*scaley),(sw*scalex,sh*scaley))
    return canvas
bp=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentProfile');tree=unreal.find_object(bp,'WidgetTree')
old=unreal.find_object(tree,'Image_ProfileFrame');old.set_visibility(VIS.COLLAPSED)
parent=unreal.find_object(tree,'ProfileLayout')
tex=unreal.load_asset('/Game/UI/UI_Images/ProfileUI/Gemini_Generated_Image_hvnhvahvnhvahvnh')
nine_slice(tree,parent,'ProfileFrameNineSlice',tex,(1610,2206),(636,804))
unreal.BlueprintEditorLibrary.compile_blueprint(bp);unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)

bp=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree');c=unreal.find_object(tree,'ShopComposition')
old=unreal.find_object(tree,'Image_ListFrame');old.set_visibility(VIS.COLLAPSED)
b=widget(tree,unreal.Border,'ListOuterOutline');b.set_padding(unreal.Margin())
brush=unreal.SlateBrush();brush.set_editor_property('draw_as',unreal.SlateBrushDrawType.ROUNDED_BOX)
brush.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(0,0,0,.06)))
outline=brush.get_editor_property('outline_settings').copy();outline.set_editor_property('width',1.3);outline.set_editor_property('color',unreal.SlateColor(specified_color=unreal.LinearColor(.18,.11,.035,.9)));outline.set_editor_property('corner_radii',unreal.Vector4(8,8,8,8));outline.set_editor_property('rounding_type',unreal.SlateBrushRoundingType.FIXED_RADIUS);brush.set_editor_property('outline_settings',outline)
b.set_brush(brush);place(c,b,(57,195),(633,380),1)
rowc=unreal.find_object(tree,'RowContent_CityGuard')
b=widget(tree,unreal.Border,'SelectionOutline_CityGuard');b.set_padding(unreal.Margin())
brush.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(0,0,0,0)))
outline.set_editor_property('width',2);outline.set_editor_property('color',unreal.SlateColor(specified_color=unreal.LinearColor(1,.64,.13,1)));outline.set_editor_property('use_brush_transparency',False);brush.set_editor_property('outline_settings',outline)
b.set_brush(brush);place(rowc,b,(1,0),(622,112),4)
# The quantity field is resized through local clipped pieces, preserving corner shape.
old=unreal.find_object(tree,'Image_QuantityField');old.set_visibility(VIS.COLLAPSED)
tex=unreal.load_asset('/Game/UI/RecruitmentShop/Textures/T_Shop_QuantityField')
field=nine_slice(tree,c,'QuantityFieldNineSlice',tex,(1386,406),(150,54),(225,596),.12)
field.get_editor_property('slot').set_z_order(4)
unreal.BlueprintEditorLibrary.compile_blueprint(bp);unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('SHOP_REFINED')
