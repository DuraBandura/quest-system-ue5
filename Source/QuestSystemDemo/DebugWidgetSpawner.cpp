#include "DebugWidgetSpawner.h"
#include "DebugQuestWidget.h"
#include "QuestSubsystem.h"
#include "QuestCatalog.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"

ADebugWidgetSpawner::ADebugWidgetSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ADebugWidgetSpawner::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI) { return; }
	Sub = GI->GetSubsystem<UQuestSubsystem>();
	if (!Sub) { return; }

	if (Catalog) { Sub->CatalogAsset = Catalog; }
	Sub->SetStateProvider(this);

	APlayerController* PC = World->GetFirstPlayerController();
	PC->bShowMouseCursor = true;
	PC->SetInputMode(FInputModeGameAndUI());
	if (!PC) { return; }

	Widget = CreateWidget<UDebugQuestWidget>(PC, UDebugQuestWidget::StaticClass());
	if (Widget) { Widget->AddToViewport(); }

	EnableInput(PC);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ADebugWidgetSpawner::OnUp);
		InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ADebugWidgetSpawner::OnUp);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ADebugWidgetSpawner::OnDown);
		InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ADebugWidgetSpawner::OnDown);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ADebugWidgetSpawner::OnAction);
		InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ADebugWidgetSpawner::OnBack);
		InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ADebugWidgetSpawner::OnAbandon);
		InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ADebugWidgetSpawner::OnComplete);
		InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ADebugWidgetSpawner::OnFail);
		InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ADebugWidgetSpawner::OnSave);
		InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ADebugWidgetSpawner::OnLoad);
		InputComponent->BindKey(EKeys::Z, IE_Pressed, this, &ADebugWidgetSpawner::OnExport);
		InputComponent->BindKey(EKeys::X, IE_Pressed, this, &ADebugWidgetSpawner::OnImport);
	}

	UE_LOG(LogTemp, Warning, TEXT("[DebugUI] harness ready"));
}

void ADebugWidgetSpawner::OnUp() { if (Widget) { Widget->MoveCursor(-1); } }
void ADebugWidgetSpawner::OnDown() { if (Widget) { Widget->MoveCursor(1); } }
void ADebugWidgetSpawner::OnAction() { if (Widget) { Widget->Activate(); } }
void ADebugWidgetSpawner::OnBack() { if (Widget) { Widget->GoBack(); } }
void ADebugWidgetSpawner::OnAbandon() { if (Widget) { Widget->AbandonSelected(); } }
void ADebugWidgetSpawner::OnComplete() { if (Widget) { Widget->CompleteSelected(); } }
void ADebugWidgetSpawner::OnFail() { if (Widget) { Widget->FailSelected(); } }
void ADebugWidgetSpawner::OnSave() { if (Widget) { Widget->DoSave(); } }
void ADebugWidgetSpawner::OnLoad() { if (Widget) { Widget->DoLoad(); } }
void ADebugWidgetSpawner::OnExport() { if (Widget) { Widget->DoExport(JsonPath); } }
void ADebugWidgetSpawner::OnImport() { if (Widget) { Widget->DoImport(JsonPath); } }

int32 ADebugWidgetSpawner::GetCountForTag_Implementation(FName Tag) const
{
	const int32* V = ProvidedCounts.Find(Tag);
	return V ? *V : 0;
}