# Простое преследование — 12.11.2026

Это описание первого варианта. Актуальная логика возвращения и повторного агра, ограничения ручного режима работы и точка продолжения: [ENCOUNTERS_PROGRESS_2026-11-12.md](../Notes/ENCOUNTERS_PROGRESS_2026-11-12.md). Переписка: [CHAT_ENCOUNTERS_2026-11-12.md](../Notes/CHAT_ENCOUNTERS_2026-11-12.md).

Blueprint: `/Game/Prototype/Encounters/BP_WorldEncounter`, `EventGraph`.

```text
Event BeginPlay → Delay (0.3 s) → AI MoveTo
                      ↑            ├ On Success ─┐
                      └────────────┴ On Fail ─────┘

Self ──────────────────────────→ Pawn
Get Player Character (index 0) ─→ Target Actor
```

`Acceptance Radius = 120`, `Stop on Overlap = true`, скорость 250 см/с.
Оба результата движения возвращаются к задержке: враг снова начинает идти,
если герой отошёл после остановки. Пустые Tick и ActorBeginOverlap сохранены
ниже рабочего графа. Модель и анимации пользователя сохранены.

На L_Exploration добавлен NavMesh_Exploration. Навигация построена и сохранена.
В Play проверены подход к герою и повторное преследование после его перемещения.
Тестовые перемещения были только в PIE; размещение на карте не изменялось.

Это этап движения. Радиус обнаружения, возвращение домой и запуск боя
в этот Blueprint пока не добавлялись.

Результат проверки: `runtime_test.json`, итоговая проверка: `verification.json`.
Исходные файлы на диске перед изменениями: `*.before.bak`.
