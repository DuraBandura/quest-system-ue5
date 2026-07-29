#include "Misc/AutomationTest.h"
#include "QuestObject.h"
#include "QuestDataAsset.h"
#include "QuestCatalog.h"
#include "QuestTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestCoreBasicFlowTest,
	"QuestSystem.Core.BasicFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FQuestCoreBasicFlowTest::RunTest(const FString& Parameters)
{
	// Статические данные квеста прямо в памяти, без редактора и без диска.
	UQuestDataAsset* Data = NewObject<UQuestDataAsset>(GetTransientPackage());
	Data->QuestID = FQuestID(FName(TEXT("TestQuest")));

	FQuestObjective Kill;
	Kill.ObjectiveID = FObjectiveID(FName(TEXT("KillWolf")));
	Kill.Type = EQuestObjectiveType::Kill;
	Kill.TargetTag = FName(TEXT("Wolf"));
	Kill.TargetValue = 2;
	Kill.bIsOptional = false;

	FQuestStage Stage;
	Stage.StageIndex = 0;
	Stage.Objectives.Add(Kill);
	Data->Stages.Add(Stage);

	// Прямой прогон логики UQuestObject.
	UQuestObject* Quest = NewObject<UQuestObject>(GetTransientPackage());
	Quest->Initialize(Data);

	const FObjectiveID KillWolf(FName(TEXT("KillWolf")));

	TestTrue(TEXT("first update applies"), Quest->TryUpdateObjective(KillWolf, 1));
	TestFalse(TEXT("not complete at 1 of 2"), Quest->IsObjectiveComplete(KillWolf));
	TestFalse(TEXT("stage not complete at 1 of 2"), Quest->AreCurrentStageRequiredObjectivesComplete());

	// Чужая цель молча игнорится.
	TestFalse(TEXT("unknown objective ignored"), Quest->TryUpdateObjective(FObjectiveID(FName(TEXT("NoSuch"))), 1));

	TestTrue(TEXT("second update applies"), Quest->TryUpdateObjective(KillWolf, 1));
	TestTrue(TEXT("objective complete at 2 of 2"), Quest->IsObjectiveComplete(KillWolf));
	TestTrue(TEXT("stage complete at 2 of 2"), Quest->AreCurrentStageRequiredObjectivesComplete());

	return true;
}