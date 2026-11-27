"""Apply Ukrainian player-facing text to the project's authored Unreal assets."""
import json
import re

import unreal


TEXT = {
    'Щоб знищити кристал - переможіть противника поруч':'Щоб знищити кристал, переможіть загін поруч.',
    'Атаковать':'Атакувати','Противник':'Ворог','Поговорить':'Поговорити','Нанять войска':'Найняти війська',
    'Рекрутер':'Вербувальник','Закрыть':'Закрити','Реплика собеседника. Текст заполняется из отдельного Dialogue Data Asset.':'Репліка співрозмовника',
    'Вариант ответа':'Варіант відповіді','Найдено золото: 250':'Знайдено золота: 250','Клад найден!':'Скарб знайдено!',
    'Продолжить':'Продовжити','E — поговорить':'E — поговорити','Here you will be able to hire tropps at some point (hopefully)':'Тут можна найняти війська.',
    'No quests to display.':'Немає завдань.','Select a quest to view its details.':'Виберіть завдання, щоб переглянути подробиці.',
    'Lost Scrolls':'Загублені сувої','Mystery of the Old Tower':'Таємниця старої вежі',
    'Letter to the Herbalist':'Лист до травника','Tracks by the Crossing':'Сліди біля переправи',
    'Show completed quests':'Показати виконані завдання','Description':'Опис','Objectives':'Цілі','Reward':'Нагорода',
    'The watchman saw a light in the abandoned tower. Search the gatehouse by the northern gates.':
        'Вартовий бачив світло в покинутій вежі. Обшукайте вартівню біля північної брами.',
    '• Find the key to the old tower.':'• Знайдіть ключ від старої вежі.','150 XP · 60 Gold':'150 досвіду · 60 золота',
    'City Guard':'Міський вартовий','Defence':'Захист','Initiative':'Ініціатива','Speed':'Швидкість',
    'Health':'Здоров’я','Damage':'Шкода','Penetration':'Пробиття броні','Squad Capacity 10 / 20':'Місткість загону: 10 / 20',
    'Leadership':'Лідерство','Attack':'Атака','Archer':'Лучник','Militia':'Ополченець','Recruitment':'Найм війська',
    '40 Gold':'40 золота','60 Gold':'60 золота','25 Gold':'25 золота','2,450 Gold':'2 450 золота','400 Leadership':'Лідерство: 400',
    'Max':'Макс.','Text Block':'','SPELL NAME':'НАЗВА ЗАКЛИНАННЯ','Something about spell ':'Опис заклинання',
    'Close':'Закрити','Recruit':'Найняти','Maximum quantity':'Максимальна кількість',
    'Загине створінь:':'Загине бійців:','Буде удар у відповідь':'Ворог завдасть удару у відповідь',
    'Безопасные дороги':'Безпечні дороги',
    'Разбейте вражеские отряды, перекрывшие дороги. Нужные цели перечислены в журнале; остальных противников уничтожать для этого задания не требуется.':
        'Розбийте ворожі загони, що перекрили дороги. Потрібні цілі перелічено в журналі. Інших ворогів можна оминути.',
    'Уничтожить указанные отряды':'Знищити зазначені загони',
    'Отряд за длинной стеной':'Загін за довгою стіною','Отряд у северного прохода':'Загін біля північного проходу',
    'Отряд на восточной дороге':'Загін на східній дорозі','Забытый тайник':'Забута схованка',
    'Селянин рассказал о старом тайнике к востоку от рекрутера, на южной стороне дороги. Найдите и раскопайте его, затем вернитесь к селянину.':
        'Селянин розповів про стару схованку на південному боці дороги, на схід від вербувальника. Знайдіть і розкопайте її, а потім поверніться до селянина.',
    'Раскопать тайник селянина':'Розкопати схованку селянина','Старый тайник у южной дороги':'Стара схованка біля південної дороги',
    'Нужны надёжные люди в отряд? Я могу подобрать бойцов. Спрашивай, что тебя интересует.':
        'Потрібні надійні люди до загону? Я можу підібрати бійців. Запитуй, що тебе цікавить.',
    'Кто ты?':'Хто ти?','До свидания':'До побачення','До свидания.':'До побачення.',
    'Я собираю добровольцев и помогаю командирам набрать отряд. У каждого бойца своя цена, а размер армии ограничен твоим лидерством.':
        'Я збираю добровольців і допомагаю командирам набрати загін. У кожного бійця своя ціна, а розмір війська залежить від твого лідерства.',
    'Вернуться к разговору':'Повернутися до розмови','Вернуться к разговору.':'Повернутися до розмови.',
    'Покажи, кого можно нанять':'Покажи, кого можна найняти',
    'Здравствуй, путник. Может, поможешь с одним старым тайником?':'Вітаю, мандрівнику. Допоможеш відшукати одну стару схованку?',
    'Что за тайник?':'Що за схованка?','Напомни, где искать тайник.':'Нагадай, де шукати схованку.',
    'Я раскопал тайник.':'Я розкопав схованку.','Как дела?':'Як справи?',
    'На южной дороге, восточнее рекрутера, спрятан старый тайник. Подойди ближе и воспользуйся лопатой. Найденное золото оставь себе; когда вернёшься, я дам ещё награду за помощь. Её размер записан в журнале.':
        'На південній дорозі, на схід від вербувальника, є стара схованка. Підійди ближче й скористайся лопатою. Знайдене золото залиш собі. Коли повернешся, дам винагороду за допомогу. Її розмір записано в журналі.',
    'Хорошо, я найду его.':'Гаразд, я її знайду.','Пока не готов.':'Поки що не готовий.',
    'Спасибо! Задание записано в журнал. Если тайник уже найден, просто расскажи мне об этом.':
        'Дякую! Завдання записано в журналі. Якщо ти вже знайшов схованку, просто скажи мені.',
    'Ищи восточнее рекрутера, на южной дороге. Когда окажешься рядом, появится золотой огонёк, а лопата станет доступна.':
        'Шукай на схід від вербувальника, на південній дорозі. Коли підійдеш ближче, побачиш золотий вогник і зможеш скористатися лопатою.',
    'Понятно.':'Зрозуміло.',
    'Спасибо за помощь! Вот обещанная награда. Золото из тайника тоже остаётся у тебя.':
        'Дякую за допомогу! Ось обіцяна винагорода. Золото зі схованки теж твоє.',
    'Благодаря тебе одним забытым делом стало меньше. Удачной дороги!':'Завдяки тобі на одну забуту справу менше. Щасливої дороги!',
    'Peasant':'Селянин','Guardian':'Вартовий','Knight':'Лицар','Ghost':'Привид',
    'Skeleton':'Скелет-мечник','Skeleton Archer':'Скелет-лучник','Zombie':'Зомбі',
    'Fire Pillar':'Вогняний стовп','Uh hotty':'Уражає ворогів вогнем у вибраній ділянці.',
    'Frost Missle':'Крижаний снаряд','Good to freeze water':'Уражає холодом і заморожує воду.',
    'Haste':'Прискорення','Kinda useful with slow units':'Прискорює союзного бійця.',
    'Oil puddle':'Калюжа олії','Slippery situation':'Розливає олію на вибраній ділянці.',
    "Viper's Kiss":'Поцілунок гадюки','Drains life from every living creature':'Отруює ціль.',
    'Rain':'Злива','oh no water':'Викликає дощ над вибраною ділянкою.',
    'Frostbite':'Обмороження','Icebound':'Скутий кригою','Poison':'Отруєння','Wet':'Намокання',
    'HP : {Health} | AP : {AP} ':'Здоров’я: {Health} | ОД: {AP}',
    'Round {N}':'Раунд {N}','Отряд':'Загін','Загине створінь: {min}':'Загине бійців: {min}',
    'Загине створінь: {min}-{MAX}':'Загине бійців: {min}–{MAX}',
}


def translate(value):
    return TEXT.get(str(value),str(value))


def source_text(value):
    match = re.fullmatch(r'NSLOCTEXT\("(?:\\.|[^"\\])*", "(?:\\.|[^"\\])*", (?:, )?("(?:\\.|[^"\\])*")\)',value)
    if match:
        return json.loads(match[1])
    if value.startswith('INVTEXT('):
        return json.loads(value[8:-1])
    return value


def unit_table_matches(actual,expected):
    if len(actual)!=len(expected):
        return False
    for current,desired in zip(actual,expected,strict=True):
        if {key:value for key,value in current.items() if key!='UnitName'} != {key:value for key,value in desired.items() if key!='UnitName'}:
            return False
        if source_text(current['UnitName'])!=source_text(desired['UnitName']):
            return False
    return True


def localize_journal_heading(tree,widgets):
    # The English title was a separate image over the parchment.
    old = next(widget for widget in widgets if widget.get_name()=='Image_Title')
    label = next((widget for widget in widgets if widget.get_name()=='Text_JournalHeading'),None)
    if label and label.get_parent():
        return False
    tree.get_outer().modify()
    tree.modify()
    label = label or unreal.new_object(unreal.TextBlock,outer=tree,name='Text_JournalHeading')
    label.set_text('Журнал завдань')
    label.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    label.set_editor_property('justification',unreal.TextJustify.CENTER)
    font = next(widget for widget in widgets if widget.get_name()=='Heading_Description').get_editor_property('font').copy()
    font.set_editor_property('size',84)
    label.set_font(font)
    label.set_color_and_opacity(unreal.SlateColor(specified_color=unreal.LinearColor(.125,.045,.013,1)))
    previous = old.get_editor_property('slot')
    slot = old.get_parent().add_child_to_canvas(label)
    center = previous.get_position()+previous.get_size()*.5
    slot.set_position(unreal.Vector2D(center.x-395,previous.get_position().y-10))
    slot.set_size(unreal.Vector2D(790,113))
    slot.set_z_order(previous.get_z_order())
    old.modify()
    old.set_visibility(unreal.SlateVisibility.COLLAPSED)
    return True


def localize():
    assets = unreal.EditorAssetLibrary
    blueprint = unreal.BlueprintEditorLibrary
    roots = ('/Game/UI','/Game/Prototype','/Game/Intro','/Game/Blueprints/Spells')
    paths = sorted({path.split('.')[0] for root in roots for path in assets.list_assets(root,True,False)})
    widgets = {path:assets.load_asset(path) for path in paths if '/WBP_' in path and '/_Review/' not in path}
    trees = {tree.get_outer():tree for tree in unreal.ObjectIterator(unreal.WidgetTree) if tree.get_outer()}
    text_widgets = {}
    for widget in unreal.ObjectIterator(unreal.TextBlock):
        text_widgets.setdefault(widget.get_outer(),[]).append(widget)
    all_widgets = {}
    for widget in unreal.ObjectIterator(unreal.Widget):
        if isinstance(widget.get_outer(),unreal.WidgetTree):
            all_widgets.setdefault(widget.get_outer(),[]).append(widget)
    changed = set()
    for path,asset in widgets.items():
        tree = trees.get(asset)
        if path=='/Game/UI/QuestJournal/WBP_QuestJournal':
            if localize_journal_heading(tree,all_widgets[tree]):
                changed.add(asset)
        for widget in all_widgets.get(tree,[]):
            old = str(widget.get_editor_property('tool_tip_text'))
            new = translate(old)
            if old!=new:
                asset.modify()
                widget.modify()
                widget.set_tool_tip_text(new)
                changed.add(asset)
        for widget in text_widgets.get(tree,[]):
            old = str(widget.get_text())
            new = translate(old)
            if old!=new:
                asset.modify()
                widget.modify()
                widget.set_text(new)
                changed.add(asset)
        for graph in blueprint.list_graphs(asset):
            editor = unreal.BlueprintGraphEditor.get_graph_editor(graph)
            for node in editor.list_all_nodes():
                for pin in node.list_all_pins():
                    if str(pin.get_pin_type_display_string())!='Text' or pin.list_connected_pins():
                        continue
                    old = str(pin.get_pin_value())
                    source = source_text(old)
                    new = translate(source)
                    if new!=source or source_text(source)!=source:
                        while source_text(new)!=new:
                            new = source_text(new)
                        new = translate(new)
                        asset.modify()
                        pin.set_pin_value(new)
                        changed.add(asset)
    for asset in sorted(changed,key=lambda item:item.get_path_name()):
        blueprint.compile_blueprint(asset)
        assert assets.save_loaded_asset(asset,False)

    for path in paths:
        if '/DA_' in path:
            asset = assets.load_asset(path)
            if isinstance(asset,unreal.TGQuestDefinition) and any(translate(value)!=str(value) for value in (asset.title,asset.description)):
                asset.modify()
                asset.title=translate(asset.title)
                asset.description=translate(asset.description)
                objectives=list(asset.objectives)
                for objective in objectives:
                    objective.text=translate(objective.text)
                    targets=list(objective.targets)
                    for target in targets:
                        target.label=translate(target.label)
                    objective.targets=targets
                asset.objectives=objectives
                assert asset.validate_quest() is not None and assets.save_loaded_asset(asset,False)
            if isinstance(asset,unreal.TGDialogueAsset):
                nodes=list(asset.nodes)
                if any(translate(node.line)!=str(node.line) for node in nodes):
                    asset.modify()
                    for node in nodes:
                        node.speaker=translate(node.speaker)
                        node.line=translate(node.line)
                        choices=list(node.choices)
                        for choice in choices:
                            choice.text=translate(choice.text)
                        node.choices=choices
                    asset.nodes=nodes
                    assert asset.validate_dialogue() is not None and assets.save_loaded_asset(asset,False)
        if path.startswith('/Game/Blueprints/Spells/') and '/BP_' in path:
            asset = assets.load_asset(path)
            if not isinstance(asset,unreal.Blueprint):continue
            defaults = unreal.get_default_object(asset.generated_class())
            values = {}
            for name in ('spell_title','spell_description','effect_name','effect_description'):
                if not hasattr(defaults,name):continue
                old = str(getattr(defaults,name))
                new = translate(old)
                if old!=new:values[name]=new
            if values:
                asset.modify()
                defaults.modify()
                for name,value in values.items():
                    defaults.set_editor_property(name,value)
                assert assets.save_loaded_asset(asset,False)
        if '/NPC/BP_' in path:
            asset = assets.load_asset(path)
            if isinstance(asset,unreal.Blueprint):
                defaults = unreal.get_default_object(asset.generated_class())
                if isinstance(defaults,unreal.TGInteractionNPC) and translate(defaults.display_name)!=str(defaults.display_name):
                    asset.modify()
                    defaults.modify()
                    defaults.set_editor_property('display_name',translate(defaults.display_name))
                    assert assets.save_loaded_asset(asset,False)

    table = assets.load_asset('/Game/DT_HumanUnits')
    library = unreal.DataTableFunctionLibrary
    before = json.loads(library.export_data_table_to_json_string(table))
    rows = [dict(row,UnitName=translate(source_text(row['UnitName']))) for row in before]
    if not unit_table_matches(before,rows):
        payload = json.dumps(rows,ensure_ascii=False)
        struct = library.get_data_table_row_struct(table)
        temporary = unreal.new_object(unreal.DataTable)
        assert library.fill_data_table_from_json_string(temporary,payload,struct)
        assert unit_table_matches(json.loads(library.export_data_table_to_json_string(temporary)),rows)
        table.modify()
        assert library.fill_data_table_from_json_string(table,payload,struct)
        assert unit_table_matches(json.loads(library.export_data_table_to_json_string(table)),rows)
        assert assets.save_loaded_asset(table,False)
    # Placed recruiters use an explicit display-name override on some maps.
    world_actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in world_actors.get_all_level_actors():
        if isinstance(actor,unreal.TGInteractionNPC) and translate(actor.display_name)!=str(actor.display_name):
            actor.modify()
            actor.set_editor_property('display_name',translate(actor.display_name))
    if unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages():
        assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    print(f'Translated {len(changed)} widget assets and matching quest, dialogue, spell and army text.')


if __name__=='__main__':
    localize()
