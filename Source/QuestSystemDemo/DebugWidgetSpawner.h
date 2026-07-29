#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuestTypes.h"
#include "QuestStateProvider.h"
#include "DebugWidgetSpawner.generated.h"

class UQuestSubsystem;
class UQuestCatalog;
class UDebugQuestWidget;

UCLASS()
class ADebugWidgetSpawner : public AActor, public IQuestStateProvider
{
	GENERATED_BODY()

public:
	ADebugWidgetSpawner();

	UPROPERTY(EditAnywhere, Category = "Quest")
	UQuestCatalog* Catalog = nullptr;

	UPROPERTY(EditAnywhere, Category = "Quest")
	TMap<FName, int32> ProvidedCounts;

	UPROPERTY(EditAnywhere, Category = "Quest")
	FString JsonPath;

	virtual void BeginPlay() override;

	UFUNCTION() void OnUp();
	UFUNCTION() void OnDown();
	UFUNCTION() void OnAction();
	UFUNCTION() void OnBack();
	UFUNCTION() void OnAbandon();
	UFUNCTION() void OnComplete();
	UFUNCTION() void OnFail();
	UFUNCTION() void OnSave();
	UFUNCTION() void OnLoad();
	UFUNCTION() void OnExport();
	UFUNCTION() void OnImport();

	virtual int32 GetCountForTag_Implementation(FName Tag) const override;

private:
	UPROPERTY()
	UQuestSubsystem* Sub = nullptr;

	UPROPERTY()
	UDebugQuestWidget* Widget = nullptr;
};