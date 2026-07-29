#include "QuestSubsystem.h"
#include "QuestSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "QuestStateProvider.h"

UQuestCatalog* UQuestSubsystem::EnsureCatalog()
{
	if (CachedCatalog)
	{
		return CachedCatalog;
	}
	CachedCatalog = CatalogAsset.LoadSynchronous();
	return CachedCatalog;
}

UQuestDataAsset* UQuestSubsystem::ResolveQuestData(FQuestID QuestID)
{
	UQuestCatalog* Catalog = EnsureCatalog();
	if (!Catalog)
	{
		return nullptr;
	}
	for (const FQuestCatalogEntry& Entry : Catalog->Entries)
	{
		if (Entry.QuestID == QuestID)
		{
			return Entry.QuestData.LoadSynchronous();
		}
	}
	return nullptr;
}

bool UQuestSubsystem::CanAcceptQuest(FQuestID QuestID)
{
	if (ActiveQuests.Contains(QuestID) || CompletedQuests.Contains(QuestID))
	{
		return false;
	}
	const UQuestDataAsset* Data = ResolveQuestData(QuestID);
	if (!Data)
	{
		return false;
	}
	for (const FQuestID& Required : Data->RequiredQuests)
	{
		if (!CompletedQuests.Contains(Required))
		{
			return false;
		}
	}
	return true;
}

void UQuestSubsystem::AcceptQuest(FQuestID QuestID)
{
	if (!CanAcceptQuest(QuestID))
	{
		return;
	}
	if (ActiveQuests.Contains(QuestID))
	{
		return;
	}
	UQuestDataAsset* Data = ResolveQuestData(QuestID);
	if (!Data)
	{
		return;
	}
	UQuestObject* Quest = NewObject<UQuestObject>(this);
	Quest->Initialize(Data);
	ActiveQuests.Add(QuestID, Quest);
	OnQuestAccepted.Broadcast(QuestID);
	ApplyRetroactiveProgress(Quest);
}

void UQuestSubsystem::AcceptQuestWithData(UQuestDataAsset* Data)
{
	if (!Data)
	{
		return;
	}
	const FQuestID ID = Data->QuestID;
	if (ActiveQuests.Contains(ID))
	{
		return;
	}
	UQuestObject* Quest = NewObject<UQuestObject>(this);
	Quest->Initialize(Data);
	ActiveQuests.Add(ID, Quest);
	OnQuestAccepted.Broadcast(ID);
	ApplyRetroactiveProgress(Quest);
}


void UQuestSubsystem::AbandonQuest(FQuestID QuestID)
{
	UQuestObject* const* Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found)
	{
		return;
	}
	UQuestObject* Quest = *Found;
	Quest->SetStatus(EQuestStatus::Abandoned);
	ActiveQuests.Remove(QuestID);
	OnQuestAbandoned.Broadcast(QuestID);
}

void UQuestSubsystem::UpdateProgress(FQuestID QuestID, FObjectiveID ObjectiveID, int32 Delta)
{
	UQuestObject* const* Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found)
	{
		return;
	}
	UQuestObject* Quest = *Found;
	if (!Quest->TryUpdateObjective(ObjectiveID, Delta))
	{
		return;
	}

	int32 TargetValue = 0;
	if (Quest->QuestData && Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
	{
		for (const FQuestObjective& Objective : Quest->QuestData->Stages[Quest->CurrentStageIndex].Objectives)
		{
			if (Objective.ObjectiveID == ObjectiveID)
			{
				TargetValue = Objective.TargetValue;
				break;
			}
		}
	}
	const int32 CurrentValue = Quest->ObjectiveProgress[ObjectiveID].CurrentValue;

	OnObjectiveUpdated.Broadcast(QuestID, ObjectiveID, CurrentValue, TargetValue);
	OnQuestUpdated.Broadcast(QuestID);

	if (Quest->AreCurrentStageRequiredObjectivesComplete())
	{
		AdvanceOrComplete(Quest);
	}
}

void UQuestSubsystem::NotifyByTag(FName Tag, int32 Delta)
{
	// Сначала собираем попадания в отдельный список: UpdateProgress может завершить квест
	// и удалить его из ActiveQuests, поэтому итерироваться по ActiveQuests и тут же менять её нельзя.
	TArray<TPair<FQuestID, FObjectiveID>> Hits;
	for (const TPair<FQuestID, UQuestObject*>& Pair : ActiveQuests)
	{
		const UQuestObject* Quest = Pair.Value;
		if (!Quest || !Quest->QuestData)
		{
			continue;
		}
		if (!Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
		{
			continue;
		}
		const FQuestStage& Stage = Quest->QuestData->Stages[Quest->CurrentStageIndex];
		for (const FQuestObjective& Obj : Stage.Objectives)
		{
			if (Obj.TargetTag == Tag)
			{
				Hits.Emplace(Pair.Key, Obj.ObjectiveID);
			}
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("[QuestTag] NotifyByTag: tag=%s matched=%d"), *Tag.ToString(), Hits.Num());

	for (const TPair<FQuestID, FObjectiveID>& Hit : Hits)
	{
		UpdateProgress(Hit.Key, Hit.Value, Delta);
	}
}

void UQuestSubsystem::AdvanceOrComplete(UQuestObject* Quest)
{
	if (!Quest || !Quest->QuestData)
	{
		return;
	}
	if (!Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
	{
		return;
	}
	const FQuestStage& Stage = Quest->QuestData->Stages[Quest->CurrentStageIndex];

	const FQuestStageTransition* DefaultTransition = nullptr;
	for (const FQuestStageTransition& Transition : Stage.Transitions)
	{
		if (Transition.bIsDefault)
		{
			DefaultTransition = &Transition;
			break;
		}
	}

	if (DefaultTransition)
	{
		const int32 Next = DefaultTransition->NextStageIndex;
		Quest->ActivateStage(Next);
		OnStageChanged.Broadcast(Quest->QuestID, Next);
	}
	else if (Stage.Transitions.Num() == 0)
	{
		CompleteQuest(Quest->QuestID);
	}
	// Иначе: этап-выбор без default — ждём ChooseBranch.
}

void UQuestSubsystem::ChooseBranch(FQuestID QuestID, FName ChoiceID)
{
	UQuestObject* const* Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found)
	{
		return;
	}
	UQuestObject* Quest = *Found;
	if (!Quest->QuestData || !Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
	{
		return;
	}
	const FQuestStage& Stage = Quest->QuestData->Stages[Quest->CurrentStageIndex];
	for (const FQuestStageTransition& Transition : Stage.Transitions)
	{
		if (Transition.ChoiceID == ChoiceID)
		{
			Quest->ActivateStage(Transition.NextStageIndex);
			OnStageChanged.Broadcast(QuestID, Transition.NextStageIndex);
			return;
		}
	}
	// Неверный выбор для этого этапа — игнор.
}

void UQuestSubsystem::CompleteQuest(FQuestID QuestID)
{
	UQuestObject* const* Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found)
	{
		return;
	}
	UQuestObject* Quest = *Found;
	Quest->SetStatus(EQuestStatus::Completed);
	ActiveQuests.Remove(QuestID);
	if (!CompletedQuests.Contains(QuestID))
	{
		CompletedQuests.Add(QuestID);
	}
	GiveRewards(Quest->QuestData);
	OnQuestCompleted.Broadcast(QuestID);
}

void UQuestSubsystem::FailQuest(FQuestID QuestID)
{
	UQuestObject* const* Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found)
	{
		return;
	}
	UQuestObject* Quest = *Found;
	Quest->SetStatus(EQuestStatus::Failed);
	ActiveQuests.Remove(QuestID);
	if (!FailedQuests.Contains(QuestID))
	{
		FailedQuests.Add(QuestID);
	}
	OnQuestFailed.Broadcast(QuestID);
}

bool UQuestSubsystem::IsQuestComplete(FQuestID QuestID) const
{
	return CompletedQuests.Contains(QuestID);
}

bool UQuestSubsystem::IsQuestActive(FQuestID QuestID) const
{
	return ActiveQuests.Contains(QuestID);
}

TArray<FQuestID> UQuestSubsystem::GetCompletedQuestIDs() const
{
	return CompletedQuests;
}

TArray<FQuestID> UQuestSubsystem::GetFailedQuestIDs() const
{
	return FailedQuests;
}

TArray<FQuestState> UQuestSubsystem::GetActiveQuests() const
{
	TArray<FQuestState> Result;
	for (const TPair<FQuestID, UQuestObject*>& Pair : ActiveQuests)
	{
		if (Pair.Value)
		{
			Result.Add(BuildState(Pair.Value));
		}
	}
	return Result;
}

FQuestState UQuestSubsystem::BuildState(const UQuestObject* Quest) const
{
	FQuestState State;
	if (!Quest)
	{
		return State;
	}
	State.QuestID = Quest->QuestID;
	State.Status = Quest->Status;
	State.CurrentStageIndex = Quest->CurrentStageIndex;

	if (Quest->QuestData)
	{
		State.Title = Quest->QuestData->Title;
		State.Description = Quest->QuestData->Description;
		if (Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
		{
			const FQuestStage& Stage = Quest->QuestData->Stages[Quest->CurrentStageIndex];
			State.CurrentStageDescription = Stage.StageDescription;
			for (const FQuestObjective& Objective : Stage.Objectives)
			{
				FQuestObjectiveView View;
				View.ObjectiveID = Objective.ObjectiveID;
				View.Type = Objective.Type;
				View.TargetValue = Objective.TargetValue;
				View.bIsOptional = Objective.bIsOptional;
				if (const FQuestObjectiveState* Prog = Quest->ObjectiveProgress.Find(Objective.ObjectiveID))
				{
					View.CurrentValue = Prog->CurrentValue;
				}
				View.bCompleted = View.CurrentValue >= View.TargetValue;
				State.Objectives.Add(View);
			}
		}
	}
	return State;
}

void UQuestSubsystem::GiveRewards_Implementation(const UQuestDataAsset* Data)
{
	// Базовая реализация: только лог. Реальную выдачу в инвентарь/опыт/репутацию
	// переопределяют в Blueprint или в наследнике (слабая связность, п.3/п.9).
	if (!Data)
	{
		return;
	}
	for (const FQuestReward& Reward : Data->Rewards)
	{
		UE_LOG(LogTemp, Log, TEXT("QuestSystem: reward type=%d id=%s amount=%d for quest=%s"),
			static_cast<int32>(Reward.Type), *Reward.RewardID.ToString(), Reward.Amount, *Data->QuestID.Value.ToString());
	}
}

UQuestSaveGame* UQuestSubsystem::BuildSaveGame() const
{
	UQuestSaveGame* Save = NewObject<UQuestSaveGame>();
	for (const TPair<FQuestID, UQuestObject*>& Pair : ActiveQuests)
	{
		const UQuestObject* Q = Pair.Value;
		if (!Q)
		{
			continue;
		}
		FQuestSaveData Data;
		Data.QuestID = Q->QuestID.Value;
		Data.Status = static_cast<uint8>(Q->Status);
		Data.CurrentStageIndex = Q->CurrentStageIndex;
		for (const TPair<FObjectiveID, FQuestObjectiveState>& P : Q->ObjectiveProgress)
		{
			FQuestObjectiveSaveData OD;
			OD.ObjectiveID = P.Key.Value;
			OD.CurrentValue = P.Value.CurrentValue;
			Data.Objectives.Add(OD);
		}
		Save->ActiveQuests.Add(Data);
	}
	for (const FQuestID& ID : CompletedQuests)
	{
		Save->CompletedQuests.Add(ID.Value);
	}
	for (const FQuestID& ID : FailedQuests)
	{
		Save->FailedQuests.Add(ID.Value);
	}
	return Save;
}

void UQuestSubsystem::ApplySaveGame(const UQuestSaveGame* Save)
{
	if (!Save)
	{
		return;
	}
	ActiveQuests.Empty();
	CompletedQuests.Empty();
	FailedQuests.Empty();
	for (const FQuestSaveData& Data : Save->ActiveQuests)
	{
		const FQuestID QID(Data.QuestID);
		UQuestDataAsset* D = ResolveQuestData(QID);
		if (!D)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QuestSave] пропуск активного квеста %s: ассет не найден в каталоге"), *Data.QuestID.ToString());
			continue;
		}
		UQuestObject* Q = NewObject<UQuestObject>(this);
		Q->QuestID = QID;
		Q->QuestData = D;
		Q->Status = static_cast<EQuestStatus>(Data.Status);
		Q->CurrentStageIndex = Data.CurrentStageIndex;
		for (const FQuestObjectiveSaveData& OD : Data.Objectives)
		{
			FQuestObjectiveState St;
			St.ObjectiveID = FObjectiveID(OD.ObjectiveID);
			St.CurrentValue = OD.CurrentValue;
			Q->ObjectiveProgress.Add(St.ObjectiveID, St);
		}
		ActiveQuests.Add(QID, Q);
	}
	for (const FName& N : Save->CompletedQuests)
	{
		CompletedQuests.Add(FQuestID(N));
	}
	for (const FName& N : Save->FailedQuests)
	{
		FailedQuests.Add(FQuestID(N));
	}
}

bool UQuestSubsystem::SaveQuests(const FString& SlotName, int32 UserIndex)
{
	UQuestSaveGame* Save = BuildSaveGame();
	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, SlotName, UserIndex);
	if (bOk)
	{
		OnQuestsSaved.Broadcast(ActiveQuests.Num());
	}
	UE_LOG(LogTemp, Warning, TEXT("[QuestSave] SaveGameToSlot slot=%s ok=%s (active=%d completed=%d failed=%d)"),
		*SlotName, bOk ? TEXT("да") : TEXT("нет"), Save->ActiveQuests.Num(), Save->CompletedQuests.Num(), Save->FailedQuests.Num());
	return bOk;
}

bool UQuestSubsystem::LoadQuests(const FString& SlotName, int32 UserIndex)
{
	USaveGame* Loaded = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);
	UQuestSaveGame* Save = Cast<UQuestSaveGame>(Loaded);
	if (!Save)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QuestSave] LoadGameFromSlot slot=%s: слот пуст или не читается"), *SlotName);
		return false;
	}
	ApplySaveGame(Save);
	OnQuestsLoaded.Broadcast(ActiveQuests.Num());
	UE_LOG(LogTemp, Warning, TEXT("[QuestSave] загружено: active=%d completed=%d failed=%d"),
		ActiveQuests.Num(), CompletedQuests.Num(), FailedQuests.Num());
	return true;
}

TArray<FQuestID> UQuestSubsystem::GetCatalogQuestIDs()
{
	TArray<FQuestID> Out;
	UQuestCatalog* Cat = EnsureCatalog();
	if (!Cat)
	{
		return Out;
	}
	for (const FQuestCatalogEntry& E : Cat->Entries)
	{
		Out.Add(E.QuestID);
	}
	return Out;
}

void UQuestSubsystem::ProgressFirstObjective(FQuestID QuestID)
{
	UQuestObject** Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found) { return; }
	UQuestObject* Q = *Found;
	if (!Q->QuestData) { return; }
	if (!Q->QuestData->Stages.IsValidIndex(Q->CurrentStageIndex)) { return; }
	const FQuestStage& Stage = Q->QuestData->Stages[Q->CurrentStageIndex];
	for (const FQuestObjective& Obj : Stage.Objectives)
	{
		if (!Q->IsObjectiveComplete(Obj.ObjectiveID))
		{
			NotifyByTag(Obj.TargetTag, 1);
			return;
		}
	}
}

TArray<FName> UQuestSubsystem::GetChoicesForQuest(FQuestID QuestID)
{
	TArray<FName> Out;
	UQuestObject** Found = ActiveQuests.Find(QuestID);
	if (!Found || !*Found) { return Out; }
	UQuestObject* Q = *Found;
	if (!Q->QuestData) { return Out; }
	if (!Q->QuestData->Stages.IsValidIndex(Q->CurrentStageIndex)) { return Out; }
	if (!Q->AreCurrentStageRequiredObjectivesComplete()) { return Out; }
	const FQuestStage& Stage = Q->QuestData->Stages[Q->CurrentStageIndex];
	for (const FQuestStageTransition& T : Stage.Transitions)
	{
		if (!T.bIsDefault) { Out.Add(T.ChoiceID); }
	}
	return Out;
}

bool UQuestSubsystem::ExportQuestsToJsonFile(const FString& Path)
{
	const FString RealPath = Path.IsEmpty() ? FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuestSave.json")) : Path;
	const UQuestSaveGame* Save = BuildSaveGame();

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();

	TArray<TSharedPtr<FJsonValue>> ActiveArr;
	for (const FQuestSaveData& Data : Save->ActiveQuests)
	{
		TSharedRef<FJsonObject> QObj = MakeShared<FJsonObject>();
		QObj->SetStringField(TEXT("QuestID"), Data.QuestID.ToString());
		QObj->SetNumberField(TEXT("Status"), Data.Status);
		QObj->SetNumberField(TEXT("CurrentStageIndex"), Data.CurrentStageIndex);
		TArray<TSharedPtr<FJsonValue>> ObjArr;
		for (const FQuestObjectiveSaveData& OD : Data.Objectives)
		{
			TSharedRef<FJsonObject> OObj = MakeShared<FJsonObject>();
			OObj->SetStringField(TEXT("ObjectiveID"), OD.ObjectiveID.ToString());
			OObj->SetNumberField(TEXT("CurrentValue"), OD.CurrentValue);
			ObjArr.Add(MakeShared<FJsonValueObject>(OObj));
		}
		QObj->SetArrayField(TEXT("Objectives"), ObjArr);
		ActiveArr.Add(MakeShared<FJsonValueObject>(QObj));
	}
	Root->SetArrayField(TEXT("ActiveQuests"), ActiveArr);

	TArray<TSharedPtr<FJsonValue>> CompArr;
	for (const FName& N : Save->CompletedQuests)
	{
		CompArr.Add(MakeShared<FJsonValueString>(N.ToString()));
	}
	Root->SetArrayField(TEXT("CompletedQuests"), CompArr);

	TArray<TSharedPtr<FJsonValue>> FailArr;
	for (const FName& N : Save->FailedQuests)
	{
		FailArr.Add(MakeShared<FJsonValueString>(N.ToString()));
	}
	Root->SetArrayField(TEXT("FailedQuests"), FailArr);

	FString JsonString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
	FJsonSerializer::Serialize(Root, Writer);

	const bool bOk = FFileHelper::SaveStringToFile(JsonString, *RealPath);
	UE_LOG(LogTemp, Warning, TEXT("[QuestSave] JSON exported ok=%s path=%s"), bOk ? TEXT("да") : TEXT("нет"), *RealPath);
	return bOk;
}

bool UQuestSubsystem::ImportQuestsFromJsonFile(const FString& Path)
{
	const FString RealPath = Path.IsEmpty() ? FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("QuestSave.json")) : Path;
	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *RealPath))
	{
		UE_LOG(LogTemp, Warning, TEXT("[QuestSave] JSON import: не удалось прочитать файл %s"), *RealPath);
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[QuestSave] JSON import: невалидный JSON в %s"), *RealPath);
		return false;
	}

	UQuestSaveGame* Save = NewObject<UQuestSaveGame>();

	const TArray<TSharedPtr<FJsonValue>>* ActiveArr = nullptr;
	if (Root->TryGetArrayField(TEXT("ActiveQuests"), ActiveArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *ActiveArr)
		{
			const TSharedPtr<FJsonObject>* QObj = nullptr;
			if (!V.IsValid() || !V->TryGetObject(QObj) || !QObj)
			{
				continue;
			}
			FQuestSaveData Data;
			Data.QuestID = FName((*QObj)->GetStringField(TEXT("QuestID")));
			Data.Status = static_cast<uint8>((*QObj)->GetIntegerField(TEXT("Status")));
			Data.CurrentStageIndex = (*QObj)->GetIntegerField(TEXT("CurrentStageIndex"));
			const TArray<TSharedPtr<FJsonValue>>* ObjArr = nullptr;
			if ((*QObj)->TryGetArrayField(TEXT("Objectives"), ObjArr))
			{
				for (const TSharedPtr<FJsonValue>& OV : *ObjArr)
				{
					const TSharedPtr<FJsonObject>* OObj = nullptr;
					if (!OV.IsValid() || !OV->TryGetObject(OObj) || !OObj)
					{
						continue;
					}
					FQuestObjectiveSaveData OD;
					OD.ObjectiveID = FName((*OObj)->GetStringField(TEXT("ObjectiveID")));
					OD.CurrentValue = (*OObj)->GetIntegerField(TEXT("CurrentValue"));
					Data.Objectives.Add(OD);
				}
			}
			Save->ActiveQuests.Add(Data);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* CompArr = nullptr;
	if (Root->TryGetArrayField(TEXT("CompletedQuests"), CompArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *CompArr)
		{
			Save->CompletedQuests.Add(FName(V->AsString()));
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* FailArr = nullptr;
	if (Root->TryGetArrayField(TEXT("FailedQuests"), FailArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *FailArr)
		{
			Save->FailedQuests.Add(FName(V->AsString()));
		}
	}

	ApplySaveGame(Save);
	UE_LOG(LogTemp, Warning, TEXT("[QuestSave] JSON imported path=%s active=%d completed=%d failed=%d"),
		*RealPath, ActiveQuests.Num(), CompletedQuests.Num(), FailedQuests.Num());
	return true;
}

void UQuestSubsystem::SetStateProvider(UObject* Provider)
{
	StateProvider = Provider;
	UE_LOG(LogTemp, Warning, TEXT("[QuestState] провайдер состояния %s"), Provider ? TEXT("установлен") : TEXT("сброшен"));
}

void UQuestSubsystem::ApplyRetroactiveProgress(UQuestObject* Quest)
{
	if (!Quest || !Quest->QuestData)
	{
		return;
	}
	UObject* ProviderObj = StateProvider.Get();
	if (!ProviderObj)
	{
		return;
	}
	IQuestStateProvider* Provider = Cast<IQuestStateProvider>(ProviderObj);
	if (!Provider)
	{
		return;
	}
	if (!Quest->QuestData->Stages.IsValidIndex(Quest->CurrentStageIndex))
	{
		return;
	}
	// Только цели текущего (нулевого при взятии) этапа — прогресс будущих этапов подтягивать нельзя.
	const FQuestStage& Stage = Quest->QuestData->Stages[Quest->CurrentStageIndex];
	for (const FQuestObjective& ObjDef : Stage.Objectives)
	{
		const int32 Count = IQuestStateProvider::Execute_GetCountForTag(ProviderObj, ObjDef.TargetTag);
		if (Count <= 0)
		{
			continue;
		}
		const int32 Delta = FMath::Min(Count, ObjDef.TargetValue); // без переполнения сверх цели
		UpdateProgress(Quest->QuestID, ObjDef.ObjectiveID, Delta); // сам бродкастит OnObjective / при закрытии — OnCompleted
	}
}

void UQuestSubsystem::SetCatalog(UQuestCatalog* InCatalog)
{
	CatalogAsset = InCatalog;
}

TArray<FQuestID> UQuestSubsystem::GetMissingRequirements(FQuestID QuestID)
{
	TArray<FQuestID> Out;
	UQuestDataAsset* Data = ResolveQuestData(QuestID);
	if (!Data) { return Out; }
	for (const FQuestID& Req : Data->RequiredQuests)
	{
		if (!IsQuestComplete(Req)) { Out.Add(Req); }
	}
	return Out;
}

TArray<FQuestReward> UQuestSubsystem::GetQuestRewards(FQuestID QuestID)
{
	TArray<FQuestReward> Out;
	UQuestDataAsset* Data = ResolveQuestData(QuestID);
	if (Data) { Out = Data->Rewards; }
	return Out;
}