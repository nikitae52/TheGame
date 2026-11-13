"""Author presentation-only UMG assets; never save existing project packages."""
import unreal,json
from pathlib import Path
D='/Game/UI/RecruitmentShop'
WORK=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review'
ART=Path('C:/Users/User/OneDrive/Desktop/TheGame/UI/ShopUI')
EA=unreal.EditorAssetLibrary;AT=unreal.AssetToolsHelpers.get_asset_tools();BL=unreal.BlueprintEditorLibrary
VIS=unreal.SlateVisibility
SIZES={}
sources=json.loads((WORK/'source_images.json').read_text(encoding='utf-8'))
mapping={
 'Minus':'WBG_Ізольована кнопка мінус на червоному тлі.png',
 'PortraitFrame':'WBG_Витончена золота рамка на червоному тлі.png',
 'Ornament':'WBG_Витончений золотий орнамент на червоному тлі.png',
 'Coins':'WBG_Гладкі золоті монети на червоному тлі.png',
 'Checkmark':'WBG_Золота галочка на червоному тлі.png',
 'Recruit':'WBG_Золота рамка з темно-синьою вставкою.png',
 'QuantityField':'WBG_Порожнє темно-синє поле із золотою рамкою.png',
 'Leadership':'WBG_Синій середньовічний вимпел із золотою лілією.png',
 'Max':'WBG_Темно-синя кнопка із золотим контуром.png',
 'Plus':'WBG_Темно-синя кнопка із золотою рамкою.png',
 'Panel':'WBG_Темно-синя шкіряна панель у золотій рамці.png',
 'RowFrame':'WBG_Тонка металева рамка на червоному тлі.png',
 'VerticalDivider':'WBG_Тонкий золотий вертикальний роздільник на червоному тлі.png',
 'HorizontalDivider':'WBG_Тонкий золотий роздільник із синім діамантом.png',
 'MiniCityGuard':'Елітний вартовий у золотому обладунку-2.png',
 'MiniArcher':'Елітний лучник у золотому світлі-3.png',
 'MiniMilitia':'Портрет селянина з вилами-4.png',
}
for name in ['WBP_RecruitmentShop','WBP_RecruitmentUnitRow','WBP_RecruitmentProfile']:
    assert name=='WBP_RecruitmentUnitRow' or not EA.does_asset_exist(D+'/'+name),'Refusing to overwrite pre-existing widget '+name
textures={}
for name,filename in mapping.items():
    path=D+'/Textures/T_Shop_'+name
    if EA.does_asset_exist(path):
        textures[name]=unreal.load_asset(path);SIZES[name]=next(row['size'] for row in sources if row['name']==filename)
        continue
    task=unreal.AssetImportTask();task.set_editor_property('filename',str(ART/filename))
    task.set_editor_property('destination_path',D+'/Textures');task.set_editor_property('destination_name','T_Shop_'+name)
    task.set_editor_property('automated',True);task.set_editor_property('save',False);task.set_editor_property('replace_existing',False)
    AT.import_asset_tasks([task]);tex=unreal.load_asset(path);assert tex,filename
    tex.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('never_stream',True)
    assert EA.save_loaded_asset(tex,False)
    textures[name]=tex;SIZES[name]=next(row['size'] for row in sources if row['name']==filename)
textures['ProfileFrame']=unreal.load_asset('/Game/UI/UI_Images/ProfileUI/Gemini_Generated_Image_hvnhvahvnhvahvnh')
textures['Close']=unreal.load_asset('/Game/UI/UI_Images/ProfileUI/Gemini_Generated_Image_wyn0xxwyn0xxwyn0')
textures['CityGuardLarge']=unreal.load_asset('/Game/UI/UI_Images/ProfileUI/ProfileImages/Gemini_Generated_Image_shphl4shphl4shph')
SIZES.update(ProfileFrame=[1610,2206],Close=[1024,1024],CityGuardLarge=[500,600])
assert all(textures.values())

# Local composite-font asset references the existing menu's embedded serif face.
font=unreal.load_asset(D+'/Fonts/F_ShopSerif') if EA.does_asset_exist(D+'/Fonts/F_ShopSerif') else AT.duplicate_asset('F_ShopSerif',D+'/Fonts',unreal.load_asset('/Game/Intro/UI/Fonts/FF_IntroRoboto_Font'))
cf=font.get_editor_property('composite_font').copy()
cf.import_text('(DefaultTypeface=(Fonts=((Name="Regular",Font=(FontFaceAsset="/Script/Engine.FontFace\'/Game/Intro/UI/FantasyMenu/FF_MenuSerif.FF_MenuSerif\'")))))')
font.set_editor_property('composite_font',cf)
assert EA.save_loaded_asset(font,False)

def new_bp(name):
    factory=unreal.new_object(unreal.load_class(None,'/Script/UMGEditor.WidgetBlueprintFactory'))
    factory.set_editor_property('parent_class',unreal.UserWidget)
    settings=unreal.get_default_object(unreal.load_class(None,'/Script/UMGEditor.UMGEditorProjectSettings'))
    prev=settings.get_editor_property('DefaultRootWidget')
    settings.set_editor_property('DefaultRootWidget',unreal.CanvasPanel,unreal.PropertyAccessChangeNotifyMode.NEVER)
    try:bp=AT.create_asset(name,D,unreal.load_class(None,'/Script/UMGEditor.WidgetBlueprint'),factory)
    finally:settings.set_editor_property('DefaultRootWidget',prev,unreal.PropertyAccessChangeNotifyMode.NEVER)
    tree=unreal.find_object(bp,'WidgetTree')
    root=next(unreal.find_object(tree,'CanvasPanel_'+str(i)) for i in range(100) if unreal.find_object(tree,'CanvasPanel_'+str(i)))
    root.set_visibility(VIS.SELF_HIT_TEST_INVISIBLE)
    return bp,tree,root

def w(tree,cls,name):
    o=unreal.new_object(cls,outer=tree,name=name)
    unreal.get_default_object(unreal.SystemLibrary).call_method('SetBoolPropertyByName',args=(o,'bIsVariable',True))
    o.set_visibility(VIS.HIT_TEST_INVISIBLE if cls in [unreal.Image,unreal.TextBlock] else VIS.SELF_HIT_TEST_INVISIBLE)
    return o

def place(parent,item,pos,size,z=0):
    s=parent.add_child_to_canvas(item);s.set_position(unreal.Vector2D(*pos));s.set_size(unreal.Vector2D(*size));s.set_z_order(z)
    return s

def fill(parent,item,z=0):
    s=place(parent,item,(0,0),(0,0),z);s.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(),maximum=unreal.Vector2D(1,1)));s.set_offsets(unreal.Margin())
    return s

def brush(key,size=None,tint=(1,1,1,1),box=False):
    b=unreal.WidgetLibrary.make_brush_from_texture(textures[key],*(size or SIZES[key]))
    b.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(*tint)))
    if box:
        b.set_editor_property('draw_as',unreal.SlateBrushDrawType.BOX)
        b.set_editor_property('margin',unreal.Margin(.12,.12,.12,.12))
    return b

def flat(color,outline=None):
    b=unreal.SlateBrush();b.set_editor_property('draw_as',unreal.SlateBrushDrawType.ROUNDED_BOX)
    b.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(*color)))
    st=b.get_editor_property('outline_settings').copy()
    st.set_editor_property('corner_radii',unreal.Vector4(6,6,6,6))
    st.set_editor_property('rounding_type',unreal.SlateBrushRoundingType.FIXED_RADIUS)
    if outline:
        st.set_editor_property('width',1.7);st.set_editor_property('color',unreal.SlateColor(specified_color=unreal.LinearColor(*outline)))
    b.set_editor_property('outline_settings',st)
    return b

def image(tree,parent,name,key,pos,size,z=0,box=False):
    o=w(tree,unreal.Image,name);o.set_brush(brush(key,size,box=box));place(parent,o,pos,size,z);return o

def text(tree,parent,name,value,pos,size,points=22,center=False,color=(1,.96,.83,1),right=False):
    o=w(tree,unreal.TextBlock,name);o.set_text(value)
    f=o.get_editor_property('font').copy();f.set_editor_property('font_object',font)
    f.set_editor_property('typeface_font_name','Regular');f.set_editor_property('size',points)
    st=f.get_editor_property('outline_settings').copy();st.set_editor_property('outline_size',1);st.set_editor_property('outline_color',unreal.LinearColor(0,0,0,1));f.set_editor_property('outline_settings',st)
    o.set_font(f);o.set_color_and_opacity(unreal.SlateColor(specified_color=unreal.LinearColor(*color)))
    o.set_shadow_offset(unreal.Vector2D(1,2));o.set_shadow_color_and_opacity(unreal.LinearColor(0,0,0,.8))
    o.set_editor_property('justification',unreal.TextJustify.RIGHT if right else unreal.TextJustify.CENTER if center else unreal.TextJustify.LEFT)
    place(parent,o,pos,size,5);return o

def button(tree,parent,name,key,pos,size,tooltip):
    o=w(tree,unreal.Button,name);o.set_visibility(VIS.VISIBLE)
    st=unreal.ButtonStyle()
    for state,tint in [('normal',(.88,.88,.88,1)),('hovered',(1,1,1,1)),('pressed',(.40,.43,.50,1)),('disabled',(.24,.26,.30,.65))]:
        st.set_editor_property(state,brush(key,size,tint))
        st.set_editor_property(state+'_foreground',unreal.SlateColor(specified_color=unreal.LinearColor(*(tint if state in ['pressed','disabled'] else (1,1,1,1)))))
    st.set_editor_property('normal_padding',unreal.Margin());st.set_editor_property('pressed_padding',unreal.Margin())
    o.set_style(st);o.set_is_enabled(True);o.set_editor_property('is_focusable',False);o.set_tool_tip_text(tooltip)
    place(parent,o,pos,size,8);return o

def content_canvas(tree,button,name):
    c=w(tree,unreal.CanvasPanel,name);c.set_visibility(VIS.HIT_TEST_INVISIBLE)
    s=button.add_child(c);s.set_padding(unreal.Margin());s.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL);s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_FILL)
    return c

def cover(tree,parent,name,key,pos,size):
    clip=w(tree,unreal.CanvasPanel,name+'_Clip');clip.set_clipping(unreal.WidgetClipping.CLIP_TO_BOUNDS_ALWAYS)
    place(parent,clip,pos,size,2)
    scale=w(tree,unreal.ScaleBox,name+'_Cover');scale.set_stretch(unreal.Stretch.SCALE_TO_FILL);scale.set_visibility(VIS.HIT_TEST_INVISIBLE);fill(clip,scale)
    im=w(tree,unreal.Image,name);im.set_brush(brush(key));scale.add_child(im)
    return im

def save(bp):
    BL.compile_blueprint(bp);BL.compile_blueprint(bp)
    for gn in BL.list_graph_names(bp):
        graph=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,gn)
        if graph:assert not graph.list_nodes_with_errors(),gn
    assert EA.save_loaded_asset(bp,False)
    print('SHOP_SAVED',bp.get_path_name())

# Reusable decorative and clickable row shell. Its entire surface is the button.
if EA.does_asset_exist(D+'/WBP_RecruitmentUnitRow'):
    rowbp=unreal.load_asset(D+'/WBP_RecruitmentUnitRow')
else:
    rowbp,tree,root=new_bp('WBP_RecruitmentUnitRow')
    box=w(tree,unreal.SizeBox,'RowDesignSize');box.set_width_override(624);box.set_height_override(124)
    s=place(root,box,(0,0),(624,124));s.set_auto_size(True)
    canvas=w(tree,unreal.CanvasPanel,'RowLayers');box.add_child(canvas)
    select=w(tree,unreal.Button,'Btn_SelectUnit');select.set_visibility(VIS.VISIBLE);select.set_editor_property('is_focusable',False)
    st=unreal.ButtonStyle()
    for state,c in [('normal',(.008,.014,.024,.28)),('hovered',(.015,.045,.10,.55)),('pressed',(.003,.009,.025,.8)),('disabled',(.02,.02,.02,.45))]:
        st.set_editor_property(state,flat(c,(.65,.38,.06,.75) if state=='hovered' else None))
    st.set_editor_property('normal_padding',unreal.Margin());st.set_editor_property('pressed_padding',unreal.Margin());select.set_style(st)
    place(canvas,select,(0,0),(624,112),1)
    image(tree,canvas,'Image_RowFrame','RowFrame',(0,0),(624,112),3)
    save(rowbp)

# Independent visual profile, constructed from scratch; no source-window graph copied.
profilebp,tree,root=new_bp('WBP_RecruitmentProfile')
box=w(tree,unreal.SizeBox,'ProfileDesignSize');box.set_width_override(636);box.set_height_override(804)
s=place(root,box,(0,0),(636,804));s.set_auto_size(True)
c=w(tree,unreal.CanvasPanel,'ProfileLayout');box.add_child(c)
image(tree,c,'Image_ProfileFrame','ProfileFrame',(0,0),(636,804),0,True)
text(tree,c,'Text_UnitName','City Guard',(73,91),(480,58),31,True)
cover(tree,c,'Image_UnitPortrait','CityGuardLarge',(81,167),(264,386))
border=w(tree,unreal.Border,'PortraitGoldOutline');border.set_brush(flat((0,0,0,0),(.78,.43,.055,1)));border.set_padding(unreal.Margin());border.set_visibility(VIS.HIT_TEST_INVISIBLE);place(c,border,(79,165),(268,390),3)
for i,(label,value) in enumerate([('Leadership','20'),('Attack','12'),('Defence','16'),('Initiative','8'),('Speed','3'),('Health','35'),('Damage','5–8'),('Penetration','4')]):
    y=168+i*41
    back=w(tree,unreal.Border,'StatBackground_'+label);back.set_visibility(VIS.HIT_TEST_INVISIBLE)
    back.set_brush(flat((.11,.071,.012,.68) if i==0 else (.004,.01,.018,.38)))
    place(c,back,(359,y),(201,39),1)
    text(tree,c,'Label_'+label,label,(365,y+2),(151,37),20,color=(1,.78,.31,1) if i==0 else (1,.96,.83,1))
    text(tree,c,'Text_'+label,value,(518,y+2),(37,37),20,right=True,color=(1,.78,.31,1) if i==0 else (1,.96,.83,1))
    image(tree,c,'StatDivider_'+label,'HorizontalDivider',(361,y+38),(196,2),2)
text(tree,c,'Text_SquadCapacity','Squad Capacity 10 / 20',(80,587),(268,49),17,True)
save(profilebp)

# Main modal composition, matching the reference's proportions and order.
bp,tree,root=new_bp('WBP_RecruitmentShop')
block=w(tree,unreal.Button,'Btn_ModalBlocker');block.set_visibility(VIS.VISIBLE);block.set_editor_property('is_focusable',False)
st=unreal.ButtonStyle()
for state in ['normal','hovered','pressed','disabled']:st.set_editor_property(state,flat((0,0,0,.304348)))
st.set_editor_property('normal_padding',unreal.Margin());st.set_editor_property('pressed_padding',unreal.Margin());block.set_style(st);fill(root,block)
scale=w(tree,unreal.ScaleBox,'ShopScreenFit');scale.set_stretch(unreal.Stretch.SCALE_TO_FIT)
s=place(root,scale,(0,0),(0,0),1);s.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(.095,.06),maximum=unreal.Vector2D(.905,.93)));s.set_offsets(unreal.Margin())
box=w(tree,unreal.SizeBox,'ShopDesignSize');box.set_width_override(1356);box.set_height_override(819)
ss=scale.add_child(box);ss.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER);ss.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
c=w(tree,unreal.CanvasPanel,'ShopComposition');box.add_child(c)
image(tree,c,'Image_ShopBackground','Panel',(0,0),(1356,819))
text(tree,c,'Text_Title','Recruitment',(209,44),(345,64),33,True)
image(tree,c,'Image_TitleOrnamentLeft','Ornament',(126,55),(80,27))
orn=image(tree,c,'Image_TitleOrnamentRight','Ornament',(549,55),(80,27));orn.set_render_scale(unreal.Vector2D(-1,1))
image(tree,c,'Image_ResourceBar','QuantityField',(63,112),(617,58),0,True)
image(tree,c,'Image_Gold','Coins',(100,116),(54,55))
text(tree,c,'Text_Gold','2,450 Gold',(181,126),(182,42),21)
image(tree,c,'Image_ResourceDivider','VerticalDivider',(365,124),(1.4,35))
image(tree,c,'Image_Leadership','Leadership',(391,96),(66,91))
text(tree,c,'Text_HeroLeadership','400 Leadership',(474,126),(210,42),21)
image(tree,c,'Image_ListFrame','RowFrame',(57,195),(633,380),0,True)
scroll=w(tree,unreal.ScrollBox,'Scroll_AvailableUnits');scroll.set_clipping(unreal.WidgetClipping.CLIP_TO_BOUNDS_ALWAYS)
scroll.set_editor_property('scroll_bar_visibility',VIS.COLLAPSED);scroll.set_editor_property('consume_mouse_wheel',unreal.ConsumeMouseWheel.WHEN_SCROLLING_POSSIBLE)
place(c,scroll,(63,207),(624,367),3)
rowclass=BL.generated_class(rowbp)
for unit,price,selected in [('Archer','40 Gold',False),('CityGuard','60 Gold',True),('Militia','25 Gold',False)]:
    unitbox=w(tree,unreal.SizeBox,'RowSize_'+unit);unitbox.set_width_override(624);unitbox.set_height_override(124)
    scroll.add_child(unitbox)
    rowcanvas=w(tree,unreal.CanvasPanel,'RowContent_'+unit);unitbox.add_child(rowcanvas)
    sel=w(tree,unreal.Border,'Selection_'+unit);sel.set_brush(flat((.008,.036,.12,.8),(.95,.58,.10,1)));sel.set_padding(unreal.Margin());sel.set_visibility(VIS.HIT_TEST_INVISIBLE if selected else VIS.COLLAPSED);place(rowcanvas,sel,(1,0),(622,112))
    shell=w(tree,rowclass,'UnitRow_'+unit);place(rowcanvas,shell,(0,0),(624,124),1)
    cover(tree,rowcanvas,'MiniPortrait_'+unit,'Mini'+unit,(13,5),(132,101))
    image(tree,rowcanvas,'MiniPortraitFrame_'+unit,'PortraitFrame',(10,2),(139,101),3)
    text(tree,rowcanvas,'UnitName_'+unit,'City Guard' if unit=='CityGuard' else unit,(179,33),(243,50),24)
    image(tree,rowcanvas,'RowCoins_'+unit,'Coins',(421,25),(54,55),3)
    text(tree,rowcanvas,'UnitPrice_'+unit,price,(486,35),(133,45),21)

minus=button(tree,c,'Btn_Decrease','Minus',(152,596),(75,54),'Decrease quantity')
cc=content_canvas(tree,minus,'MinusContent');text(tree,cc,'Label_Minus','−',(0,-3),(75,60),31,True,color=(1,.72,.22,1))
image(tree,c,'Image_QuantityField','QuantityField',(225,596),(150,54),5)
text(tree,c,'Text_Quantity','10',(225,600),(150,51),26,True)
plus=button(tree,c,'Btn_Increase','Plus',(373,596),(75,54),'Increase quantity')
cc=content_canvas(tree,plus,'PlusContent');text(tree,cc,'Label_Plus','+',(0,-3),(75,60),31,True,color=(1,.72,.22,1))
maxbtn=button(tree,c,'Btn_Max','Max',(483,596),(120,54),'Maximum quantity')
cc=content_canvas(tree,maxbtn,'MaxContent');text(tree,cc,'Label_Max','Max',(0,3),(120,50),23,True)
image(tree,c,'Image_RecruitDivider','HorizontalDivider',(62,675),(618,20),5)
recruit=button(tree,c,'Btn_Recruit','Recruit',(241,710),(258,65),'Recruit')
cc=content_canvas(tree,recruit,'RecruitContent');image(tree,cc,'Image_RecruitCheckmark','Checkmark',(108,18),(42,32),1)
profile=w(tree,BL.generated_class(profilebp),'UnitProfile');place(c,profile,(720,5),(636,804),6)
button(tree,c,'Btn_Close','Close',(1210,7),(132,132),'Close')
save(bp)
report={'main_widget':D+'/WBP_RecruitmentShop','widgets':[D+'/'+n for n in ['WBP_RecruitmentShop','WBP_RecruitmentUnitRow','WBP_RecruitmentProfile']],
        'textures':{n:t.get_path_name() for n,t in textures.items()},'font':font.get_path_name(),
        'static_preview_only':True,'event_handlers':0,'bindings':0,'gameplay_dependencies':0,'design_size':[1356,819],
        'input_note':'Only full-screen UI hit-test blocker. Game input, focus and cursor are intentionally unconfigured.'}
(WORK/'build_report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('RECRUITMENT_SHOP_BUILD_DONE')
