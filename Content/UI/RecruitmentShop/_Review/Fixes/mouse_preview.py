"""Disposable Slate preview on engine Entry. No listeners, bindings or asset saves."""
import unreal,time,json,traceback,ctypes,os
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review/Fixes'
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
            pc.set_editor_property('show_mouse_cursor',True)
            unreal.WidgetLibrary.set_input_mode_ui_only_ex(pc,shop)
            u=ctypes.windll.user32
            @ctypes.WINFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.c_void_p)
            def enum(hwnd,param):
                pid=ctypes.c_ulong();u.GetWindowThreadProcessId(hwnd,ctypes.byref(pid))
                if pid.value==os.getpid():
                    title=ctypes.create_unicode_buffer(512);u.GetWindowTextW(hwnd,title,512)
                    report.setdefault('windows',[]).append(title.value)
                    if 'TheGame' in title.value:
                        u.ShowWindow(hwnd,5);u.SetForegroundWindow(hwnd)
                return True
            u.EnumWindows(enum,0)
            pc.set_mouse_location(40,40)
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
            # Neutral background makes the full-screen dimmer visible in the review.
            root=blocker.get_parent();tree=root.get_outer()
            backdrop=unreal.new_object(unreal.Border,outer=tree,name='PreviewOnly_NeutralBackdrop')
            brush=unreal.SlateBrush();brush.set_editor_property('draw_as',unreal.SlateBrushDrawType.IMAGE)
            brush.set_editor_property('tint_color',unreal.SlateColor(specified_color=unreal.LinearColor(.045,.055,.07,1)))
            backdrop.set_brush(brush);backdrop.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            s=root.add_child_to_canvas(backdrop);s.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(),maximum=unreal.Vector2D(1,1)));s.set_offsets(unreal.Margin());s.set_z_order(-2)
            report['checks']+=['8 action/row buttons and fullscreen blocker have no event listeners','Named buttons, texts, portrait and profile fields exposed','ScrollBox contains three static preview rows','Full-screen blocker is Visible and stretches to all viewport edges','Temporary test process only: UI cursor/focus enabled for pointer verification']
            advance('normal1080')
        elif stage=='normal1080' and elapsed>2:
            assert pc.get_viewport_size()==(1920,1080),pc.get_viewport_size()
            shop.force_layout_prepass();screenshot('shop_1920x1080');advance('row0')
        elif stage.startswith('row') and elapsed>.7:
            idx=int(stage[3:]);unit=['Archer','CityGuard','Militia'][idx]
            button=buttons['Btn_Select_'+unit]
            geom=button.get_cached_geometry()
            point=unreal.SlateLibrary.local_to_absolute(geom,unreal.Vector2D(100,40))
            report.setdefault('cursor_targets',{})[unit]=[point.x,point.y]
            if point.x==100 and point.y==40:pc.set_mouse_location(500,365+142*idx)
            else:ctypes.windll.user32.SetCursorPos(int(point.x),int(point.y))
            advance('cap'+str(idx))
        elif stage.startswith('cap') and elapsed>.7:
            idx=int(stage[3:])
            expected=['Archer','CityGuard','Militia'][idx]
            states={u:buttons['Btn_Select_'+u].is_hovered() for u in ['Archer','CityGuard','Militia']}
            report.setdefault('actual_mouse_hover',{})[expected]=states
            assert states[expected] and sum(states.values())==1,states
            screenshot('hover_'+['Archer','CityGuard','Militia'][idx]);advance('rest'+str(idx))
        elif stage.startswith('rest') and elapsed>.7:
            idx=int(stage[4:]);pc.set_mouse_location(40,40)
            if idx<2:advance('row'+str(idx+1))
            else:
                unreal.SystemLibrary.execute_console_command(world,'r.SetRes 2560x1440w',pc);advance('normal1440')
        elif stage=='normal1440' and elapsed>1.5:
            assert pc.get_viewport_size()==(2560,1440),pc.get_viewport_size()
            shop.force_layout_prepass();screenshot('shop_2560x1440');advance('finish')
        elif stage=='finish' and elapsed>.6:
            assert all(Path(p).is_file() for p in report['screenshots'])
            report['checks']+=['Rendered at 1920x1080 and 2560x1440','Actual cursor hover tested separately for each row; exactly one row is hovered','Actual cursor hover verified; no gameplay input integration']
            finish(True)
    except Exception as e:
        unreal.log_error(traceback.format_exc());finish(False,str(e))
callback=unreal.register_slate_post_tick_callback(tick)
