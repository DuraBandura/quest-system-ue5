# Quest System — База знаний проекта (AI handoff)

Единый источник контекста для ИИ-исполнителей задач по проекту. Рабочая схема: **оркестратор** (ведёт диалог с человеком, декомпозирует, принимает решения, проверяет) и **исполнитель** (нейросеть, которой дают ЭТОТ файл + одну задачу). Исполнитель следует файлу и не выходит за его рамки. Файл синхронизируется ПОЛНОЙ перезаписью (оркестратор выдаёт целиком в контрольных точках); якорных правок «замени строку X» НЕ используется, чтобы не плодить рассинхрон. ФОРМАТ ФАЙЛА: каждый пункт списка и каждый абзац — ОДНА физическая строка без внутренних переносов (md-редактор человека сам делает мягкий перенос; жёсткие переносы внутри пункта ломают отображение). Переносы — только между разными элементами и внутри кодовых блоков.

---

## 0. Как пользоваться

- Исполнитель получает этот файл + формулировку одной задачи от оркестратора.
- Делает только запрошенное, опираясь на разделы 4–5 как на закон.
- Раздел 6 (TBD/открытое) трогать нельзя: эти сущности не спроектированы/не проверены. Если задача их затрагивает — стоп и вопрос оркестратору.
- Раздел 5.3 (реестр файлов) — физическое состояние кода. Статус «работает» = скомпилировано И проверено вживую.
- Раздел 10 — руководство по использованию системы (создание квестов, прогресс, события, debug-меню).
- Файл написан понятным языком без знания UE; словарь — раздел 9.

---

## 1. Мета проекта

- Квестовая система для Unreal Engine 5, реализация на C++ (Unreal C++ с макросами отражения).
- Движок: **Unreal Engine 5.4** (строго).
- Вид поставки: **плагин** (подключаемый модуль), переиспользуемый.
- Целевая аудитория кода: C++-ядро + удобство из **Blueprints**.
- Человек-заказчик умеет на **C**; объяснения — простыми словами, без лишнего жаргона.

---

## 2. Источник истины и работа с неоднозначностями

- **ТЗ — единственный источник истины.** Вопросы «у заказчика» не задаются; неясность → к ТЗ.
- Если ТЗ допускает «A или B», выбор УЖЕ сделан и зафиксирован в разделе 4. Исполнитель следует зафиксированному и не вводит новых решений без команды оркестратора.
- Функциональность ТЗ не нарушается: все перечисленные поля/функции/типы присутствуют; допускается иное *размещение* поля (статика vs рантайм), если поведение ТЗ сохранено.

---

## 3. Правила для ИИ-исполнителя

1. Делать ровно запрошенное. Не добавлять фичи/рефакторинг/файлы/абстракции сверх нужного.
2. Код только под UE 5.4 / C++ с корректными макросами: `UCLASS()`, `USTRUCT()`, `UPROPERTY()`, `UFUNCTION()`, `GENERATED_BODY()`. Соблюдать правила отражения Unreal.
3. Blueprint-доступ по спеке: `BlueprintCallable`/`BlueprintPure`/`BlueprintAssignable`/`BlueprintNativeEvent` и т.д. — осмысленно; состояние менять только через функции, не прямой записью полей из Blueprint.
4. **Event-driven**: логику квестов не строить на `Tick`. Прогресс — по событиям/через API. Debug-меню обновляется по событиям менеджера, не по тику.
5. **Soft Object References** (`TSoftObjectPtr`/`TSoftClassPtr`) для ссылок на ассеты.
6. **Статика и состояние раздельны.** `UQuestDataAsset` в рантайме НЕ мутируется; прогресс только в runtime-объектах.
7. **Расширяемость**: ключевые классы — с `virtual`-методами (п.6.4 ТЗ).
8. Минимальные зависимости модуля плагина: публичные `Core`, `CoreUObject`, `Engine`, `InputCore`; приватные `Json`, `JsonUtilities`. **UMG в ядро плагина НЕ тянем** (п.6.3) — debug-виджет живёт в демо-проекте (решение 18).
9. На этапе проектирования код не пишется — результат этапа это спека и UML.
10. **Стиль ответа:** абзацы и пункты списков писать ОДНОЙ физической строкой. Перенос — только между разными элементами и внутри кодовых блоков. Без повторов. Пункты меню UE — на РУССКОМ. Пути к файлам — ВСЕГДА полные, от корня проекта. После блока `PROJECT_CONTEXT.md` — КОРОТКИЙ список изменений.
11. **Проверка runtime-логики:** чистую логику `UObject` — automation-тестами; менеджер/геймплей — прогоном в Play на ПУСТОЙ карте. Флаг теста ОБЯЗАН быть ровно `EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter`. В тестах НЕ создавать `UGameInstanceSubsystem` через `NewObject` — крашит редактор.
12. **Вызов методов интерфейса (`UINTERFACE`/`IXxx`) — ТОЛЬКО через `IXxx::Execute_Метод(Объект, args)`, НИКОГДА напрямую.** Прямой вызов крашит редактор ассёртом UHT.
13. **Кириллица в C++-строках**: файлы с русскими литералами нужно сохранять в UTF-8 с BOM, иначе MSVC падает (C4129/C1001). Поэтому debug-меню на латинице, русские только в данных-ассетах.

---

## 4. Принятые проектные решения

Каждое разрешено ТЗ; новые альтернативы не рассматриваются без команды оркестратора.

1. **Формат статических данных = `UQuestDataAsset`.** **DataTable в v1 не реализуется.**
2. **Quest Manager = `UGameInstanceSubsystem`**, имя класса `UQuestSubsystem`. **Компонент в v1 не реализуется.**
3. **Каталог `UQuestCatalog`** — реестр «ID → soft-ссылка на `UQuestDataAsset`».
4. **Разделение статики и состояния цели.** `TargetValue` в статике, `CurrentValue` в runtime.
5. **Экспорт-макрос `QUESTSYSTEM_API` = пустая заглушка.**
6. **`CanAcceptQuest` НЕ const** (ленивая загрузка из soft-ref).
7. **`AcceptQuestWithData(UQuestDataAsset*)` — интеграционный вход** в обход каталога.
8. **`AQuestDemoGameMode` (хук) — УДАЛЁН в финальную чистку.** Раньше был обесточенным хуком для автопрогона; застрявшая строка `GlobalDefaultGameMode` в `Config/DefaultEngine.ini` вычищена вместе с удалением (делалось ЗАРАЗ, иначе краш запуска).
9. **On-screen HUD через `AddOnScreenDebugMessage` = УБРАН** (моргает в PIE без тика). Верификация — журнал вывода + debug-меню.
10. **Стенд шлёт в мир ТЕГ, а не ID цели** (`NotifyByTag`).
11. **Политика прогресса по тегу = «все активные по +1».** Одно событие с тегом прогрессит ВСЕ активные квесты с целью на этот тег. Контроль «гринд vs сюжет» = снятие/не-взятие квеста, НЕ модалка.
12. **`EQuestObjectiveType` = метка для данных/UI, НЕ ветка логики.** Доставка прогресса у всех типов одна — `NotifyByTag` по `TargetTag`. НЕ писать switch по `Type`.
13. **Единый канал доставки = `NotifyByTag(Tag, Delta)`.** Реализация собирает попадания в массив ПЕРЕД `UpdateProgress` (тот может завершить квест и удалить его из `ActiveQuests`).
14. **Стенд `AQuestInteractActor` — УДАЛЁН в финальную чистку.** Его роль перешла к debug-обвязке `ADebugWidgetSpawner` в демо-проекте (решение 19).
15. **Зависимости `Json`/`JsonUtilities` — приватные**, ради ТЗ п.4.4, дух п.6.3 соблюдён.
16. **Интеграция с инвентарём и ретроактивность = интерфейс `IQuestStateProvider`.** Инвентарь/мир ВНЕ плагина. Контракт — `int32 GetCountForTag(FName Tag) const`. При взятии квеста менеджер зовёт `ApplyRetroactiveProgress` и подтягивает прогресс (кламп до `TargetValue`). Вызов провайдера — ТОЛЬКО `Execute_GetCountForTag` (правило 12). Регистрация — `SetStateProvider(UObject*)`.
17. **Abandon ≠ Fail.** `AbandonQuest` — игрок сам бросает: убирается из активных, НЕ архивируется, можно взять заново. `FailQuest` — провален по условию: в архив `FailedQuests`. `CompleteQuest` — в архив `CompletedQuests`, выдаются награды.
18. **Debug UI живёт в демо-проекте, НЕ в ядре плагина** (не тянем UMG в модуль, п.6.3). Для показа без UE демо-проект пакуется в standalone-сборку.
19. **Debug-меню = `UDebugQuestWidget` (UMG) + обвязка `ADebugWidgetSpawner` (актёр) в демо-проекте.** Обвязка задаёт каталог/провайдер, создаёт виджет, биндит клавиши, делает курсор видимым. Виджет рисует список и выполняет действия через менеджер. Клавиши: `1`/`2`/стрелки — выбор; `E` — контекстное действие; `4`/`5`/`6` — abandon/force-complete/force-fail; `Q` — назад; `C`/`V`/`Z`/`X` — save/load/export/import.
20. **Продвижение из меню через `NotifyByTag`** (`ProgressFirstObjective` берёт тег первой невыполненной цели) — продвигаются все активные квесты с этим тегом (политика п.11).
21. **Выбор ветки через подменю**: если квест на этапе-выборе, по `E` открывается список вариантов (`GetChoicesForQuest`), навигация, подтверждение → `ChooseBranch`. Вариантов может быть больше двух (в т.ч. диалоги).
22. **Заблокированный квест показывает причину**: `QuestB [blocked] need: QuestA` (`GetMissingRequirements`).
23. **Награды выбранного квеста видны в debug-меню** (`GetQuestRewards` возвращает `Rewards` ассета; виджет печатает тип/ID/количество).

---

## 5. Спецификация: статические данные (ЗАФИКСИРОВАНО)

Данные заполняются в редакторе и НЕ изменяются в рантайме. Процедурная генерация НЕ реализуется (ТЗ п.2.2).

- `FQuestID` — обёртка над `FName`. `operator==` и `GetTypeHash` есть.
- `FObjectiveID` — обёртка над `FName`. `operator==` и `GetTypeHash` есть.
- `EQuestObjectiveType` (ТЗ п.3.3): `Kill`, `Collect`, `Interact`, `Reach`, `Custom`. МЕТКА (решение 12).
- `FQuestObjective` (статика), поля:
  - `ObjectiveID: FObjectiveID`
  - `Type: EQuestObjectiveType`
  - `TargetTag: FName` — по тегу `NotifyByTag` маршрутизирует прогресс; провайдер отвечает за ретроактивность
  - `TargetValue: int32`
  - `bIsOptional: bool`
  - Примечание: `CurrentValue` здесь НЕТ (решение 4).
- `FQuestStageTransition`, поля: `ChoiceID: FName`, `bIsDefault: bool`, `NextStageIndex: int32`.
- `FQuestStage`, поля: `StageIndex: int32`, `StageDescription: FText`, `Objectives`, `Transitions`.
- `EQuestRewardType` (ТЗ п.4.3): `XP`, `Item`, `UnlockQuest`, `Reputation`.
- `FQuestReward`, поля: `Type`, `RewardID: FName`, `Amount: int32`.
- `UQuestDataAsset`, поля: `QuestID`, `Title`, `Description`, `Stages`, `Rewards`, `RequiredQuests` (зависимости).
- `FQuestCatalogEntry`, поля: `QuestID`, `QuestData: TSoftObjectPtr<UQuestDataAsset>`.
- `UQuestCatalog`, поля: `Entries: TArray<FQuestCatalogEntry>`.

---

## 5.1 Спецификация: runtime, API, ветвление, события (ЗАФИКСИРОВАНО)

### Статусы
- `EQuestStatus`: `Active`, `Completed`, `Failed`, `Abandoned`. `Completed`/`Failed` → архив; `Abandoned` → удалить из активных, НЕ архивировать (решение 17).

### Runtime-состояние цели
- `FQuestObjectiveState`, поля: `ObjectiveID`, `CurrentValue`. `bCompleted` НЕ хранится (= `CurrentValue >= TargetValue`).

### UQuestObject (наследник UObject; создаётся менеджером через NewObject)
Поля: `QuestID`, `QuestData: UQuestDataAsset*`, `Status`, `CurrentStageIndex`, `ObjectiveProgress: TMap<FObjectiveID, FQuestObjectiveState>`.
Методы (все virtual): `Initialize`, `TryUpdateObjective`, `IsObjectiveComplete`, `AreCurrentStageRequiredObjectivesComplete`, `ActivateStage`, `SetStatus`.

### FQuestState / FQuestObjectiveView (read-only snapshot; возвращает GetActiveQuests)
- `FQuestObjectiveView`: `ObjectiveID, Type, TargetValue, CurrentValue, bIsOptional, bCompleted`.
- `FQuestState`: `QuestID, Title, Description, Status, CurrentStageIndex, CurrentStageDescription, Objectives`. Источник данных для UI.

### Контракт провайдера (решение 16)
- `UINTERFACE IQuestStateProvider`, метод `int32 GetCountForTag(FName Tag) const` (`BlueprintNativeEvent`, дефолт 0). Реализацию пишет потребитель плагина; для прогона — заглушка на обвязке (`ProvidedCounts`).
- Регистрация: `SetStateProvider(UObject*)` (хранится как `TWeakObjectPtr<UObject>`).
- Ретроактивный подтяг: `ApplyRetroactiveProgress` в `AcceptQuest`/`AcceptQuestWithData` ПОСЛЕ `OnQuestAccepted`. Вызов — ТОЛЬКО `Execute_GetCountForTag` (правило 12).

### API менеджера UQuestSubsystem
- `AcceptQuest(FQuestID)` — CanAcceptQuest → load → NewObject → активные → OnQuestAccepted → ApplyRetroactiveProgress.
- `AcceptQuestWithData(UQuestDataAsset*)` — обход каталога.
- `AbandonQuest(FQuestID)` — убрать из активных, НЕ архивировать, OnQuestAbandoned.
- `UpdateProgress(FQuestID, FObjectiveID, int32)` → OnObjectiveUpdated; при завершении этапа → ActivateStage+OnStageChanged или CompleteQuest.
- `NotifyByTag(FName Tag, int32 Delta)` — продвинуть все активные квесты с целью на тег. Маркер `[QuestTag] matched=N`.
- `CompleteQuest(FQuestID)` → архив CompletedQuests, GiveRewards, OnQuestCompleted.
- `FailQuest(FQuestID)` → архив FailedQuests, OnQuestFailed.
- `ChooseBranch(FQuestID, FName)` — выбор ветки по ChoiceID.
- `CanAcceptQuest(FQuestID)` — НЕ const; проверка `RequiredQuests` по архиву завершённых.
- `IsQuestComplete/IsQuestActive const`; `GetActiveQuests`; `GetCompletedQuestIDs/GetFailedQuestIDs`.
- `GiveRewards(const UQuestDataAsset*)` — **BlueprintNativeEvent** (дефолт только лог; тип награды числом: XP=0, Item=1, UnlockQuest=2, Reputation=3).
- `SaveQuests(SlotName="QuestSave", UserIndex=0)` / `LoadQuests(...)` — слот UE5. Бродкастят `OnQuestsSaved`/`OnQuestsLoaded`.
- `ExportQuestsToJsonFile(Path="")` / `ImportQuestsFromJsonFile(Path="")` — JSON; пустой Path → `Saved/QuestSave.json`.
- `SetStateProvider(UObject*)` — регистрация провайдера.
- `GetCatalogQuestIDs()` — все ID из каталога (для меню).
- `ProgressFirstObjective(FQuestID)` — продвинуть первую невыполненную цель через `NotifyByTag` (для меню).
- `GetChoicesForQuest(FQuestID)` — ChoiceID доступных переходов (для меню).
- `GetMissingRequirements(FQuestID)` — ID незавершённых квестов из `RequiredQuests` (почему blocked).
- `GetQuestRewards(FQuestID)` — награды квеста (`Rewards` ассета; для меню, решение 23).

### Наружные события (BlueprintAssignable) — контракт для UI (п.5.2)
- `FOnQuestSimple(FQuestID)`: OnQuestAccepted/Abandoned/Completed/Failed/Updated.
- `FOnQuestStage(FQuestID, int32)`: OnStageChanged.
- `FOnQuestObjective(FQuestID, FObjectiveID, int32 Current, int32 Target)`: OnObjectiveUpdated.
- `FOnQuestSaveLoad(int32 Count)`: OnQuestsSaved / OnQuestsLoaded.

### Ветвление (п.4.2.1) — ЗАКРЫТО
`AdvanceOrComplete`: цели выполнены → есть `bIsDefault` → автопереход; переходов нет → финал `CompleteQuest`; переходы без default → ждём `ChooseBranch`.

### Зависимости (п.4.2.2) — ЗАКРЫТО
`RequiredQuests` + проверка в `CanAcceptQuest` по архиву завершённых.

---

## 5.2 UML (ЗАФИКСИРОВАНО)

Рендерить любым PlantUML-совместимым инструментом. Отрендеренные PNG: `Docs/uml/QuestSystem_Classes.png` и `Docs/uml/QuestSystem_Sequence_API.png`. Диаграммы описывают ЯДРО плагина; debug-меню — надстройка в демо-проекте, не отражается. Диаграммы в латинице (кириллица и ключевое слово `struct` ломают рендер PlantUML — структуры показаны как `class <<struct>>`, поля на отдельных строках).

### Class diagram

```plantuml
@startuml QuestSystem_Classes
skinparam classAttributeIconSize 0
hide empty members

package "Engine (parents)" as Engine <<Rectangle>> {
  class UDataAsset <<engine>>
  class UObject <<engine>>
  class UGameInstanceSubsystem <<engine>>
}

package "Static data (editor, immutable at runtime)" as StaticData {
  class FQuestID <<struct>> {
    Value: FName
  }
  class FObjectiveID <<struct>> {
    Value: FName
  }
  enum EQuestObjectiveType {
    Kill
    Collect
    Interact
    Reach
    Custom
  }
  enum EQuestRewardType {
    XP
    Item
    UnlockQuest
    Reputation
  }
  class FQuestObjective <<struct>> {
    ObjectiveID: FObjectiveID
    Type: EQuestObjectiveType
    TargetTag: FName
    TargetValue: int32
    bIsOptional: bool
  }
  class FQuestStageTransition <<struct>> {
    ChoiceID: FName
    bIsDefault: bool
    NextStageIndex: int32
  }
  class FQuestStage <<struct>> {
    StageIndex: int32
    StageDescription: FText
  }
  class FQuestReward <<struct>> {
    Type: EQuestRewardType
    RewardID: FName
    Amount: int32
  }
  class UQuestDataAsset {
    QuestID: FQuestID
    Title: FText
    Description: FText
    RequiredQuests: FQuestID[]
  }
  class FQuestCatalogEntry <<struct>> {
    QuestID: FQuestID
    QuestData: TSoftObjectPtr
  }
  class UQuestCatalog {
    Entries: FQuestCatalogEntry[]
  }
}

package "Runtime state" as Runtime {
  enum EQuestStatus {
    Active
    Completed
    Failed
    Abandoned
  }
  class FQuestObjectiveState <<struct>> {
    ObjectiveID: FObjectiveID
    CurrentValue: int32
  }
  class UQuestObject {
    QuestID: FQuestID
    Status: EQuestStatus
    CurrentStageIndex: int32
    ObjectiveProgress: TMap
    --
    + Initialize(data)
    + TryUpdateObjective(id, delta): bool
    + IsObjectiveComplete(id): bool
    + AreCurrentStageRequiredObjectivesComplete(): bool
    + ActivateStage(index)
    + SetStatus(status)
  }
  class FQuestObjectiveView <<struct>> {
    ObjectiveID
    Type
    TargetValue
    CurrentValue
    bIsOptional
    bCompleted
  }
  class FQuestState <<struct>> {
    QuestID: FQuestID
    Title: FText
    Status: EQuestStatus
    CurrentStageIndex: int32
    Objectives: FQuestObjectiveView[]
  }
}

package "Integration (outside plugin)" as Integration {
  interface IQuestStateProvider {
    + GetCountForTag(Tag): int32
  }
}

package "Manager and events" as Manager {
  class UQuestSubsystem {
    + AcceptQuest(FQuestID)
    + AcceptQuestWithData(data)
    + AbandonQuest(FQuestID)
    + UpdateProgress(FQuestID, FObjectiveID, int32)
    + NotifyByTag(Tag, Delta)
    + CompleteQuest(FQuestID)
    + FailQuest(FQuestID)
    + ChooseBranch(FQuestID, FName)
    + CanAcceptQuest(FQuestID): bool
    + IsQuestComplete(FQuestID): bool
    + IsQuestActive(FQuestID): bool
    + GetActiveQuests(): FQuestState[]
    + GiveRewards(data)
    + SaveQuests() / LoadQuests()
    + ExportQuestsToJsonFile() / ImportQuestsFromJsonFile()
    + SetStateProvider(provider)
    + GetQuestRewards(FQuestID)
    --
    OnQuestAccepted
    OnQuestCompleted
    OnQuestFailed
    OnStageChanged
    OnObjectiveUpdated
    OnQuestsSaved / OnQuestsLoaded
  }
}

UQuestDataAsset --|> UDataAsset
UQuestCatalog --|> UDataAsset
UQuestObject --|> UObject
UQuestSubsystem --|> UGameInstanceSubsystem

UQuestDataAsset *-- "0..*" FQuestStage
UQuestDataAsset *-- "0..*" FQuestReward
FQuestStage *-- "0..*" FQuestObjective
FQuestStage *-- "0..*" FQuestStageTransition
FQuestObjective --> EQuestObjectiveType
FQuestReward --> EQuestRewardType

UQuestCatalog *-- "0..*" FQuestCatalogEntry
FQuestCatalogEntry ..> UQuestDataAsset : TSoftObjectPtr

UQuestObject --> UQuestDataAsset : QuestData
UQuestObject *-- "0..*" FQuestObjectiveState : ObjectiveProgress

UQuestSubsystem o-- "0..*" UQuestObject : active + archive
UQuestSubsystem ..> UQuestCatalog : resolve ID
UQuestSubsystem ..> FQuestState : returns snapshot
UQuestSubsystem ..> IQuestStateProvider : Execute_GetCountForTag
@enduml
```

### Sequence diagram

```plantuml
@startuml QuestSystem_Sequence_API
actor World
participant UI
participant Sub as UQuestSubsystem
participant Cat as UQuestCatalog
participant Data as UQuestDataAsset
participant Q as UQuestObject
participant Prov as IQuestStateProvider

UI -> Sub : bind OnQuestAccepted / OnObjectiveUpdated /\nOnStageChanged / OnQuestCompleted
World -> Sub : SetStateProvider(Prov)

== Accept quest ==
World -> Sub : AcceptQuest(QuestID)
Sub -> Sub : CanAcceptQuest? (RequiredQuests done?)
Sub -> Cat : resolve(QuestID)
Cat --> Sub : TSoftObjectPtr (UQuestDataAsset)
Sub -> Data : load from soft ref
Sub -> Q : NewObject + Initialize(Data)
Sub --> UI : broadcast OnQuestAccepted(QuestID)
Sub -> Prov : Execute_GetCountForTag(TargetTag)\n(retroactive)
Prov --> Sub : count
alt count > 0
  Sub -> Q : UpdateProgress(..., min(count,TargetValue))
  Sub --> UI : broadcast OnObjectiveUpdated
end

== Progress by tag (NotifyByTag) ==
loop each game event
  World -> Sub : NotifyByTag(Tag, +1)
  Sub -> Sub : collect current-stage objectives\nwith TargetTag==Tag in all active
  loop per match
    Sub -> Q : UpdateProgress(QuestID, ObjectiveID, +1)
    Q --> Sub : changed = true
    Sub --> UI : broadcast OnObjectiveUpdated(...)
  end
  alt all required objectives of stage done
    alt has bIsDefault transition
      Sub -> Q : ActivateStage(NextStageIndex)
      Sub --> UI : broadcast OnStageChanged(QuestID, idx)
    else choice stage (no default)
      UI -> Sub : ChooseBranch(QuestID, ChoiceID)
      Sub -> Q : ActivateStage(NextStageIndex)
      Sub --> UI : broadcast OnStageChanged(QuestID, idx)
    end
  end
end

== Completion ==
alt final stage done
  Sub -> Q : SetStatus(Completed)
  Sub -> Sub : GiveRewards(Data)
  Sub --> UI : broadcast OnQuestCompleted(QuestID)
  Sub -> Sub : archive to completed
end
@enduml
```

---

## 5.3 Реестр файлов (физическое состояние кода)

Плагин: `Plugins/QuestSystem/`. Корень проекта: папка `QuestSystemDemo` (где `QuestSystemDemo.uproject`).

```
Plugins/QuestSystem/
├── QuestSystem.uplugin                              [работает]
└── Source/QuestSystem/
    ├── QuestSystem.Build.cs                         [public Core/CoreUObject/Engine/InputCore, private Json/JsonUtilities]
    ├── Public/
    │   ├── QuestSystem.h                            [работает; QUESTSYSTEM_API = пусто]
    │   ├── QuestTypes.h                             [работает; ID/enum/структуры статики]
    │   ├── QuestDataAsset.h                         [работает; UQuestDataAsset]
    │   ├── QuestCatalog.h                           [работает; FQuestCatalogEntry + UQuestCatalog]
    │   ├── QuestObject.h                            [работает; проверен автотестом]
    │   ├── QuestSubsystem.h                         [работает; весь API + debug-методы + события save/load]
    │   ├── QuestSaveGame.h                          [работает; UQuestSaveGame + плоские POD-структуры]
    │   └── QuestStateProvider.h                     [работает; UINTERFACE IQuestStateProvider]
    └── Private/
        ├── QuestSystemModule.h / .cpp               [работает]
        ├── QuestObject.cpp                          [работает; проверен автотестом]
        ├── QuestSubsystem.cpp                       [работает; весь API прогнан вживую]
        └── Tests/QuestCoreTest.cpp                  [ЗЕЛЁНЫЙ; флаг EditorContext|ProductFilter]

Source/QuestSystemDemo/                              [демо-проект]
├── QuestSystemDemo.Build.cs                         [Core/CoreUObject/Engine/InputCore/UMG/Slate/SlateCore/QuestSystem]
├── QuestSystemDemo.h / .cpp                         [модуль демо-проекта]
├── DebugQuestWidget.h / .cpp                        [работает; debug-меню UMG, проверено вживую]
└── DebugWidgetSpawner.h / .cpp                      [работает; обвязка: каталог/провайдер/виджет/клавиши/курсор]
```

УДАЛЕНО в финальную чистку: `QuestInteractActor.h/.cpp` (стенд) и `QuestDemoGameMode.h/.cpp` (хук) из плагина; строка `GlobalDefaultGameMode` из `Config/DefaultEngine.ini`. Их роль выполняет обвязка `DebugWidgetSpawner`.

Прогнано вживую в Play на пустой карте: data-driven резолв по soft-ref; `NotifyByTag`; многоэтапность + ветвление (`BranchQuest`); зависимости (`QuestA`→`QuestB`); save/load (слот + JSON); провайдеры/ретроактивность; API из Blueprints; debug-меню (список с курсором, контекстные действия, подменю выбора, blocked с причиной, награды выбранного квеста, времена save/load, скролл по обеим осям, мышь видна).

---

## 6. Открытые части / осталось до сдачи

- **Нормальные названия квестов** (`Title`/`Description`/имена целей в `DA_DemoQuest`, `DA_BranchQuest`, `DA_QuestA`, `DA_QuestB`) — вписать человекочитаемые в редакторе (быстро, для красивой сдачи).
- **UML PNG** — положить отрендеренные картинки в `Docs/uml/` (`QuestSystem_Classes.png`, `QuestSystem_Sequence_API.png`).
- **Упаковка проекта** для проверяющего — Файл → Упаковать проект → standalone-сборка (запускается без UE, включает debug-меню).
- Интерфейсы интеграции прочие (диалоги/AI) — по требованию (механизм готов: теги + `IQuestStateProvider` + события).

---

## 7. Окружение, сборка, верификация, железо

- UE 5.4 (`D:/PO/programms/UE_5.4`); VS 2022 Community. Проект `QuestSystemDemo`, C++, Blank, Desktop. Путь: `C:/Users/Shikhutdinov/Documents/Unreal Projects/QuestSystemDemo` (пробел + Documents — первый подозреваемый при странных ошибках).
- **Железо:** i3-8100, 16 GB RAM, GTX 1050 Ti 4 GB, Win10 22H2, D3D12.
- **Runtime-песочница = Play на ПУСТОЙ карте** (`Content/Maps/NewMap1`).
- **Сборка — ТОЧЕЧНО:** ПКМ по проекту → **Сборка**. НЕ Build Solution / НЕ Ctrl+Shift+B. КАТЕГОРИЧЕСКИ НЕ «Очистить»/«Пересобрать» (падение по памяти, C3859/C1076). Новые файлы / смена `Build.cs` / новый `UINTERFACE` → сначала ПКМ по `.uproject` → **Generate Visual Studio project files**. При падении PCH — `BuildConfiguration.xml` с `<MaxParallelism>1</MaxParallelism>` + pagefile >=24 ГБ.
- **Рассинхрон скобок (C1075)** — при частичной замене куска кода; лечится заменой функции целиком.
- **Маркеры журнала:** `[QuestPlay]`, `[QuestTag] matched=N`, `[QuestSave]`, `[QuestState]`, `[DebugUI] harness ready`. On-screen индикатора НЕТ — вместо него debug-меню. JSON лежит в `Saved/QuestSave.json`.
- **Debug-меню в PIE:** обвязка `DebugWidgetSpawner` на карте (`Catalog=DA_Catalog` в Details). Мышь видна, меню скроллится.
- **Краш прямого вызова интерфейса (правило 12):** правильно — `Execute_GetCountForTag(ProviderObj, Tag)`.
- **Игнор-шум:** `Session CrashGUID`; `LogLiveCoding`; варнинги PlasticSourceControl/VisionOS/`GetLocalFullPath`/`ScanPathsSynchronous`; `Контроль версий отключён`.

---

## 8. Этапы (из ТЗ п.7) и прогресс

1. Проектирование — **ЗАВЕРШЁН** (спека, UML).
2. Реализация ядра — **ЗАКРЫТ** (`UQuestObject` проверен автотестом; `UQuestSubsystem` прогнан).
3. Data-Driven — **ЗАКРЫТ** (резолв через каталог по soft-ref вживую).
4. Событийная система — **ЗАКРЫТ** (`NotifyByTag`, делегаты, политика «все активные по +1»).
5. Сохранение/загрузка — **ЗАКРЫТ** (слот + JSON, вживую).
6. Ветвление и зависимости — **ЗАКРЫТ** (`BranchQuest`, `QuestA`→`QuestB`, вживую).
7. UI и отладка — **ЗАКРЫТ**: debug-меню `UDebugQuestWidget` прогнано вживую. Готовый игровой UI не разрабатывается (ТЗ п.2.2).
- Интеграция с инвентарём / ретроактивность — **ЗАКРЫТО** (`IQuestStateProvider`).
- Финальная чистка (стенд + хук + ini) — **ВЫПОЛНЕНА**, сборка зелёная.

### Примеры DoD (ТЗ п.8 «минимум 3 примера») — СОБРАНЫ и ПРОГНАНЫ
- `DA_DemoQuest` — простой одноэтапный Kill.
- `DA_BranchQuest` — 4 этапа, типы Kill+Collect+Reach, ветвление через `ChooseBranch`.
- `DA_QuestA` + `DA_QuestB` — цепочка с зависимостью `RequiredQuests`.

### Состояние Definition of Done (ТЗ п.8) — ЗАКРЫТ ПОЛНОСТЬЮ
- Компиляция без ошибок/предупреждений (наш код) — ДА.
- Квест из 3+ этапов с разными типами задач — ДА (`BranchQuest`).
- Прогресс по событиям — ДА (`NotifyByTag`).
- Минимум 3 примера квестов — ДА.
- save/load — ДА (слот + JSON).

НЕ разрабатывается (ТЗ п.2.2): готовый игровой UI, процедурная генерация, сетевая репликация.

---

## 9. Минимальный словарь терминов UE

- `UObject` — базовый класс объектов. `AActor` — объект на уровне. `UGameInstanceSubsystem` — сервис на всю сессию; создаётся движком, НЕ через NewObject. `UDataAsset` — ассет с данными. `USaveGame` — базовый класс сохранений.
- `USTRUCT`/`UCLASS`/`UPROPERTY`/`UFUNCTION`/`GENERATED_BODY()` — макросы отражения Unreal.
- `UINTERFACE`/`IXxx` — интерфейс; методы с `UFUNCTION` вызывать ТОЛЬКО через `IXxx::Execute_Метод(Объект, args)` (правило 12).
- `TArray<T>` — массив. `TMap<K,V>` — словарь (требует `operator==`+`GetTypeHash` для K).
- `FName`/`FText`/`FString` — идентификатор/локализ.текст/строка.
- `TSoftObjectPtr<T>` — мягкая ссылка на ассет. `TWeakObjectPtr<T>` — слабая ссылка на `UObject`.
- `BlueprintCallable`/`BlueprintPure`/`BlueprintAssignable`/`BlueprintNativeEvent` — доступ из Blueprint. `AddDynamic` — подписка `UFUNCTION` на делегат.
- `FKey`/`EKeys` (модуль `InputCore`) — клавиша; `BindKey(Key, IE_Pressed, ...)`. Для голого `AActor` ввод через `EnableInput(PlayerController)`.
- `UUserWidget`/`UWidgetTree`/`UCanvasPanel`/`UScrollBox`/`UVerticalBox`/`USizeBox`/`UTextBlock` (UMG) — виджеты; `CreateWidget<T>(PC, Class)` + `AddToViewport()`. `bShowMouseCursor` + `FInputModeGameAndUI` — видимый курсор. `Orient_Horizontal` — горизонтальный ScrollBox.
- `FJsonObject`/`FJsonSerializer` (Json/JsonUtilities) — JSON; `FFileHelper::SaveStringToFile`/`LoadFileToString`; `FPaths::ProjectSavedDir()`.
- `SaveGameToSlot`/`LoadGameFromSlot` (`Kismet/GameplayStatics`) — сохранения UE.
- `UWidgetLayoutLibrary::GetViewportSize(this)` — размер viewport (`FVector2D`).
- `FDateTime::Now().ToString(TEXT("%H:%M:%S"))` — время для меток save/load.
- Plugin — подключаемый модуль (`*.uplugin`). Data Asset: «+ Добавить → Создать продвинутый ресурс → Прочее → Ресурс данных».
- Automation test — `IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "Path", Flags)`, запуск `Automation RunTests Path`.
- PIE — запуск игры в редакторе; Play запускает ТЕКУЩУЮ открытую карту.
- Провайдер состояния (наш термин) — реализация `IQuestStateProvider`; плагин при взятии квеста читает текущее состояние мира для ретроактивного прогресса; НЕ хранит данные внутри плагина.

---

## 10. Руководство по использованию системы

### 10.1 Интеграция плагина
Скопировать `Plugins/QuestSystem` в проект. В модуле, использующем систему, добавить зависимость `QuestSystem` в `.Build.cs`. Для debug-виджета (опционально) нужны `UMG`/`Slate`/`SlateCore` (только в демо-проекте, не в ядре).

### 10.2 Создание квеста в редакторе
1. В Каталоге ресурсов: «+» → **Создать продвинутый ресурс** → **Прочее** → **Ресурс данных** → класс `QuestDataAsset`, имя (например `DA_WolfHunt`).
2. Заполнить ассет:
   - `QuestID → Value` — уникальный ID (например `WolfHunt`);
   - `Title`, `Description` — название и описание;
   - `Stages` — этапы. Для каждого: `StageIndex` (0,1,2...), `StageDescription`, `Objectives` (цели), `Transitions` (переходы);
   - цель: `ObjectiveID`, `Type` (Kill/Collect/Interact/Reach/Custom), `TargetTag` (тег события, например `Wolf`), `TargetValue` (сколько нужно), `bIsOptional`;
   - переход: для обычного перехода — `bIsDefault`=да, `NextStageIndex`=следующий этап; для ветвления — несколько переходов с разными `ChoiceID` и `bIsDefault`=нет;
   - `Rewards` — награды: `Type` (XP/Item/UnlockQuest/Reputation), `RewardID`, `Amount`;
   - `RequiredQuests` — ID квестов, которые должны быть завершены (зависимости).
3. Сохранить (Ctrl+S).
4. Добавить в каталог: открыть `DA_Catalog`, в `Entries` добавить запись (`QuestID → Value` = ID квеста, `QuestData` = ссылка на ассет). Сохранить.

Пример «Охота на волков» (3 этапа с ветвлением): этап 0 — цель `KillWolves` (Kill, тег `Wolf`, 3 шт.), default-переход на этап 1; этап 1 (выбор) — целей нет, два перехода `ChoiceID=left`→этап 2 и `ChoiceID=right`→этап 3; этап 2 — `CollectPelt` (Collect, тег `Pelt`, 1 шт.), финал; этап 3 — `ReachCamp` (Reach, тег `Camp`, 1 шт.), финал.

### 10.3 Продвижение прогресса (из кода или Blueprint)
Получить менеджер: Blueprint — нода `Get Game Instance Subsystem` (класс `QuestSubsystem`); C++ — `GetGameInstance()->GetSubsystem<UQuestSubsystem>()`. Сообщить о событии: `NotifyByTag(Tag, Delta)`. Пример: убил волка → `NotifyByTag("Wolf", 1)` — все активные квесты с целью на тег `Wolf` получат прогресс.

### 10.4 Подписка на события (для игрового UI, ТЗ п.5.2)
Привязаться к делегатам менеджера (Blueprint — `Bind Event to OnQuestAccepted` и т.д.). Данные: `GetActiveQuests()` (список активных с целями и прогрессом). Уведомления: `OnQuestAccepted` (получение), `OnQuestCompleted` (выполнение), `OnQuestFailed` (провал), `OnObjectiveUpdated` (прогресс), `OnStageChanged` (смена этапа).

### 10.5 Сохранение и загрузка
`SaveQuests()` / `LoadQuests()` — слот UE5. `ExportQuestsToJsonFile(Path)` / `ImportQuestsFromJsonFile(Path)` — JSON (пустой Path → `Saved/QuestSave.json`).

### 10.6 Debug-меню (для тестирования)
Поставить на карту `DebugWidgetSpawner`, в Details выставить `Catalog=DA_Catalog`. Play. Клавиши: `1`/`2` или стрелки — выбор квеста; `E` — контекстное действие (взять / продвинуть / открыть выбор ветки); `4`/`5`/`6` — бросить / принудительно завершить / провалить выбранный; `Q` — назад из выбора; `C`/`V` — save/load (слот); `Z`/`X` — экспорт/импорт JSON. Панель показывает список квестов со статусами (`can take`/`ACTIVE`/`DONE`/`FAILED`/`blocked need:...`), цели с прогрессом, награды выбранного квеста, времена сохранений; скроллится по обеим осям, курсор мыши виден.