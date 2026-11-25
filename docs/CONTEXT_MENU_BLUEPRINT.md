# Контекстные меню — отдельные Designer

Актуальное состояние: 21.11.2026. Виджеты находятся в `/Game/Prototype/UI/ContextMenu/`.

| Виджет | Назначение |
| --- | --- |
| `WBP_RecruiterContextMenu` | Только рекрутер: `Title_Recruit`, `Btn_Recruit`, `Text_Recruit` |
| `WBP_EnemyContextMenu` | Только противник: `Title_Attack`, `Btn_Attack`, `Text_Attack` |
| `WBP_ContextMenuBase` | Общие Blueprint-графы; Designer пустой |

Оформление каждого меню независимо редактируется в собственном Designer: цвета, шрифты, тексты, размеры, отступы и структура. Размер окна задаётся Canvas Slot элемента `Popup`. `Btn_Dismiss` — прозрачная кнопка на весь экран для закрытия снаружи; она должна оставаться под `Popup`.

У рекрутера также добавлены `Btn_Talk` / `Text_Talk`: кнопка «Поговорить» запускает подход и диалог. Её событие `TalkToRecruiter` находится в собственном Graph рекрутера. [Описание диалогов](DIALOGUE_SYSTEM.md).

## Логика

В `BP_ThirdPersonPlayerController`, EventGraph, событие **On Context Menu Requested (ExplorationCamera)** проверяет цель через `Cast To TGRecruiter`. Успех создаёт `WBP_RecruiterContextMenu`, Cast Failed — `WBP_EnemyContextMenu`. Затем `ActivateContextMenu` передаёт виджет существующему компоненту камеры.

В каждом дочернем виджете `Event Construct` вызывает родительский `InitializeMenu`, передавая `Popup`, кнопку действия, её текст и `Btn_Dismiss`. При замене этих элементов нужно обновить четыре ссылки в вызове. Подпись действия берётся из собственного TextBlock.

В родителе `WBP_ContextMenuBase`:

- `InitializeMenu` сохраняет ссылки на элементы и связывает клики с `ChooseAction` / `RequestClose`.
- `ChooseAction` отправляет выбор компоненту камеры; `RequestClose` закрывает меню.
- `GetActionButton` / `GetActionText` возвращают элементы дочернего Designer.
- `OnPreviewKeyDown` закрывает меню на Escape / Space; `OnMouseButtonDown` — на ПКМ.
- `PositionPopup` располагает окно у курсора в границах экрана, используя размер собственного `Popup` и переменную `PopupOffset`.

Общую обработку менять в родителе. Поведение одного меню можно изменить, переопределив событие/функцию в дочернем Blueprint. После правок — Compile / Save. При разделении C++ не менялся, пересборка не нужна.

В существующем C++ остаются навигация, игровые проверки найма/атаки, различение клика и вращения камеры, проверка цели, блокировка мирового ввода и восстановление после UI mouse-up. `TGWidgetEditingLibrary` используется только инструментами создания Designer.

## Откат

Прежний объединённый `WBP_WorldContextMenu` сохранён без изменений.

Чтобы вернуться к нему: остановить Play, в двух узлах **Create Widget** события **On Context Menu Requested** контроллера выбрать `WBP_WorldContextMenu`, затем Compile / Save. Для возврата раздельных меню назначить `WBP_RecruiterContextMenu` успешной ветке Cast, `WBP_EnemyContextMenu` — Cast Failed.

То же через существующий Python remote runner:

- `Content/Developers/Codex/TopDownInteraction/use_combined_context_menu.py` — общий Designer.
- `Content/Developers/Codex/TopDownInteraction/use_separate_context_menus.py` — два Designer.

Скрипты меняют только классы двух виджетов и сохраняют контроллер. Не запускать во время Play.

Для возврата к исходному C++-меню снять **Use Blueprint Context Menu** у `ExplorationCamera` в контроллере, Compile / Save. Возврат флажка включает текущие Blueprint-меню. Скрипты `use_native_context_menu.py` / `use_blueprint_context_menu.py` меняют этот же флажок.

Полные снимки с SHA-256 в `manifest.json`:

- `docs/rollback/context_menu_before_split_2026-11-21.zip` — общий Designer, контроллер и документация перед разделением.
- `docs/rollback/context_menu_before_blueprint_2026-11-21.zip` — исходники и контроллер до первоначального переноса UI в Blueprint.

Для восстановления снимка закрыть редактор, отдельно сохранить дальнейшие правки затронутых файлов, распаковать нужные файлы с сохранением путей. Первый архив не требует пересборки; второй при восстановлении C++ требует сборки. Снимки включают изменения предыдущих этапов из рабочей копии; это не возврат к Git HEAD.

## Проверка

Отчёты в `Content/Developers/Codex/TopDownInteraction/`:

- `separate_menus_runtime.json` — 32 проверки раздельных меню: классы, подписи, закрытие, найм, модальные окна, V, вращение, отмена нападения и переход в настоящий бой.
- `combined_menu_rollback_runtime.json` — 31 проверка того же сценария после возврата к общему Designer.
- `separate_menu_verification.json` — структура, общие функции, классы в контроллере, ошибки графов, целостность снимка и отсутствие несохранённых пакетов.

В обоих PIE-сценариях выбор и закрытие проходят через настоящий `OnClicked` кнопок. Аппаратные нажатия не инжектируются. Редактор должен быть активен: потеря фокуса закрывает меню по существующей игровой логике. Карты и состояние армии из PIE не сохраняются.

Исторические `blueprint_menu_runtime.json`, `native_menu_rollback_runtime.json` и `blueprint_migration_verification.json` относятся к первоначальному переносу общего меню в Blueprint.
