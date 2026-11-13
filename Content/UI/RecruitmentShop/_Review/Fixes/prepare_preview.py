from pathlib import Path
p=Path('Content/UI/RecruitmentShop/_Review')
s=(p/'preview_shop.py').read_text(encoding='utf-8')
s=s.replace("/'Content/UI/RecruitmentShop/_Review'","/'Content/UI/RecruitmentShop/_Review/Fixes'")
s=s.replace("advance('hovered')","advance('row0')")
start=s.index("        elif stage=='hovered'");end=s.index("        elif stage=='normal1440'",start)
s=s[:start]+'''        elif stage.startswith('row') and elapsed>.7:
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
'''+s[end:]
s=s.replace("'Rendered all eight button style brushes in Normal/Hovered/Pressed/Disabled on temporary instances'","'Rendered the native Hovered brush of each row individually; other rows remain normal'")
s=s.replace("screenshot('shop_1920x1080');advance('row0')","screenshot('shop_1920x1080');advance('reschange')")
s=s.replace("        elif stage.startswith('row')", "        elif stage=='reschange' and elapsed>.7:\n            unreal.SystemLibrary.execute_console_command(world,'r.SetRes 2560x1440w',pc);advance('normal1440')\n        elif stage.startswith('row')")
s=s.replace("'Rendered the native Hovered brush of each row individually; other rows remain normal'","'Two-resolution rendering only; actual mouse hover recorded separately in mouse_verification.json'")
(p/'Fixes/preview.py').write_text(s,encoding='utf-8')
