#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "QuestSaveGame.generated.h"

USTRUCT()
struct FQuestObjectiveSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FName ObjectiveID;

	UPROPERTY()
	int32 CurrentValue = 0;
};

USTRUCT()
struct FQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FName QuestID;

	UPROPERTY()
	uint8 Status = 0;

	UPROPERTY()
	int32 CurrentStageIndex = 0;

	UPROPERTY()
	TArray<FQuestObjectiveSaveData> Objectives;
};

UCLASS()
class QUESTSYSTEM_API UQuestSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FQuestSaveData> ActiveQuests;

	UPROPERTY()
	TArray<FName> CompletedQuests;

	UPROPERTY()
	TArray<FName> FailedQuests;
};