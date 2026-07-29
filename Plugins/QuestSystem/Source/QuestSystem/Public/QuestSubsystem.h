#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestSystem.h"
#include "QuestTypes.h"
#include "QuestDataAsset.h"
#include "QuestCatalog.h"
#include "QuestObject.h"
#include "QuestSubsystem.generated.h"

class UQuestSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestSimple, FQuestID, QuestID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnQuestStage, FQuestID, QuestID, int32, NewStageIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnQuestObjective, FQuestID, QuestID, FObjectiveID, ObjectiveID, int32, CurrentValue, int32, TargetValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestSaveLoad, int32, Count);

/** Представление одной цели для UI (read-only snapshot). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjectiveView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FObjectiveID ObjectiveID;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EQuestObjectiveType Type = EQuestObjectiveType::Kill;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 TargetValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 CurrentValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bIsOptional = false;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bCompleted = false;
};

/** Снимок активного квеста для UI (read-only snapshot). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FQuestID QuestID;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EQuestStatus Status = EQuestStatus::Active;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 CurrentStageIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText CurrentStageDescription;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	TArray<FQuestObjectiveView> Objectives;
};

/** Quest Manager в виде GameInstance-подсистемы (решение №2). */
UCLASS()
class QUESTSYSTEM_API UQuestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Ассет-реестр квестов. Лениво грузится при первом обращении (soft-ref, п.6.2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TSoftObjectPtr<UQuestCatalog> CatalogAsset;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestSimple OnQuestAccepted;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestSimple OnQuestAbandoned;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestSimple OnQuestCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestSimple OnQuestFailed;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestSimple OnQuestUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestStage OnStageChanged;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FOnQuestObjective OnObjectiveUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Quest")
	FOnQuestSaveLoad OnQuestsSaved;

	UPROPERTY(BlueprintAssignable, Category = "Quest")
	FOnQuestSaveLoad OnQuestsLoaded;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void AcceptQuest(FQuestID QuestID);
	/** Интеграционный/отладочный вход: принять квест по уже загруженному ассету,
	минуя каталог (нужно для демо и автотестов, где soft-ссылка на объект в памяти не резолвится). */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void AcceptQuestWithData(UQuestDataAsset* Data);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void AbandonQuest(FQuestID QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void UpdateProgress(FQuestID QuestID, FObjectiveID ObjectiveID, int32 Delta);
	/** Доставка прогресса по тегу (этап 4): мир шлёт только Tag, менеджер сам находит
	во всех активных квестах цели текущего этапа с таким TargetTag и прогрессит их. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void NotifyByTag(FName Tag, int32 Delta);

	virtual void CompleteQuest(FQuestID QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void FailQuest(FQuestID QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual void ChooseBranch(FQuestID QuestID, FName ChoiceID);

	// Не const: ленивая загрузка ассета из soft-ссылки — побочный эффект.
	UFUNCTION(BlueprintCallable, Category = "Quest")
	virtual bool CanAcceptQuest(FQuestID QuestID);

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestComplete(FQuestID QuestID) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestActive(FQuestID QuestID) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestState> GetActiveQuests() const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestID> GetCompletedQuestIDs() const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestID> GetFailedQuestIDs() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quest")
	void GiveRewards(const UQuestDataAsset* Data);
	virtual void GiveRewards_Implementation(const UQuestDataAsset* Data);

	UFUNCTION(BlueprintCallable, Category = "Quest|Save")
	bool SaveQuests(const FString& SlotName = TEXT("QuestSave"), int32 UserIndex = 0);

	UFUNCTION(BlueprintCallable, Category = "Quest|Save")
	bool LoadQuests(const FString& SlotName = TEXT("QuestSave"), int32 UserIndex = 0);

	// все ID квестов из каталога (для debug-панели)
	TArray<FQuestID> GetCatalogQuestIDs();

	// поддержка debug-меню
	void ProgressFirstObjective(FQuestID QuestID);
	TArray<FName> GetChoicesForQuest(FQuestID QuestID);

	TArray<FQuestID> GetMissingRequirements(FQuestID QuestID);
	TArray<FQuestReward> GetQuestRewards(FQuestID QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void SetStateProvider(UObject* Provider);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void SetCatalog(UQuestCatalog* InCatalog);

	UFUNCTION(BlueprintCallable, Category = "Quest|Save")
	bool ExportQuestsToJsonFile(const FString& Path = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Quest|Save")
	bool ImportQuestsFromJsonFile(const FString& Path = TEXT(""));

private:
	UQuestCatalog* EnsureCatalog();
	UQuestDataAsset* ResolveQuestData(FQuestID QuestID);
	void AdvanceOrComplete(UQuestObject* Quest);
	FQuestState BuildState(const UQuestObject* Quest) const;
	
	UQuestSaveGame* BuildSaveGame() const;
	void ApplySaveGame(const UQuestSaveGame* Save);

	void ApplyRetroactiveProgress(UQuestObject* Quest);

	UPROPERTY()
	TWeakObjectPtr<UObject> StateProvider;

	UPROPERTY()
	TMap<FQuestID, UQuestObject*> ActiveQuests;

	UPROPERTY()
	TArray<FQuestID> CompletedQuests;

	UPROPERTY()
	TArray<FQuestID> FailedQuests;

	UPROPERTY()
	UQuestCatalog* CachedCatalog = nullptr;
};