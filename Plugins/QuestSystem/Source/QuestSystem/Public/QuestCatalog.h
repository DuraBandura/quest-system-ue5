#pragma once

#include "QuestSystem.h"
#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "Engine/DataAsset.h"
#include "QuestDataAsset.h"
#include "QuestCatalog.generated.h"

/** Запись реестра: ID квеста -> soft-ссылка на его данные (ТЗ п.6.2). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestCatalogEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FQuestID QuestID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TSoftObjectPtr<UQuestDataAsset> QuestData;
};

/** Реестр квестов (проектное решение №3). */
UCLASS(BlueprintType)
class QUESTSYSTEM_API UQuestCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestCatalogEntry> Entries;
};