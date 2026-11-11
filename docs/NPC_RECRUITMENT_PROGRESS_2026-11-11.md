# NPC и меню найма — состояние на 11.11.2026

## Точка продолжения

Фактическая рабочая копия этой сессии — `FriendGame/TheGame.uproject`, карта `/Game/Prototype/Maps/L_Exploration`. В начале беседы рекомендации исходили из `JRPGPrototype`, но подключение к открытому Unreal Editor и расположение созданного пользователем NPC подтвердили работу именно в **FriendGame**. Не переносить эти изменения автоматически в JRPGPrototype и не принимать старые записи ниже в общем PROGRESS.md за актуальный путь текущей работы.

Пользователь выбрал делать механику вручную с пошаговыми объяснениями. Агент читает живые графы по просьбе пользователя и объясняет недостающие провода. Единственное непосредственное изменение игровых ассетов агентом в этой сессии — подгонка головы NPC по отдельной просьбе пользователя. Последующие проверки графов не изменяли их, не компилировали и не сохраняли.

Следующая тема — оформление UI в `WBP_RecruitmentMenu`, затем карточки войск. Покупка войск пока не нужна и не реализована. В беседе предложен отдельный переиспользуемый виджет `WBP_RecruitmentCard`; его создание не подтверждено. Задуманные ранее интерфейс `BPI_Interactable` и универсальная система взаимодействия не реализовывались: текущая схема использует конкретную ссылку `CurrentRecruiter` для одного NPC.

Полные формулировки вопросов и итоговых ответов: [CHAT_NPC_RECRUITMENT_2026-11-11.md](CHAT_NPC_RECRUITMENT_2026-11-11.md).

## Что пользователь сделал вручную

- Создал `/Game/Prototype/NPC/BP_RecruiterNPC` на основе Actor и поставил на карту мира.
- Назначил тело `/Game/Meshes/Ranger_mesh/SK_RoyalGuard_Body` и зацикленную анимацию `/Game/Meshes/Ranger_mesh/Animations/royal_idle`.
- У размещённого NPC при проверке головы был масштаб `(0.5, 0.5, 0.5)` и Location `(-10, -520, 0)`.
- Добавил физическую капсулу `body_colision` и отдельную сферу `InterractionZone` (названия приведены как в реальном Blueprint, включая опечатки).
- Настроил сферу: Radius `400`, Query Only, Pawn = Overlap, Generate Overlap Events = true. При масштабе Actor 0.5 это примерно 2 м радиуса в мире.
- Создал подсказку `WBP_InteractionPrompt` и компонент `InterractionPromt`; подсказка показывается при входе игрока и скрывается при выходе. Пользователь подтвердил работу в Play.
- Создал в `BP_ThirdPersonPlayerController` переменную `CurrentRecruiter` типа `BP_RecruiterNPC Object Reference`, запись Self при входе и очистку при выходе.
- Подключил E с проверкой Is Valid(CurrentRecruiter). Промежуточный вариант с Print String был проверен пользователем.
- Создал `/Game/Prototype/UI/WBP_RecruitmentMenu`, включил Is Focusable и подключил открытие/кнопку закрытия.

## Последняя проверка живого редактора перед записью прогресса

Проверка выполнена 11.11.2026 около 21:29 Europe/Berlin через Python Remote Execution. Снимок графов: [npc_recruitment_2026-11-11/recruitment_audit.json](npc_recruitment_2026-11-11/recruitment_audit.json).

Все три Blueprint сообщили `BlueprintStatus.BS_UP_TO_DATE`:

- `/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController`;
- `/Game/Prototype/NPC/BP_RecruiterNPC`;
- `/Game/Prototype/UI/WBP_RecruitmentMenu`.

### Контроллер

```text
E: Pressed
  → Is Valid(CurrentRecruiter)
  → Create Widget(WBP_RecruitmentMenu, Owning Player = Self)
  → Add to Viewport(ZOrder = 200)
  → Show Mouse Cursor = true
  → Set Input Mode UI Only
```

У Set Input Mode UI Only: Player Controller = Self, In Widget to Focus = созданное меню, Flush Input = true. Исходные ветки настройки Enhanced Input IMC_Default/IMC_MouseLook и touch controls сохранились. C++ `AJRPGExplorationGameMode::InitGame` назначает этот Blueprint контроллером мира; значения CDO GameMode до InitGame могут показывать базовый PlayerController и не определяют фактический runtime-класс.

### Передача ссылки из NPC

```text
Begin Overlap(InterractionZone)
  → Other Actor == Get Player Pawn(0)
  → Branch True
  → Set Visibility(InterractionPromt, true)
  → Cast To BP_ThirdPersonPlayerController(Get Player Controller(0))
  → Set CurrentRecruiter = Self

End Overlap(InterractionZone)
  → Other Actor == Get Player Pawn(0)
  → Branch True
  → Set Visibility(InterractionPromt, false)
  → Cast To BP_ThirdPersonPlayerController(Get Player Controller(0))
  → Set CurrentRecruiter = None
```

### Закрытие меню

```text
On Clicked(BTN_Close)
  → Remove from Parent(Target = Self)
  → Show Mouse Cursor = false(Target = Get Owning Player)
  → Set Input Mode Game Only(Player Controller = Get Owning Player)
```

Flush Input у Set Input Mode Game Only = false. Это не было обозначено ошибкой в текущем варианте.

Ранее в переписке в контроллере действительно отсутствовала ветка E, а в NPC были разорваны два белых провода очищения ссылки. Позднее пользователь их восстановил. Затем в меню не хватало белого провода Remove from Parent → Set Show Mouse Cursor. **В последней проверке этот провод уже есть**, и это не остающаяся задача.

Предел подтверждения: проверены реальные узлы, пины, связи и статус компиляции в открытом редакторе, включая несохранённые на момент прежних проверок изменения. Агент не выполнял финальный полный игровой прогон E → меню → закрыть → движение после последней правки; отдельного подтверждения пользователя об этом полном цикле в переписке нет. Не объявлять runtime-проверку завершённой только на основании BS_UP_TO_DATE. Статус компиляции сам по себе также не доказывает сохранение каждого пакета на диск.

## Голова NPC

Выбрана `/Game/Meshes/Ranger_mesh/Faces/Erno/Erno_FaceMesh`. Агент подогнал её по просьбе пользователя непосредственно в открытом редакторе:

- Компонент `head` — дочерний для `NPCMesh`.
- Parent Socket = `neck_01`.
- Relative Location примерно `(-141.085260, 37.650891, -0.000003)`.
- Relative Rotation: Pitch `-90`, Yaw примерно `-14.274077`, Roll `0`.
- Relative Scale `(1, 1, 1)`.
- Смещение вычислено как обратное преобразование референсной кости neck_01 модели головы; затем проверено визуально спереди и сбоку.
- Измеренное расхождение шейных точек при проверке: примерно `0.0000152` см.
- Blueprint после подгонки был скомпилирован и сохранён. Для обновления живого предпросмотра после компиляции включалось обновление анимаций в редакторе у компонентов экземпляра.

Артефакты: [вид спереди](npc_recruitment_2026-11-11/refreshed_front.png), [вид сбоку](npc_recruitment_2026-11-11/after_side.png), [проверка головы](npc_recruitment_2026-11-11/verification.json), [исходное/новое смещение](npc_recruitment_2026-11-11/fit_report.json). Резервная копия Blueprint до подгонки сохранена в `docs/npc_recruitment_2026-11-11/BP_RecruiterNPC_before_head_fit.uasset.bak`; исходный временный файл также остаётся в `Saved/NPCHeadFit/`. Это версия до дальнейшей ручной работы над взаимодействием, а не актуальный NPC.

## Нерешённые ресурсы и дальнейшая структура

У всех четырёх отдельных голов Cooper/Erno/Ettore/Kristofer отсутствует часть ссылочных ресурсов MetaHuman, в том числе материалы кожи/глаз. Наличие ссылок в пакетах и отсутствие файлов проверялись; это не ошибка крепления головы. Пользователь решил отложить текстуры. Готовая отдельная человеческая голова с полным набором материалов в проверенных каталогах проектов не обнаружена. Manny/Quinn — цельные манекены с материалами, а не готовые отдельные человеческие головы.

Сейчас только внешний вид/события меню относятся к WBP_RecruitmentMenu. При реализации покупки меню должно передавать запрос, отдельная логика найма — проверять деньги/доступность/лимиты, общее состояние игры — хранить деньги и состав армии между миром и ареной. Это архитектурная рекомендация, а не уже созданные подсистемы. Деньги, покупка, состав армии для купленных отрядов, дисковые сохранения и закрытие меню по Esc этим этапом не реализованы.

## Подключение для продолжения

Пользователь включил Edit → Project Settings → Python → Enable Remote Execution. Обнаруженный редактор: UE 5.8.4, project_root = `C:/Users/Orsted/Documents/Unreal Projects/FriendGame/`. EngineWire и ModelContextProtocol в этой копии выключены; использовался штатный Python Remote Execution.

Вспомогательные скрипты находятся в `Saved/NPCHeadFit/`; для долговременного сохранения копии `remote_client.py` и `audit_recruitment.py` записаны рядом с артефактами в docs. Запускать клиент через установленный Python движка, поскольку короткая команда `python` в этой среде не работала:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\ThirdParty\Python3\Win64\python.exe' 'Saved\NPCHeadFit\remote_client.py' 'Saved\NPCHeadFit\audit_recruitment.py'
```

Рабочая папка для этой команды — FriendGame. Клиент выбирает ровно один редактор с FriendGame в данных узла. Скрипт аудита читает Blueprint через BlueprintEditorLibrary, ObjectIterator(K2Node) и BlueprintGraphPinLibrary, не компилируя и не сохраняя игровые ассеты.
