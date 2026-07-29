#pragma once

#include "QuestSystem.h"
#include "CoreMinimal.h"
#include "QuestTypes.generated.h"

/** Идентификатор квеста — обёртка над FName для типобезопасности. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestID
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName Value;

	FQuestID() = default;
	explicit FQuestID(FName InValue) : Value(InValue) {}

	bool IsValid() const { return !Value.IsNone(); }
};

inline bool operator==(const FQuestID& A, const FQuestID& B) { return A.Value == B.Value; }
inline uint32 GetTypeHash(const FQuestID& ID) { return GetTypeHash(ID.Value); }

/** Идентификатор цели квеста. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FObjectiveID
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName Value;

	FObjectiveID() = default;
	explicit FObjectiveID(FName InValue) : Value(InValue) {}

	bool IsValid() const { return !Value.IsNone(); }
};

inline bool operator==(const FObjectiveID& A, const FObjectiveID& B) { return A.Value == B.Value; }
inline uint32 GetTypeHash(const FObjectiveID& ID) { return GetTypeHash(ID.Value); }

/** Типы задач (ТЗ п.3.3). */
UENUM(BlueprintType)
enum class EQuestObjectiveType : uint8
{
	Kill,
	Collect,
	Interact,
	Reach,
	Custom
};

/** Типы наград (ТЗ п.4.3). */
UENUM(BlueprintType)
enum class EQuestRewardType : uint8
{
	XP,
	Item,
	UnlockQuest,
	Reputation
};

/** Определение одной задачи — статика (ТЗ п.3.3). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FObjectiveID ObjectiveID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EQuestObjectiveType Type = EQuestObjectiveType::Kill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName TargetTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 TargetValue = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bIsOptional = false;
};

/** Переход между этапами — ветвление (ТЗ п.4.2.1). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestStageTransition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ChoiceID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bIsDefault = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 NextStageIndex = 0;
};

/** Этап квеста (ТЗ п.3.4). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 StageIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText StageDescription;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestObjective> Objectives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestStageTransition> Transitions;
};

/** Награда за квест (ТЗ п.4.3). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EQuestRewardType Type = EQuestRewardType::XP;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName RewardID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 Amount = 1;
};