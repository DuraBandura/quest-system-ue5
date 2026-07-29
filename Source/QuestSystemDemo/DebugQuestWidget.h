#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QuestTypes.h"
#include "DebugQuestWidget.generated.h"

class UQuestSubsystem;
class UTextBlock;
class UScrollBox;
class UVerticalBox;
class USizeBox;
class UCanvasPanelSlot;

UCLASS(BlueprintType)
class UDebugQuestWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	void MoveCursor(int32 Dir);
	void Activate();
	void GoBack();
	void AbandonSelected();
	void CompleteSelected();
	void FailSelected();
	void DoSave();
	void DoLoad();
	void DoExport(const FString& Path);
	void DoImport(const FString& Path);

	UFUNCTION() void OnSimple(FQuestID ID);
	UFUNCTION() void OnObjective(FQuestID ID, FObjectiveID ObjID, int32 C, int32 T);
	UFUNCTION() void OnStage(FQuestID ID, int32 Idx);
	UFUNCTION() void OnSaved(int32 Count);
	UFUNCTION() void OnLoaded(int32 Count);

private:
	void RefreshList();
	UTextBlock* MakeRow(const FString& Text, const FLinearColor& Color);
	FString StatusFor(FQuestID QID);
	FString FirstIncompleteObjectiveName(FQuestID QID);

	UPROPERTY() USizeBox* SizeBox = nullptr;
	UPROPERTY() UScrollBox* Scroll = nullptr;
	UPROPERTY() UScrollBox* ScrollH = nullptr;
	UPROPERTY() UCanvasPanelSlot* CanvasSlot = nullptr;
	UPROPERTY() UVerticalBox* ContentBox = nullptr;

	TArray<FQuestID> QuestList;
	int32 SelectedIndex = 0;
	bool bInChoiceMode = false;
	FQuestID ChoiceQuestID;
	TArray<FName> CurrentChoices;
	int32 SelectedChoiceIndex = 0;

	FString LastSlotSaveTime;
	FString LastSlotLoadTime;
	FString LastExportTime;
	FString LastImportTime;

	TWeakObjectPtr<UQuestSubsystem> Sub;

	void ApplySize();
	FTimerHandle SizeTimerHandle;
};