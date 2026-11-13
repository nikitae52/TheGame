import unreal,json
from pathlib import Path
D='/Game/UI/RecruitmentShop';EA=unreal.EditorAssetLibrary;BL=unreal.BlueprintEditorLibrary
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review/Refinement2'
report={}
def code(material,source):
    found=[o for o in unreal.ObjectIterator(unreal.MaterialExpressionCustom) if o.get_outer()==material]
    assert len(found)==1
    found[0].set_editor_property('code',source)
    unreal.MaterialEditingLibrary.recompile_material(material)
    assert EA.save_loaded_asset(material,False)
def place(w,x,y,width,height):
    s=w.get_editor_property('slot');s.set_position(unreal.Vector2D(x,y));s.set_size(unreal.Vector2D(width,height))
def save(bp):
    BL.compile_blueprint(bp)
    for name in BL.list_graph_names(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,name)
        if g:assert not g.list_all_nodes(),name
    assert EA.save_loaded_asset(bp,False)

hover=unreal.load_asset(D+'/Materials/M_RecruitmentRowHover')
code(hover,'''
float2 p=UV*float2(624,112);
float edge=min(min(p.x-1,623-p.x),min(p.y-1,111-p.y));
edge=min(edge,min(min(p.x+p.y-9,624-p.x+p.y-9),min(p.x+112-p.y-9,736-p.x-p.y-9))*0.7071);
float a=smoothstep(0,0.7,edge);
float edgeLine=1-smoothstep(0.9,1.7,edge);
return float4(lerp(float3(.01,.055,.18),float3(1,.62,.13),edgeLine),a*lerp(.78,1,edgeLine));
''')
row=unreal.load_asset(D+'/WBP_RecruitmentUnitRow');rt=unreal.find_object(row,'WidgetTree')
button=unreal.find_object(rt,'Btn_SelectUnit');shared=button.get_editor_property('widget_style').get_editor_property('hovered').copy()
assert shared.resource_object==hover
main=unreal.load_asset(D+'/WBP_RecruitmentShop');tree=unreal.find_object(main,'WidgetTree')
for unit in ['Archer','CityGuard','Militia']:
    selection=unreal.find_object(tree,'Selection_'+unit)
    # Keep the developer-facing Selection_* decorations consistent with native hover.
    selection.set_brush(shared);selection.set_brush_color(unreal.LinearColor(1,1,1,1))
    selection.set_padding(unreal.Margin());place(selection,0,0,624,112)
    selection.set_visibility(unreal.SlateVisibility.COLLAPSED)
    clip=unreal.find_object(tree,'MiniPortrait_'+unit+'_Clip');place(clip,10,2,139,101)
    portrait=unreal.find_object(tree,'MiniPortrait_'+unit);place(portrait,0,0,139,101)
    mat=unreal.load_asset(D+'/Materials/M_MiniPortrait_'+unit)
    code(mat,'''
uint w,h;SourceImage.GetDimensions(w,h);
float aspect=float(w)/float(h);float target=139.0/101.0;
float2 fit=float2(min(target/aspect,1),min(aspect/target,1));
float4 c=Texture2DSample(SourceImage,SourceImageSampler,(UV-.5)*fit+.5);
// Inset two units beneath the solid rim, not inside the visible opening.
// Radius is also beneath the corner ornament; the portrait never escapes the outer contour.
float2 q=abs((UV-.5)*float2(139,101))-float2(59.5,40.5);
float dist=length(max(q,0))+min(max(q.x,q.y),0)-8;
c.a*=1-smoothstep(-.5,.1,dist);return c;
''')
    frame=unreal.find_object(tree,'MiniPortraitFrame_'+unit)
    assert frame.get_editor_property('slot').get_z_order()>clip.get_editor_property('slot').get_z_order()
save(main)

# Copy only the visual brush/color of existing profile separators; never its logic or asset.
source=unreal.load_asset('/Game/UI/WBP_UnitProfileWindow');st=unreal.find_object(source,'WidgetTree')
silver=unreal.find_object(st,'Image');gold=unreal.find_object(st,'Image_130')
profile=unreal.load_asset(D+'/WBP_RecruitmentProfile');pt=unreal.find_object(profile,'WidgetTree')
for index,name in enumerate(['Leadership','Attack','Defence','Initiative','Speed','Health','Damage','Penetration']):
    src=gold if index==0 else silver
    dst=unreal.find_object(pt,'StatDivider_'+name)
    dst.set_brush(src.get_editor_property('brush').copy());dst.set_color_and_opacity(src.get_editor_property('color_and_opacity'))
    place(dst,361,168+index*41+38,196,2 if index==0 else 1)
    assert dst.get_editor_property('brush').resource_object is None
save(profile)
report.update(selection='Same material and 624x112 bounds as native row hover; all collapsed by default',portrait='139x101 cover sampling; two-unit inset mask under rim; aspect ratio preserved',separators='Exact source brushes: gold Image_130 (2 units), silver Image (1 unit)',compiled=['WBP_RecruitmentShop','WBP_RecruitmentProfile'],graphs='empty; no bindings or event handlers added')
(work/'changes.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('REFINEMENT2_SAVED')
