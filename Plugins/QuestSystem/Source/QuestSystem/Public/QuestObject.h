#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "QuestSystem.h"
#include "QuestTypes.h"
#include "QuestDataAsset.h"
#include "QuestObject.generated.h"

/** Статус активного квеста. */
UENUM(BlueprintType)
enum class EQuestStatus : uint8
{
	Active,
	Completed,
	Failed,
	Abandoned
};

/** Рантайм-прогресс одной цели (только динамика, см. решение №4). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjectiveState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FObjectiveID ObjectiveID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 CurrentValue = 0;
};

/** Живой экземпляр квеста у игрока (создаётся менеджером через NewObject). */
UCLASS(BlueprintType)
class QUESTSYSTEM_API UQuestObject : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FQuestID QuestID;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	UQuestDataAsset* QuestData = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EQuestStatus Status = EQuestStatus::Active;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 CurrentStageIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	TMap<FObjectiveID, FQuestObjectiveState> ObjectiveProgress;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void Initialize(UQuestDataAsset* InData);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual bool TryUpdateObjective(const FObjectiveID& ObjectiveID, int32 Delta);

	UFUNCTION(BlueprintPure, Category = "Quest")
	virtual bool IsObjectiveComplete(const FObjectiveID& ObjectiveID) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	virtual bool AreCurrentStageRequiredObjectivesComplete() const;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void ActivateStage(int32 StageIndex);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void SetStatus(EQuestStatus NewStatus);

private:
	const FQuestObjective* FindObjectiveDefInStage(const FQuestStage& Stage, const FObjectiveID& ObjectiveID) const;
	const FQuestObjective* FindObjectiveDefAnywhere(const FObjectiveID& ObjectiveID) const;
};