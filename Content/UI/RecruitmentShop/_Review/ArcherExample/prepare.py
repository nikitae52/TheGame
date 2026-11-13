from pathlib import Path
import hashlib,json
base=Path('Content/UI/RecruitmentShop/_Review');work=base/'ArcherExample'
root=Path('C:/Unreal projects/TheGame')
hashes={p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'Content/UI/RecruitmentShop').rglob('*.uasset')}
(work/'asset_hashes_before.json').write_text(json.dumps(hashes,indent=2))
s=(base/'CloseCorner/preview.py').read_text(encoding='utf-8').replace('/_Review/CloseCorner','/_Review/ArcherExample')
needle="            assert shop.get_editor_property('Scroll_AvailableUnits').get_children_count()==3"
extra='''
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
'''
assert needle in s;s=s.replace(needle,needle+extra)
s=s.replace("screenshot('shop_1920x1080')","screenshot('Recruitment_Archer_Selected_1920x1080')").replace("screenshot('shop_2560x1440')","screenshot('Recruitment_Archer_Selected_2560x1440')")
(work/'preview.py').write_text(s,encoding='utf-8')
