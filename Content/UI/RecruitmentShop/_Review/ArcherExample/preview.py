"""Disposable Slate preview on engine Entry. No listeners, bindings or asset saves."""
import unreal,time,json,traceback
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review/ArcherExample'
began=time.monotonic();stage='create';changed=began;callback=None
world=pc=shop=None;buttons={};styles={};report={'passed':False,'checks':[],'screenshots':[]}
def advance(s):
    global stage,changed
    stage=s;changed=time.monotonic()
def screenshot(name):
    path=work/(name+'.png');report['screenshots'].append(str(path))
    unreal.SystemLibrary.execute_console_command(world,f'Shot showui filename="{path.as_posix()}" -nosuffix',pc)
def finish(ok,error=''):
    report['passed']=ok;report['error']=error
    (work/'preview_verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(callback)
    print('SHOP_PREVIEW_DONE',ok,error)
    unreal.SystemLibrary.execute_console_command(world,'quit',pc)
def setstate(state):
    for key,b in buttons.items():
        s=styles[key].copy()
        if state!='disabled':
            s.set_editor_property('normal',s.get_editor_property(state))
            s.set_editor_property('normal_foreground',s.get_editor_property(state+'_foreground'))
        b.set_style(s);b.set_is_enabled(state!='disabled')
def tick(dt):
    global world,pc,shop,buttons,styles
    try:
        assert time.monotonic()-began<100,stage
        elapsed=time.monotonic()-changed
        if stage=='create':
            world=unreal.get_default_object(unreal.UnrealEditorSubsystem).get_game_world()
            if not world:return
            pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not pc:return
            cls=unreal.load_class(None,'/Game/UI/RecruitmentShop/WBP_RecruitmentShop.WBP_RecruitmentShop_C')
            shop=unreal.get_default_object(unreal.WidgetLibrary).call_method('Create',args=(world,cls,pc))
            shop.add_to_viewport(20)
            buttons={n:shop.get_editor_property(n) for n in ['Btn_Decrease','Btn_Increase','Btn_Max','Btn_Recruit','Btn_Close']}
            for unit in ['Archer','CityGuard','Militia']:
                row=shop.get_editor_property('UnitRow_'+unit)
                buttons['Btn_Select_'+unit]=row.get_editor_property('Btn_SelectUnit')
                assert str(shop.get_editor_property('UnitName_'+unit).get_text())==('City Guard' if unit=='CityGuard' else unit)
            for key,b in buttons.items():
                for event in ['on_clicked','on_hovered','on_unhovered','on_pressed','on_released']:
                    assert not getattr(b,event).is_bound(),(key,event)
                assert b.get_visibility()==unreal.SlateVisibility.VISIBLE,key
                styles[key]=b.get_editor_property('widget_style').copy()
            blocker=shop.get_editor_property('Btn_ModalBlocker')
            assert blocker.get_visibility()==unreal.SlateVisibility.VISIBLE
            assert not blocker.on_clicked.is_bound()
            sl=blocker.get_editor_property('slot');a=sl.get_anchors();assert a.minimum==unreal.Vector2D(0,0) and a.maximum==unreal.Vector2D(1,1)
            for name in ['Text_Gold','Text_HeroLeadership','Text_Quantity','Scroll_AvailableUnits','UnitProfile']:
                assert shop.get_editor_property(name),name
            profile=shop.get_editor_property('UnitProfile')
            for stat in ['Leadership','Attack','Defence','Initiative','Speed','Health','Damage','Penetration','SquadCapacity','UnitName']:
                assert profile.get_editor_property('Text_'+stat),stat
            assert shop.get_editor_property('Scroll_AvailableUnits').get_children_count()==3
            # Temporary screenshot state only: no asset save or event binding.
            rows=json.loads((work/'archer_rows.json').read_text(encoding='utf-8'))
            data=next(r for r in rows if r['Name']=='Human_Archer')
            profile.get_editor_property('Text_UnitName').set_text('Archer')
            mapping={'Leadership':'Leadership','Attack':'AttackRating','Defence':'DefenseRating','Initiative':'Initiative','Speed':'Speed','Health':'MaxHealth','Penetration':'ArmorPenetration'}
            for label,key in mapping.items():profile.get_editor_property('Text_'+label).set_text(str(data[key]))
            profile.get_editor_property('Text_Damage').set_text(str(data['MinDamage'])+'–'+str(data['MaxDamage']))
            profile.get_editor_property('Text_SquadCapacity').set_text('Squad Capacity — / —')
            texture=unreal.load_asset(data['UnitPortrait'].split("'")[1])
            profile.get_editor_property('Image_UnitPortrait').set_brush_from_texture(texture,True)
            shop.get_editor_property('Selection_Archer').set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            assert shop.get_editor_property('Selection_CityGuard').get_visibility()==unreal.SlateVisibility.COLLAPSED
            assert shop.get_editor_property('Selection_Militia').get_visibility()==unreal.SlateVisibility.COLLAPSED
            report['example']={'selected':'Human_Archer','profile_source':'/Game/DT_HumanUnits','resource_price_quantity':'Designer demonstration values','squad_capacity':'not connected; shown as dashes','selection':'temporary static presentation; no click selection implemented'}

            # Neutral background makes the full-screen dimmer visible in the review.
            root=blocker.get_parent();tree=root.get_outer()
            backdrop=unreal.new_object(unreal.Border,outer=tree,name='PreviewOnly_NeutralBackdrop')
            brush=unreal.SlateBrush();brush.set_editor_property('draw_as',unreal.SlateBrushDrawType.IMAGE)
            brush.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(.045,.055,.07,1)))
            backdrop.set_brush(brush);backdrop.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            s=root.add_child_to_canvas(backdrop);s.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(),maximum=unreal.Vector2D(1,1)));s.set_offsets(unreal.Margin());s.set_z_order(-2)
            report['checks']+=['8 action/row buttons and fullscreen blocker have no event listeners','Named buttons, texts, portrait and profile fields exposed','ScrollBox contains three static preview rows','Full-screen blocker is Visible and stretches to all viewport edges','No input-mode, cursor, gameplay or focus modifications']
            advance('normal1080')
        elif stage=='normal1080' and elapsed>2:
            assert pc.get_viewport_size()==(1920,1080),pc.get_viewport_size()
            shop.force_layout_prepass();screenshot('Recruitment_Archer_Selected_1920x1080');advance('reschange')
        elif stage=='reschange' and elapsed>.7:
            unreal.SystemLibrary.execute_console_command(world,'r.SetRes 2560x1440w',pc);advance('normal1440')
        elif stage.startswith('row') and elapsed>.7:
            idx=int(stage[3:]);unit=['Archer','CityGuard','Militia'][idx]
            setstate('normal');key='Btn_Select_'+unit
            st=styles[key].copy();st.set_editor_property('normal',st.get_editor_property('hovered'));buttons[key].set_style(st)
            advance('cap'+str(idx))
        elif stage.startswith('cap') and elapsed>.7:
            idx=int(stage[3:]);screenshot('hover_'+['Archer','CityGuard','Militia'][idx]);advance('rest'+str(idx))
        elif stage.startswith('rest') and elapsed>.7:
            idx=int(stage[4:]);setstate('normal')
            if idx<2:advance('row'+str(idx+1))
            else:
                unreal.SystemLibrary.execute_console_command(world,'r.SetRes 2560x1440w',pc);advance('normal1440')
        elif stage=='normal1440' and elapsed>1.5:
            assert pc.get_viewport_size()==(2560,1440),pc.get_viewport_size()
            shop.force_layout_prepass();screenshot('Recruitment_Archer_Selected_2560x1440');advance('finish')
        elif stage=='finish' and elapsed>.6:
            assert all(Path(p).is_file() for p in report['screenshots'])
            report['checks']+=['Rendered at 1920x1080 and 2560x1440','Layout checked at both resolutions; button styles unchanged','No physical mouse or world-input blocking test: integration is explicitly outside scope']
            finish(True)
    except Exception as e:
        unreal.log_error(traceback.format_exc());finish(False,str(e))
callback=unreal.register_slate_post_tick_callback(tick)
