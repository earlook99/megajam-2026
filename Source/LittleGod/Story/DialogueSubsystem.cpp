#include "DialogueSubsystem.h"
#include "DialogueSettings.h"
#include "StoryStateSubsystem.h"
#include "LittleGod.h"
#include "UI/UISettings.h"
#include "UI/GameSettingsSubsystem.h"
#include "UI/LittleGodUIStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
	constexpr int32 MaxSkippedRows = 64;
}

bool UDialogueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDialogueSubsystem::Deinitialize()
{
	// A level change can tear the world down mid-dialogue; listeners still need OnDialogueEnded to pair with OnDialogueStarted.
	bTearingDown = true;
	EndDialogue();
	PendingStartTable = nullptr;
	Super::Deinitialize();
}

UStoryStateSubsystem* UDialogueSubsystem::GetStory() const
{
	const UWorld* World = GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
}

const FDialogueLineRow* UDialogueSubsystem::FindLine(FName RowName) const
{
	return ActiveTable ? ActiveTable->FindRow<FDialogueLineRow>(RowName, TEXT("Dialogue"), false) : nullptr;
}

bool UDialogueSubsystem::StartDialogue(UDataTable* Table, FName StartRow)
{
	if (bActive)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: a dialogue is already active."));
		return false;
	}
	if (!Table)
	{
		UE_LOG(LogLittleGod, Error, TEXT("StartDialogue: Table is null."));
		return false;
	}
	if (Table->GetRowStruct() != FDialogueLineRow::StaticStruct())
	{
		UE_LOG(LogLittleGod, Error, TEXT("StartDialogue: table '%s' does not use FDialogueLineRow."), *Table->GetName());
		return false;
	}
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		UE_LOG(LogLittleGod, Error, TEXT("StartDialogue: no local PlayerController."));
		return false;
	}
	if (bBroadcastingEnded)
	{
		if (bTearingDown || PendingStartTable)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: rejected during OnDialogueEnded (world tearing down or a start is already queued)."));
			return false;
		}
		PendingStartTable = Table;
		PendingStartRow = StartRow;
		return true;
	}

	const int32 Session = ++SessionId;
	bActive = true;
	ActiveTable = Table;
	WeakPC = PC;

	SessionVisitedRows.Reset();
	SessionVisitedRows.Add(StartRow);

	PC->OnPossessedPawnChanged.AddDynamic(this, &UDialogueSubsystem::HandlePossessedPawnChanged);
	bPawnChangedBound = true;

	PC->SetIgnoreMoveInput(true);
	bIgnoredMove = true;
	PC->SetIgnoreLookInput(true);
	bIgnoredLook = true;

	if (ACharacter* Character = Cast<ACharacter>(PC->GetPawn()))
	{
		Character->StopJumping();
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			WeakCharacter = Character;
			bDisabledJump = Movement->IsJumpAllowed();
			Movement->SetJumpAllowed(false);
		}
	}

	// Broadcast before the widget exists: its Construct may end the dialogue, and listeners need Started to precede that Ended.
	bBroadcastingStarted = true;
	OnDialogueStarted.Broadcast();
	bBroadcastingStarted = false;
	if (bEndRequestedDuringStarted)
	{
		bEndRequestedDuringStarted = false;
		EndDialogue();
		return false;
	}

	const UDialogueSettings* Settings = GetDefault<UDialogueSettings>();

	if (UInputMappingContext* Context = Settings->DialogueMappingContext.LoadSynchronous())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Input->AddMappingContext(Context, Settings->DialogueMappingContextPriority);
			AddedContext = Context;
			bContextAdded = true;
		}
		else
		{
			UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: no Enhanced Input subsystem; mapping context skipped."));
		}
	}
	else
	{
		UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: DialogueMappingContext is unset or failed to load."));
	}

	if (const UInputAction* Action = Settings->AdvanceAction.LoadSynchronous())
	{
		if (UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(PC->InputComponent))
		{
			AdvanceBindingHandle = InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UDialogueSubsystem::Advance).GetHandle();
			bAdvanceBound = true;
		}
		else
		{
			UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: PlayerController has no Enhanced Input component; advance binding skipped."));
		}
	}
	else
	{
		UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: AdvanceAction is unset or failed to load."));
	}

	if (UClass* WidgetClass = Settings->DialogueWidgetClass.LoadSynchronous())
	{
		if (UUserWidget* NewWidget = CreateWidget<UUserWidget>(PC, WidgetClass))
		{
			LittleGodUI::StyleDialogue(NewWidget);
			NewWidget->AddToViewport();
			// Construct runs inside AddToViewport; if it ended this dialogue, Cleanup could not see this widget yet,
			// and a dialogue queued from OnDialogueEnded may already own Widget.
			if (bActive && SessionId == Session)
			{
				Widget = NewWidget;
			}
			else
			{
				NewWidget->RemoveFromParent();
			}
		}
	}
	else
	{
		UE_LOG(LogLittleGod, Warning, TEXT("StartDialogue: DialogueWidgetClass is unset or failed to load."));
	}

	// The widget's Construct runs inside AddToViewport and may already have ended or replaced this dialogue.
	if (!bActive || SessionId != Session)
	{
		return false;
	}

	ShowRow(StartRow);
	return bActive && SessionId == Session;
}

void UDialogueSubsystem::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	// Possessing a new pawn runs ClientRestart, which resets the ignore-input counters before this
	// broadcast; unpossessing does not. Only undo our counters when they were not already reset.
	if (NewPawn)
	{
		bIgnoredMove = false;
		bIgnoredLook = false;
	}
	EndDialogue();
}

void UDialogueSubsystem::ShowRow(FName RowName)
{
	UStoryStateSubsystem* Story = GetStory();
	if (!Story)
	{
		UE_LOG(LogLittleGod, Error, TEXT("Dialogue: StoryStateSubsystem unavailable."));
		EndDialogue();
		return;
	}

	const int32 Step = ++StepId;

	for (int32 Iteration = 0; Iteration < MaxSkippedRows; ++Iteration)
	{
		const FDialogueLineRow* Row = FindLine(RowName);
		if (!Row)
		{
			UE_LOG(LogLittleGod, Error, TEXT("Dialogue: row '%s' not found."), *RowName.ToString());
			EndDialogue();
			return;
		}

		const TArray<FString> NextIds = DialogueUtils::ParseList(Row->Next);

		if (!Story->EvaluateCondition(Row->Condition))
		{
			if (NextIds.Num() == 0)
			{
				EndDialogue();
				return;
			}
			if (NextIds.Num() == 1)
			{
				RowName = FName(*NextIds[0]);
				continue;
			}
			UE_LOG(LogLittleGod, Warning, TEXT("Dialogue: skipped row '%s' leads to choices."), *RowName.ToString());
			EndDialogue();
			return;
		}

		SessionVisitedRows.AddUnique(RowName);
		Story->ApplyEffect(Row->Effect);
		if (!bActive || StepId != Step)
		{
			return;
		}

		ChoiceRows.Reset();
		TArray<FText> ChoiceLabels;
		if (NextIds.Num() >= 2)
		{
			for (const FString& Id : NextIds)
			{
				const FName ChoiceName(*Id);
				const FDialogueLineRow* ChoiceRow = FindLine(ChoiceName);
				if (!ChoiceRow)
				{
					UE_LOG(LogLittleGod, Error, TEXT("Dialogue: choice row '%s' (from '%s') not found."), *Id, *RowName.ToString());
					continue;
				}
				if (Story->EvaluateCondition(ChoiceRow->Condition))
				{
					ChoiceRows.Add(ChoiceName);
					ChoiceLabels.Add(ChoiceRow->Text);
				}
			}
			if (ChoiceRows.IsEmpty())
			{
				UE_LOG(LogLittleGod, Warning, TEXT("Dialogue: row '%s' has no visible choices."), *RowName.ToString());
				EndDialogue();
				return;
			}
		}

		BroadcastLine(*Row, RowName, ChoiceLabels);
		return;
	}

	UE_LOG(LogLittleGod, Error, TEXT("Dialogue: exceeded %d skipped rows; probable cycle."), MaxSkippedRows);
	EndDialogue();
}

void UDialogueSubsystem::BroadcastLine(const FDialogueLineRow& Row, FName RowName, const TArray<FText>& ChoiceLabels)
{
	CurrentRow = RowName;
	CurrentView.RowName = RowName;
	CurrentView.Speaker = Row.Speaker;
	CurrentView.Text = Row.Text;
	CurrentView.Choices = ChoiceLabels;

	SetCursorForChoices(!ChoiceLabels.IsEmpty());
	LittleGodUI::SetDialogueSpeakerVisible(Widget.Get(), !Row.Speaker.IsEmptyOrWhitespace());

	if (const UUISettings* UISettings = GetDefault<UUISettings>())
	{
		if (USoundBase* Sound = UISettings->UIDialogueNextSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(GetWorld(), Sound, 0.55f);
		}
	}

	OnLineStarted.Broadcast(CurrentView);
}

void UDialogueSubsystem::SetCursorForChoices(bool bChoicesShown)
{
	APlayerController* PC = WeakPC.Get();
	if (!PC)
	{
		return;
	}

	PC->SetShowMouseCursor(bChoicesShown);
	if (bChoicesShown)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void UDialogueSubsystem::Advance()
{
	if (!bActive || !ChoiceRows.IsEmpty())
	{
		return;
	}

	const FDialogueLineRow* Row = FindLine(CurrentRow);
	if (!Row)
	{
		EndDialogue();
		return;
	}

	const TArray<FString> NextIds = DialogueUtils::ParseList(Row->Next);
	if (NextIds.Num() == 1)
	{
		ShowRow(FName(*NextIds[0]));
		return;
	}
	if (NextIds.Num() > 1)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("Dialogue: row '%s' has choices but none are pending."), *CurrentRow.ToString());
	}
	EndDialogue();
}

void UDialogueSubsystem::SelectChoice(int32 ChoiceIndex)
{
	if (!bActive || !ChoiceRows.IsValidIndex(ChoiceIndex))
	{
		return;
	}

	const int32 Step = ++StepId;
	const FName ChoiceName = ChoiceRows[ChoiceIndex];
	ChoiceRows.Reset();

	const FDialogueLineRow* ChoiceRow = FindLine(ChoiceName);
	if (!ChoiceRow)
	{
		UE_LOG(LogLittleGod, Error, TEXT("Dialogue: choice row '%s' not found."), *ChoiceName.ToString());
		EndDialogue();
		return;
	}

	if (UStoryStateSubsystem* Story = GetStory())
	{
		Story->ApplyEffect(ChoiceRow->Effect);
		if (!bActive || StepId != Step)
		{
			return;
		}
	}

	if (GetDefault<UDialogueSettings>()->bShowChosenChoiceAsLine)
	{
		BroadcastLine(*ChoiceRow, ChoiceName, {});
		return;
	}

	const TArray<FString> NextIds = DialogueUtils::ParseList(ChoiceRow->Next);
	if (NextIds.Num() == 1)
	{
		ShowRow(FName(*NextIds[0]));
		return;
	}
	if (NextIds.Num() > 1)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("Dialogue: choice row '%s' leads to further choices."), *ChoiceName.ToString());
	}
	EndDialogue();
}

void UDialogueSubsystem::Cleanup()
{
	if (APlayerController* PC = WeakPC.Get())
	{
		if (bPawnChangedBound)
		{
			PC->OnPossessedPawnChanged.RemoveDynamic(this, &UDialogueSubsystem::HandlePossessedPawnChanged);
		}
		SetCursorForChoices(false);

		if (bIgnoredMove)
		{
			PC->SetIgnoreMoveInput(false);
		}
		if (bIgnoredLook)
		{
			PC->SetIgnoreLookInput(false);
		}

		if (bContextAdded && AddedContext.IsValid())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				Input->RemoveMappingContext(AddedContext.Get());
			}
		}

		if (bAdvanceBound)
		{
			if (UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(PC->InputComponent))
			{
				InputComponent->RemoveBindingByHandle(AdvanceBindingHandle);
			}
		}
	}

	if (bDisabledJump)
	{
		if (const ACharacter* Character = WeakCharacter.Get())
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->SetJumpAllowed(true);
			}
		}
	}

	if (UUserWidget* DialogueWidget = Widget.Get())
	{
		DialogueWidget->RemoveFromParent();
	}

	bPawnChangedBound = false;
	bIgnoredMove = false;
	bIgnoredLook = false;
	bDisabledJump = false;
	bContextAdded = false;
	bAdvanceBound = false;
	AdvanceBindingHandle = 0;
	WeakPC.Reset();
	WeakCharacter.Reset();
	AddedContext.Reset();
	Widget.Reset();
	ActiveTable = nullptr;
	CurrentRow = NAME_None;
	CurrentView = FDialogueLineView();
	ChoiceRows.Reset();
}

void UDialogueSubsystem::EndDialogue()
{
	if (!bActive || bEnding)
	{
		return;
	}
	if (bBroadcastingStarted)
	{
		bEndRequestedDuringStarted = true;
		return;
	}

	bEnding = true;
	Cleanup();
	bActive = false;
	bEnding = false;

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
			{
				Settings->PlayWindowCloseSound();
			}
		}
	}

	if (UStoryStateSubsystem* Story = GetStory())
	{
		for (const FName& VisitedRow : SessionVisitedRows)
		{
			Story->MarkDialogueSeen(VisitedRow);
		}
	}
	SessionVisitedRows.Reset();

	bBroadcastingEnded = true;
	OnDialogueEnded.Broadcast();
	bBroadcastingEnded = false;

	if (UDataTable* QueuedTable = PendingStartTable)
	{
		PendingStartTable = nullptr;
		StartDialogue(QueuedTable, PendingStartRow);
	}
}
