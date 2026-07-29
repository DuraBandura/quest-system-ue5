# Quest System for Unreal Engine 5

Квестовая система (плагин) для UE5: C++ ядро + поддержка Blueprints, data-driven, event-driven прогресс, ветвление, зависимости, save/load (слот + JSON), debug-меню.

## Как открыть и собрать
1. Unreal Engine 5.4, Visual Studio 2022 (C++).
2. ПКМ по QuestSystemDemo.uproject -> Generate Visual Studio project files.
3. Открыть появившийся .sln, собрать проект (Build). Либо открыть .uproject в UE - движок предложит собрать.
4. В редакторе открыть карту Content/Maps/NewMap1, нажать Play.

## Структура
- Plugins/QuestSystem/ - ядро плагина (менеджер, данные, события, save/load, провайдер).
- Source/QuestSystemDemo/ - демо-проект и debug-меню (UMG).
- Content/ - ассеты квестов (DA_*), каталог (DA_Catalog), карта.

## Debug-меню (на карте стоит DebugWidgetSpawner)
1/2 или стрелки - выбор квеста; E - действие (взять/продвинуть/выбор ветки);
4/5/6 - бросить/завершить/провалить; Q - назад; C/V - save/load; Z/X - JSON.

Подробности - в PROJECT_CONTEXT.md и документе с архитектурой.