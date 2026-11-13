from pathlib import Path
p=Path('Content/UI/RecruitmentShop/_Review/Fixes')
s=(p/'preview.py').read_text(encoding='utf-8')
s=s.replace("import unreal,time,json,traceback","import unreal,time,json,traceback,ctypes,os")
s=s.replace("            shop.add_to_viewport(20)","""            shop.add_to_viewport(20)
            pc.set_editor_property('show_mouse_cursor',True)
            unreal.WidgetLibrary.set_input_mode_ui_only_ex(pc,shop)
            u=ctypes.windll.user32
            @ctypes.WINFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.c_void_p)
            def enum(hwnd,param):
                pid=ctypes.c_ulong();u.GetWindowThreadProcessId(hwnd,ctypes.byref(pid))
                if pid.value==os.getpid() and u.IsWindowVisible(hwnd):
                    title=ctypes.create_unicode_buffer(512);u.GetWindowTextW(hwnd,title,512)
                    if 'TheGame' in title.value:u.SetForegroundWindow(hwnd)
                return True
            u.EnumWindows(enum,0)
            pc.set_mouse_location(40,40)""")
s=s.replace("            setstate('normal');key='Btn_Select_'+unit\n            st=styles[key].copy();st.set_editor_property('normal',st.get_editor_property('hovered'));buttons[key].set_style(st)","            pc.set_mouse_location(500,365+142*idx)")
s=s.replace("            idx=int(stage[3:]);screenshot", """            idx=int(stage[3:])
            expected=['Archer','CityGuard','Militia'][idx]
            states={u:buttons['Btn_Select_'+u].is_hovered() for u in ['Archer','CityGuard','Militia']}
            report.setdefault('actual_mouse_hover',{})[expected]=states
            assert states[expected] and sum(states.values())==1,states
            screenshot""")
s=s.replace("            idx=int(stage[4:]);setstate('normal')","            idx=int(stage[4:]);pc.set_mouse_location(40,40)")
s=s.replace("'Rendered the native Hovered brush of each row individually; other rows remain normal'","'Actual cursor hover tested separately for each row; exactly one row is hovered'")
s=s.replace("'No input-mode, cursor, gameplay or focus modifications'","'Temporary test process only: UI cursor/focus enabled for pointer verification'")
s=s.replace("'No physical mouse or world-input blocking test: integration is explicitly outside scope'","'Actual cursor hover verified; no gameplay input integration'")
(p/'mouse_preview.py').write_text(s,encoding='utf-8')
