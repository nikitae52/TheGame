# Клады с золотом — 21.11.2026

Существующая `Btn_Dig` подключена к скрытым точкам. На навигационном уровне добавлены клады 250/500 золота; получение однократное в рамках сессии, состояние переживает смену карты.

[Настройка точек, Designer окна, проверки и откат](../../../../docs/TREASURE_SYSTEM.md).

Первоначальный редакторский скрипт `create_treasure_assets.py` перенесён в локальный архив `Saved/ScriptAudit/ArchivedPythonAuthoring`. `test_treasure.py` запускает проверки в PIE, а `verify_treasure.py` проверяет сохранённый результат. Перед тестом остановить Play. Тест сам запускает и завершает PIE. Отчёты: `treasure_assets.json`, `treasure_runtime.json`, `treasure_verification.json`.
