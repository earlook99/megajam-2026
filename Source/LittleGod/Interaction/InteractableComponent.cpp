// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/InteractableComponent.h"
#include "Interaction/Interactable.h"
#include "UI/UISettings.h"
#include "Components/WidgetComponent.h"
#include "Components/TextBlock.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Story/DialogueStarterComponent.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"

UInteractableComponent::UInteractableComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PromptText = NSLOCTEXT("Interaction", "DefaultPrompt", "Interact");
}

void UInteractableComponent::BeginPlay()
{
	Super::BeginPlay();

	const float RelDist = GetRelativeLocation().Size();
	InitialVerticalOffset = (RelDist > 1.0f) ? RelDist : 60.0f;
	UpdateWorldPromptPosition();

	if (!PromptWidgetClass)
	{
		PromptWidgetClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Game/UI/WBP_InteractPrompt.WBP_InteractPrompt_C"));
	}

	if (AActor* Owner = GetOwner())
	{
		PromptWidgetComponent = NewObject<UWidgetComponent>(Owner, TEXT("InteractPromptWidget"));
		if (PromptWidgetComponent)
		{
			PromptWidgetComponent->SetupAttachment(this);
			PromptWidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
			PromptWidgetComponent->SetDrawSize(PromptDrawSize);
			PromptWidgetComponent->SetPivot(FVector2D(0.5f, 0.5f));
			PromptWidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			PromptWidgetComponent->SetVisibility(false);

			if (PromptWidgetClass)
			{
				PromptWidgetComponent->SetWidgetClass(PromptWidgetClass);
			}

			// Registering during the owner's BeginPlay runs the widget component's BeginPlay, which creates the widget.
			PromptWidgetComponent->RegisterComponent();
			ApplyPromptText();
		}
	}

	if (PeriodicSoundInterval > 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				PeriodicSoundTimerHandle,
				this,
				&UInteractableComponent::PlayPeriodicSound,
				PeriodicSoundInterval,
				true,
				PeriodicSoundInterval
			);
		}
	}
}

void UInteractableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PeriodicSoundTimerHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(PeriodicSoundTimerHandle);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UInteractableComponent::PlayPeriodicSound()
{
	USoundBase* SoundToPlay = InteractSound;
	if (!SoundToPlay && !bSuppressDefaultSound)
	{
		const FString PromptStr = PromptText.ToString();
		const bool bIsTalk = PromptStr.Contains(TEXT("Talk")) || PromptStr.Contains(TEXT("대화"));
		const bool bHasDialogue = GetOwner() && GetOwner()->FindComponentByClass<UDialogueStarterComponent>() != nullptr;
		if (!bIsTalk && !bHasDialogue)
		{
			if (const UUISettings* Settings = GetDefault<UUISettings>())
			{
				SoundToPlay = Settings->DefaultInteractSound.LoadSynchronous();
			}
		}
	}

	if (SoundToPlay)
	{
		UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, SoundToPlay, GetComponentLocation());
	}
}

void UInteractableComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateWorldPromptPosition();
}

void UInteractableComponent::UpdateWorldPromptPosition() const
{
	if (USceneComponent* Parent = GetAttachParent())
	{
		UInteractableComponent* MutableThis = const_cast<UInteractableComponent*>(this);
		MutableThis->SetWorldLocationAndRotation(
			Parent->GetComponentLocation() + FVector(0.0f, 0.0f, InitialVerticalOffset),
			FRotator::ZeroRotator);
	}
}

void UInteractableComponent::SetPromptVisible(bool bNewVisible)
{
	if (PromptWidgetComponent)
	{
		const bool bShouldShow = bNewVisible && bIsInteractable && PromptWidgetClass != nullptr;
		if (bShouldShow)
		{
			UpdateWorldPromptPosition();
		}
		SetComponentTickEnabled(bShouldShow);

		if (PromptWidgetComponent->IsVisible() != bShouldShow)
		{
			PromptWidgetComponent->SetVisibility(bShouldShow);
			if (!bShouldShow)
			{
				SetPromptFocused(false);
			}
		}
	}
}

void UInteractableComponent::SetPromptFocused(bool bNewFocused)
{
	if (bIsFocused == bNewFocused)
	{
		return;
	}
	bIsFocused = bNewFocused;

	if (!PromptWidgetComponent)
	{
		return;
	}

	if (UUserWidget* Widget = PromptWidgetComponent->GetWidget())
	{
		if (Widget->WidgetTree)
		{
			const FSlateColor TargetColor = bIsFocused
				? FSlateColor(FLinearColor::Yellow)
				: FSlateColor(FLinearColor::White);

			Widget->WidgetTree->ForEachWidget([&TargetColor](UWidget* ChildWidget)
			{
				if (UTextBlock* TextBlock = Cast<UTextBlock>(ChildWidget))
				{
					TextBlock->SetColorAndOpacity(TargetColor);
				}
			});
		}
	}
}

void UInteractableComponent::TriggerInteract(AActor* Interactor)
{
	if (!CanInteract(Interactor))
	{
		return;
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			2.0f,
			FColor::Yellow,
			FString::Printf(TEXT("Interacted with: %s"), *GetNameSafe(GetOwner()))
		);
	}

	// Empty callback by default; bind in Blueprint or override in subclass later.
	OnInteracted.Broadcast(Interactor);

	USoundBase* SoundToPlay = InteractSound;
	if (!SoundToPlay && !bSuppressDefaultSound)
	{
		const FString PromptStr = PromptText.ToString();
		const bool bIsTalk = PromptStr.Contains(TEXT("Talk")) || PromptStr.Contains(TEXT("대화"));
		const bool bHasDialogue = GetOwner() && GetOwner()->FindComponentByClass<UDialogueStarterComponent>() != nullptr;
		if (!bIsTalk && !bHasDialogue)
		{
			if (const UUISettings* Settings = GetDefault<UUISettings>())
			{
				SoundToPlay = Settings->DefaultInteractSound.LoadSynchronous();
			}
		}
	}

	if (SoundToPlay)
	{
		UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, SoundToPlay, GetComponentLocation());
	}

	if (AActor* Owner = GetOwner())
	{
		if (Owner->Implements<UInteractable>())
		{
			IInteractable::Execute_OnInteract(Owner, Interactor);
		}
	}
}

bool UInteractableComponent::CanInteract(AActor* Interactor) const
{
	if (!bIsInteractable)
	{
		return false;
	}

	UpdateWorldPromptPosition();

	if (const AActor* Owner = GetOwner())
	{
		if (Owner->Implements<UInteractable>())
		{
			return IInteractable::Execute_CanInteract(const_cast<AActor*>(Owner), Interactor);
		}
	}

	return true;
}

void UInteractableComponent::SetInteractable(bool bNewInteractable)
{
	// Prompt visibility and focus are left to UInteractionComponent's next scan, which owns them.
	bIsInteractable = bNewInteractable;
}

void UInteractableComponent::SetPromptText(const FText& NewPromptText)
{
	PromptText = NewPromptText;
	ApplyPromptText();
}

void UInteractableComponent::SetPromptWidgetClass(TSubclassOf<UUserWidget> NewWidgetClass)
{
	PromptWidgetClass = NewWidgetClass;
	if (PromptWidgetComponent)
	{
		PromptWidgetComponent->SetWidgetClass(PromptWidgetClass);
		ApplyPromptText();
	}
}

void UInteractableComponent::ApplyPromptText()
{
	const UUserWidget* Widget = PromptWidgetComponent ? PromptWidgetComponent->GetWidget() : nullptr;
	if (!Widget || !Widget->WidgetTree)
	{
		return;
	}

	if (UTextBlock* TextBlock = Cast<UTextBlock>(Widget->WidgetTree->FindWidget(TEXT("PromptText"))))
	{
		TextBlock->SetText(PromptText);
	}
	else
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: prompt widget %s has no TextBlock named 'PromptText'; prompt text not applied."),
			*GetNameSafe(GetOwner()), *GetNameSafe(Widget->GetClass()));
	}
}
