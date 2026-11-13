import unreal,json
from pathlib import Path
D='/Game/UI/RecruitmentShop';EA=unreal.EditorAssetLibrary;AT=unreal.AssetToolsHelpers.get_asset_tools();ME=unreal.MaterialEditingLibrary;V=unreal.SlateVisibility
def make_mat(name,code,texture=None):
    path=D+'/Materials/'+name
    if EA.does_asset_exist(path):return unreal.load_asset(path)
    m=AT.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());m.set_editor_property('material_domain',unreal.MaterialDomain.MD_UI);m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    uv=ME.create_material_expression(m,unreal.MaterialExpressionTextureCoordinate,-600,200)
    custom=ME.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0);custom.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    names=['UV']+(['SourceImage'] if texture else [])
    inputs=[]
    for n in names:
        i=unreal.CustomInput();i.set_editor_property('input_name',n);inputs.append(i)
    custom.set_editor_property('inputs',inputs);custom.set_editor_property('code',code)
    ME.connect_material_expressions(uv,'',custom,'UV')
    if texture:
        t=ME.create_material_expression(m,unreal.MaterialExpressionTextureObjectParameter,-600,0);t.set_editor_property('parameter_name','SourceImage');t.set_editor_property('texture',texture);ME.connect_material_expressions(t,'',custom,'SourceImage')
    ME.connect_material_property(custom,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mask=ME.create_material_expression(m,unreal.MaterialExpressionComponentMask,0,150);mask.set_editor_property('r',False);mask.set_editor_property('g',False);mask.set_editor_property('b',False);mask.set_editor_property('a',True)
    ME.connect_material_expressions(custom,'',mask,'');ME.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY)
    ME.recompile_material(m);assert EA.save_loaded_asset(m,False);return m
hover=make_mat('M_RecruitmentRowHover','''
float2 p=UV*float2(624,112);
float edge=min(min(p.x-1,623-p.x),min(p.y-1,111-p.y));
edge=min(edge,min(min(p.x+p.y-11,624-p.x+p.y-11),min(p.x+112-p.y-11,736-p.x-p.y-11))*0.7071);
float a=smoothstep(0,1,edge);float line=1-smoothstep(1.2,2.5,edge);
return float4(lerp(float3(.01,.055,.18),float3(1,.62,.13),line),a*lerp(.78,1,line));
''')
portraitcode='''
uint w,h;SourceImage.GetDimensions(w,h);
float aspect=float(w)/float(h);float target=128.0/89.0;
float2 fit=float2(min(target/aspect,1),min(aspect/target,1));
float4 c=Texture2DSample(SourceImage,SourceImageSampler,(UV-.5)*fit+.5);
float2 q=abs((UV-.5)*float2(128,89))-float2(54,34.5);
float dist=length(max(q,0))+min(max(q.x,q.y),0)-10;
c.a*=1-smoothstep(-.8,.2,dist);return c;
'''
materials={u:make_mat('M_MiniPortrait_'+u,portraitcode,unreal.load_asset(D+'/Textures/T_Shop_Mini'+u)) for u in ['Archer','CityGuard','Militia']}
bp=unreal.load_asset(D+'/WBP_RecruitmentShop');tree=unreal.find_object(bp,'WidgetTree')
def get(n):return unreal.find_object(tree,n)
def new(cls,n):
    w=unreal.new_object(cls,outer=tree,name=n);w.set_visibility(V.SELF_HIT_TEST_INVISIBLE);return w
def pos(w,x,y,ww,hh):
    s=w.get_editor_property('slot');s.set_position(unreal.Vector2D(x,y));s.set_size(unreal.Vector2D(ww,hh))
get('Image_TitleOrnamentLeft').set_render_scale(unreal.Vector2D(-1,1));get('Image_TitleOrnamentRight').set_render_scale(unreal.Vector2D(1,1))
for n in ['Image_ResourceBar','Image_ListFrame','ListOuterOutline','SelectionOutline_CityGuard']:
    w=get(n)
    if w:w.remove_from_parent()
for u in materials:
    get('Selection_'+u).set_visibility(V.COLLAPSED)
    clip=get('MiniPortrait_'+u+'_Clip');pos(clip,15,8,128,89)
    scale=get('MiniPortrait_'+u+'_Cover');scale.remove_from_parent()
    im=get('MiniPortrait_'+u);im.remove_from_parent();im.set_brush_from_material(materials[u]);im.set_visibility(V.HIT_TEST_INVISIBLE)
    s=clip.add_child_to_canvas(im);s.set_position(unreal.Vector2D());s.set_size(unreal.Vector2D(128,89))
def center(n,parent,size,offset=(0,0),xy=None):
    t=get(n);t.remove_from_parent();o=new(unreal.Overlay,n+'_Centered')
    if xy is None:
        parent.clear_children();s=parent.add_child(o);s.set_padding(unreal.Margin());s.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL);s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_FILL)
    else:
        s=parent.add_child_to_canvas(o);s.set_position(unreal.Vector2D(*xy));s.set_size(unreal.Vector2D(*size));s.set_z_order(6)
    s=o.add_child_to_overlay(t);s.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER);s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    t.set_render_translation(unreal.Vector2D(*offset))
for n,b,size in [('Label_Minus','Btn_Decrease',(75,54)),('Label_Plus','Btn_Increase',(75,54)),('Label_Max','Btn_Max',(120,54))]:
    button=get(b);style=button.get_editor_property('widget_style').copy();style.set_editor_property('normal_padding',unreal.Margin());style.set_editor_property('pressed_padding',unreal.Margin());button.set_style(style)
    center(n,button,size,(0,-1))
center('Text_Quantity',get('ShopComposition'),(150,54),(0,-1),(225,596))
# Uniform scale of the full panel, leaving decorative margins on all three edges.
profile=get('UnitProfile');profile.set_render_transform_pivot(unreal.Vector2D(0,0));profile.set_render_scale(unreal.Vector2D(.96,.96));pos(profile,722,23,636,804)
unreal.BlueprintEditorLibrary.compile_blueprint(bp);unreal.BlueprintEditorLibrary.compile_blueprint(bp);assert EA.save_loaded_asset(bp,False)
row=unreal.load_asset(D+'/WBP_RecruitmentUnitRow');rt=unreal.find_object(row,'WidgetTree');button=unreal.find_object(rt,'Btn_SelectUnit')
style=button.get_editor_property('widget_style').copy()
for state in ['normal','disabled']:style.set_editor_property(state,unreal.WidgetLibrary.no_resource_brush())
b=unreal.SlateBrush();b.set_editor_property('resource_object',hover);b.set_editor_property('draw_as',unreal.SlateBrushDrawType.IMAGE)
style.set_editor_property('hovered',b);style.set_editor_property('pressed',b);button.set_style(style)
unreal.BlueprintEditorLibrary.compile_blueprint(row);assert EA.save_loaded_asset(row,False)
print('EIGHT_FIXES_SAVED')
