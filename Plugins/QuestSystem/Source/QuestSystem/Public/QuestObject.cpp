#include "QuestObject.h"
#include "Math/UnrealMathUtility.h"

void UQuestObject::Initialize(UQuestDataAsset* InData)
{
	if (!InData)
	{
		return;
	}

	QuestData = InData;
	QuestID = InData->QuestID;
	Status = EQuestStatus::Active;
	ObjectiveProgress.Reset();
	ActivateStage(0);
}

bool UQuestObject::TryUpdateObjective(const FObjectiveID& ObjectiveID, int32 Delta)
{
	if (Status != EQuestStatus::Active || !QuestData)
	{
		return false;
	}
	if (!QuestData->Stages.IsValidIndex(CurrentStageIndex))
	{
		return false;
	}

	// Цель должна принадлежать активному набору текущего этапа.
	const FQuestObjective* Def = FindObjectiveDefInStage(QuestData->Stages[CurrentStageIndex], ObjectiveID);
	if (!Def)
	{
		return false;
	}

	FQuestObjectiveState* State = ObjectiveProgress.Find(ObjectiveID);
	if (!State)
	{
		return false;
	}
	if (State->CurrentValue >= Def->TargetValue)
	{
		return false; // уже завершена
	}

	const int32 OldValue = State->CurrentValue;
	State->CurrentValue = FMath::Max(0, OldValue + Delta); // кламп вниз до 0
	return State->CurrentValue != OldValue;
}

bool UQuestObject::IsObjectiveComplete(const FObjectiveID& ObjectiveID) const
{
	const FQuestObjectiveState* State = ObjectiveProgress.Find(ObjectiveID);
	if (!State)
	{
		return false;
	}
	const FQuestObjective* Def = FindObjectiveDefAnywhere(ObjectiveID);
	if (!Def)
	{
		return false;
	}
	return State->CurrentValue >= Def->TargetValue;
}

bool UQuestObject::AreCurrentStageRequiredObjectivesComplete() const
{
	if (!QuestData || !QuestData->Stages.IsValidIndex(CurrentStageIndex))
	{
		return false;
	}

	const FQuestStage& Stage = QuestData->Stages[CurrentStageIndex];
	for (const FQuestObjective& Objective : Stage.Objectives)
	{
		// Необязательные цели переход на следующий этап не блокируют.
		if (!Objective.bIsOptional && !IsObjectiveComplete(Objective.ObjectiveID))
		{
			return false;
		}
	}
	return true;
}

void UQuestObject::ActivateStage(int32 StageIndex)
{
	if (!QuestData || !QuestData->Stages.IsValidIndex(StageIndex))
	{
		return;
	}

	CurrentStageIndex = StageIndex;
	const FQuestStage& Stage = QuestData->Stages[StageIndex];
	for (const FQuestObjective& Objective : Stage.Objectives)
	{
		// Досеваем только цели входящего этапа, которых ещё нет в прогрессе.
		if (!ObjectiveProgress.Contains(Objective.ObjectiveID))
		{
			FQuestObjectiveState NewState;
			NewState.ObjectiveID = Objective.ObjectiveID;
			NewState.CurrentValue = 0;
			ObjectiveProgress.Add(Objective.ObjectiveID, NewState);
		}
	}
}

void UQuestObject::SetStatus(EQuestStatus NewStatus)
{
	Status = NewStatus;
}

const FQuestObjective* UQuestObject::FindObjectiveDefInStage(const FQuestStage& Stage, const FObjectiveID& ObjectiveID) const
{
	for (const FQuestObjective& Objective : Stage.Objectives)
	{
		if (Objective.ObjectiveID == ObjectiveID)
		{
			return &Objective;
		}
	}
	return nullptr;
}

const FQuestObjective* UQuestObject::FindObjectiveDefAnywhere(const FObjectiveID& ObjectiveID) const
{
	if (!QuestData)
	{
		return nullptr;
	}
	for (const FQuestStage& Stage : QuestData->Stages)
	{
		if (const FQuestObjective* Found = FindObjectiveDefInStage(Stage, ObjectiveID))
		{
			return Found;
		}
	}
	return nullptr;
}