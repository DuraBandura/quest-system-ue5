#include "DebugQuestWidget.h"
#include "QuestSubsystem.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Components/TextBlock.h"
#include "Components/SlateWrapperTypes.h"
#include "QuestDataAsset.h"
#include "TimerManager.h"

static FString DebugNowStr()
{
	return FDateTime::Now().ToString(TEXT("%H:%M:%S"));
}

static FString RewardToString(const FQuestReward& R)
{
	FString TypeName;
	switch (R.Type)
	{
	case EQuestRewardType::XP: TypeName = TEXT("XP"); break;
	case EQuestRewardType::Item: TypeName = TEXT("Item"); break;
	case EQuestRewardType::UnlockQuest: TypeName = TEXT("UnlockQuest"); break;
	case EQuestRewardType::Reputation: TypeName = TEXT("Reputation"); break;
	default: TypeName = TEXT("?"); break;
	}
	FString Line = TypeName;
	if (R.RewardID != NAME_None) { Line += TEXT(" ") + R.RewardID.ToString(); }
	if (R.Amount != 0) { Line += TEXT(" x") + FString::FromInt(R.Amount); }
	return Line;
}

void UDebugQuestWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RootCanvas;

	Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	CanvasSlot = RootCanvas->AddChildToCanvas(Scroll);
	CanvasSlot->SetAnchors(FAnchors(0.5f, 0.f));
	CanvasSlot->SetAlignment(FVector2D(0.5f, 0.f));
	CanvasSlot->SetPosition(FVector2D(0.f, 20.f));

	ScrollH = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ScrollH->SetOrientation(Orient_Horizontal);
	Scroll->AddChild(ScrollH);

	ContentBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ScrollH->AddChild(ContentBox);

	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (GI) { Sub = GI->GetSubsystem<UQuestSubsystem>(); }
	if (Sub.IsValid())
	{
		Sub->OnQuestAccepted.AddDynamic(this, &UDebugQuestWidget::OnSimple);
		Sub->OnQuestAbandoned.AddDynamic(this, &UDebugQuestWidget::OnSimple);
		Sub->OnQuestCompleted.AddDynamic(this, &UDebugQuestWidget::OnSimple);
		Sub->OnQuestFailed.AddDynamic(this, &UDebugQuestWidget::OnSimple);
		Sub->OnObjectiveUpdated.AddDynamic(this, &UDebugQuestWidget::OnObjective);
		Sub->OnStageChanged.AddDynamic(this, &UDebugQuestWidget::OnStage);
		Sub->OnQuestsSaved.AddDynamic(this, &UDebugQuestWidget::OnSaved);
		Sub->OnQuestsLoaded.AddDynamic(this, &UDebugQuestWidget::OnLoaded);
	}
	RefreshList();
}

void UDebugQuestWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ApplySize();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SizeTimerHandle, this, &UDebugQuestWidget::ApplySize, 0.5f, false);
	}
}

void UDebugQuestWidget::ApplySize()
{
	if (!CanvasSlot) { return; }
	FVector2D VP = UWidgetLayoutLibrary::GetViewportSize(this);
	if (VP.X < 100.f || VP.Y < 100.f) { VP = FVector2D(1280.f, 720.f); }
	float W = FMath::Min(1000.f, VP.X - 80.f);
	float H = VP.Y - 80.f;
	if (W < 300.f) { W = 300.f; }
	if (H < 200.f) { H = 200.f; }
	CanvasSlot->SetSize(FVector2D(W, H));
}

void UDebugQuestWidget::NativeDestruct()
{
	if (Sub.IsValid())
	{
		Sub->OnQuestAccepted.RemoveAll(this);
		Sub->OnQuestAbandoned.RemoveAll(this);
		Sub->OnQuestCompleted.RemoveAll(this);
		Sub->OnQuestFailed.RemoveAll(this);
		Sub->OnObjectiveUpdated.RemoveAll(this);
		Sub->OnStageChanged.RemoveAll(this);
		Sub->OnQuestsSaved.RemoveAll(this);
		Sub->OnQuestsLoaded.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UDebugQuestWidget::MoveCursor(int32 Dir)
{
	if (bInChoiceMode)
	{
		SelectedChoiceIndex += Dir;
		if (SelectedChoiceIndex < 0) { SelectedChoiceIndex = 0; }
		if (SelectedChoiceIndex >= CurrentChoices.Num()) { SelectedChoiceIndex = FMath::Max(0, CurrentChoices.Num() - 1); }
	}
	else
	{
		SelectedIndex += Dir;
		if (SelectedIndex < 0) { SelectedIndex = 0; }
		if (SelectedIndex >= QuestList.Num()) { SelectedIndex = FMath::Max(0, QuestList.Num() - 1); }
	}
	RefreshList();
}

void UDebugQuestWidget::Activate()
{
	if (!Sub.IsValid()) { return; }
	if (bInChoiceMode)
	{
		if (CurrentChoices.IsValidIndex(SelectedChoiceIndex))
		{
			Sub->ChooseBranch(ChoiceQuestID, CurrentChoices[SelectedChoiceIndex]);
		}
		bInChoiceMode = false;
		CurrentChoices.Empty();
		SelectedChoiceIndex = 0;
	}
	else if (QuestList.IsValidIndex(SelectedIndex))
	{
		FQuestID QID = QuestList[SelectedIndex];
		TArray<FName> Ch = Sub->GetChoicesForQuest(QID);
		if (Ch.Num() > 0)
		{
			bInChoiceMode = true;
			ChoiceQuestID = QID;
			CurrentChoices = Ch;
			SelectedChoiceIndex = 0;
		}
		else if (Sub->CanAcceptQuest(QID))
		{
			Sub->AcceptQuest(QID);
		}
		else if (Sub->IsQuestActive(QID))
		{
			Sub->ProgressFirstObjective(QID);
		}
	}
	RefreshList();
}

void UDebugQuestWidget::GoBack()
{
	if (bInChoiceMode)
	{
		bInChoiceMode = false;
		CurrentChoices.Empty();
		SelectedChoiceIndex = 0;
	}
	RefreshList();
}

void UDebugQuestWidget::AbandonSelected()
{
	if (!Sub.IsValid() || bInChoiceMode) { return; }
	if (QuestList.IsValidIndex(SelectedIndex))
	{
		FQuestID QID = QuestList[SelectedIndex];
		if (Sub->IsQuestActive(QID)) { Sub->AbandonQuest(QID); }
	}
	RefreshList();
}

void UDebugQuestWidget::CompleteSelected()
{
	if (!Sub.IsValid() || bInChoiceMode) { return; }
	if (QuestList.IsValidIndex(SelectedIndex))
	{
		FQuestID QID = QuestList[SelectedIndex];
		if (Sub->IsQuestActive(QID)) { Sub->CompleteQuest(QID); }
	}
	RefreshList();
}

void UDebugQuestWidget::FailSelected()
{
	if (!Sub.IsValid() || bInChoiceMode) { return; }
	if (QuestList.IsValidIndex(SelectedIndex))
	{
		FQuestID QID = QuestList[SelectedIndex];
		if (Sub->IsQuestActive(QID)) { Sub->FailQuest(QID); }
	}
	RefreshList();
}

void UDebugQuestWidget::DoSave() { if (Sub.IsValid()) { Sub->SaveQuests(); } }
void UDebugQuestWidget::DoLoad() { if (Sub.IsValid()) { Sub->LoadQuests(); } }

void UDebugQuestWidget::DoExport(const FString& Path)
{
	if (Sub.IsValid() && Sub->ExportQuestsToJsonFile(Path)) { LastExportTime = DebugNowStr(); }
	RefreshList();
}

void UDebugQuestWidget::DoImport(const FString& Path)
{
	if (Sub.IsValid() && Sub->ImportQuestsFromJsonFile(Path)) { LastImportTime = DebugNowStr(); }
	RefreshList();
}

void UDebugQuestWidget::OnSimple(FQuestID ID) { RefreshList(); }
void UDebugQuestWidget::OnObjective(FQuestID ID, FObjectiveID ObjID, int32 C, int32 T) { RefreshList(); }
void UDebugQuestWidget::OnStage(FQuestID ID, int32 Idx) { RefreshList(); }
void UDebugQuestWidget::OnSaved(int32 Count) { LastSlotSaveTime = DebugNowStr(); RefreshList(); }
void UDebugQuestWidget::OnLoaded(int32 Count) { LastSlotLoadTime = DebugNowStr(); RefreshList(); }

UTextBlock* UDebugQuestWidget::MakeRow(const FString& Text, const FLinearColor& Color)
{
	UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TB->SetText(FText::FromString(Text));
	TB->SetColorAndOpacity(Color);
	return TB;
}

FString UDebugQuestWidget::StatusFor(FQuestID QID)
{
	if (!Sub.IsValid()) { return TEXT("?"); }
	if (Sub->IsQuestActive(QID)) { return TEXT("ACTIVE"); }
	if (Sub->IsQuestComplete(QID)) { return TEXT("DONE"); }
	for (const FQuestID& F : Sub->GetFailedQuestIDs()) { if (F == QID) { return TEXT("FAILED"); } }
	if (Sub->CanAcceptQuest(QID)) { return TEXT("can take"); }
	return TEXT("blocked");
}

FString UDebugQuestWidget::FirstIncompleteObjectiveName(FQuestID QID)
{
	if (!Sub.IsValid()) { return TEXT("?"); }
	for (const FQuestState& S : Sub->GetActiveQuests())
	{
		if (S.QuestID == QID)
		{
			for (const FQuestObjectiveView& V : S.Objectives)
			{
				if (!V.bCompleted) { return V.ObjectiveID.Value.ToString(); }
			}
			return TEXT("all done");
		}
	}
	return TEXT("?");
}

void UDebugQuestWidget::RefreshList()
{
	if (!ContentBox || !Sub.IsValid()) { return; }
	ContentBox->ClearChildren();

	const FLinearColor Yellow = FLinearColor::Yellow;
	const FLinearColor White = FLinearColor::White;
	const FLinearColor Orange = FLinearColor(1.f, 0.5f, 0.f, 1.f);
	const FLinearColor Gray = FLinearColor(0.6f, 0.9f, 0.6f, 1.f);

	ContentBox->AddChild(MakeRow(TEXT("=== QUEST DEBUG ==="), Yellow));
	ContentBox->AddChild(MakeRow(TEXT("1/2 select | E action | Q back | 4 abandon | 5 force-complete | 6 force-fail"), Gray));
	ContentBox->AddChild(MakeRow(TEXT("C save slot | V load slot | Z export json | X import json"), Gray));

	QuestList = Sub->GetCatalogQuestIDs();
	if (SelectedIndex >= QuestList.Num()) { SelectedIndex = QuestList.Num() - 1; }
	if (SelectedIndex < 0) { SelectedIndex = 0; }

	TMap<FName, FQuestState> ActiveMap;
	for (const FQuestState& S : Sub->GetActiveQuests()) { ActiveMap.Add(S.QuestID.Value, S); }

	if (bInChoiceMode)
	{
		ContentBox->AddChild(MakeRow(TEXT(""), White));
		ContentBox->AddChild(MakeRow(TEXT("=== CHOICE: ") + ChoiceQuestID.Value.ToString() + TEXT(" ==="), Yellow));
		for (int32 i = 0; i < CurrentChoices.Num(); i++)
		{
			bool bSel = (i == SelectedChoiceIndex);
			ContentBox->AddChild(MakeRow((bSel ? TEXT("=> ") : TEXT("   ")) + CurrentChoices[i].ToString(), bSel ? Yellow : White));
		}
		ContentBox->AddChild(MakeRow(TEXT("E - confirm | Q - back"), Gray));
	}
	else
	{
		FString Hint;
		if (QuestList.IsValidIndex(SelectedIndex))
		{
			FQuestID QID = QuestList[SelectedIndex];
			TArray<FName> Ch = Sub->GetChoicesForQuest(QID);
			if (Ch.Num() > 0) { Hint = TEXT("E - open choice (") + FString::FromInt(Ch.Num()) + TEXT(" options)"); }
			else if (Sub->CanAcceptQuest(QID)) { Hint = TEXT("E - accept \"") + QID.Value.ToString() + TEXT("\""); }
			else if (Sub->IsQuestActive(QID)) { Hint = TEXT("E - progress [") + FirstIncompleteObjectiveName(QID) + TEXT("] (all with same tag)"); }
		}
		if (!Hint.IsEmpty()) { ContentBox->AddChild(MakeRow(Hint, Yellow)); }

		ContentBox->AddChild(MakeRow(TEXT(""), White));

		for (int32 i = 0; i < QuestList.Num(); i++)
		{
			FQuestID QID = QuestList[i];
			bool bSel = (i == SelectedIndex);
			FString Status = StatusFor(QID);
			FString Line = (bSel ? TEXT("=> ") : TEXT("   ")) + QID.Value.ToString() + TEXT("  [") + Status + TEXT("]");
			if (Status == TEXT("blocked"))
			{
				TArray<FQuestID> Missing = Sub->GetMissingRequirements(QID);
				FString Need;
				for (const FQuestID& M : Missing) { Need += M.Value.ToString() + TEXT(" "); }
				if (!Need.IsEmpty()) { Line += TEXT("  need: ") + Need; }
			}
			ContentBox->AddChild(MakeRow(Line, bSel ? Yellow : White));
			if (bSel)
			{
				TArray<FQuestReward> Rewards = Sub->GetQuestRewards(QID);
				if (Rewards.Num() > 0)
				{
					FString RewLine = TEXT("      rewards: ");
					for (const FQuestReward& R : Rewards) { RewLine += RewardToString(R) + TEXT("; "); }
					ContentBox->AddChild(MakeRow(RewLine, White));
				}
			}
			FQuestState* AS = ActiveMap.Find(QID.Value);
			if (AS)
			{
				ContentBox->AddChild(MakeRow(TEXT("      stage ") + FString::FromInt(AS->CurrentStageIndex), White));
				for (const FQuestObjectiveView& V : AS->Objectives)
				{
					ContentBox->AddChild(MakeRow(TEXT("      - ") + V.ObjectiveID.Value.ToString() + TEXT(": ")
						+ FString::FromInt(V.CurrentValue) + TEXT("/") + FString::FromInt(V.TargetValue)
						+ (V.bCompleted ? TEXT(" [OK]") : TEXT("")), White));
				}
				if (Sub->GetChoicesForQuest(QID).Num() > 0)
				{
					ContentBox->AddChild(MakeRow(TEXT("      !! awaiting choice (E)"), Orange));
				}
			}
		}
	}

	ContentBox->AddChild(MakeRow(TEXT(""), White));
	ContentBox->AddChild(MakeRow(TEXT("--- SAVES ---"), Gray));
	ContentBox->AddChild(MakeRow(TEXT("slot:  save ") + (LastSlotSaveTime.IsEmpty() ? TEXT("no yet") : LastSlotSaveTime)
		+ TEXT("    load ") + (LastSlotLoadTime.IsEmpty() ? TEXT("no yet") : LastSlotLoadTime), Gray));
	ContentBox->AddChild(MakeRow(TEXT("json:  export ") + (LastExportTime.IsEmpty() ? TEXT("no yet") : LastExportTime)
		+ TEXT("    import ") + (LastImportTime.IsEmpty() ? TEXT("no yet") : LastImportTime), Gray));
}