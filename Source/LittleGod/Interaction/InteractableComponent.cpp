// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/InteractableComponent.h"
#include "Interaction/Interactable.h"
#include "Components/WidgetComponent.h"
#include "Components/TextBlock.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/Engine.h"

UInteractableComponent::UInteractableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	PromptText = NSLOCTEXT("Interaction", "DefaultPrompt", "Interact");
}

void UInteractableComponent::BeginPlay()
{
	Super::BeginPlay();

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

			PromptWidgetComponent->RegisterComponent();
		}
	}
}

void UInteractableComponent::SetPromptVisible(bool bNewVisible)
{
	if (PromptWidgetComponent)
	{
		const bool bShouldShow = bNewVisible && bIsInteractable && PromptWidgetClass != nullptr;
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

void UInteractableComponent::SetPromptWidgetClass(TSubclassOf<UUserWidget> NewWidgetClass)
{
	PromptWidgetClass = NewWidgetClass;
	if (PromptWidgetComponent)
	{
		PromptWidgetComponent->SetWidgetClass(PromptWidgetClass);
	}
}
