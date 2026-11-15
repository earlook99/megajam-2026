// Copyright Epic Games, Inc. All Rights Reserved.

#include "Audio/AnimNotify_Footstep.h"
#include "Audio/FootstepComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

UAnimNotify_Footstep::UAnimNotify_Footstep()
{
#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(180, 220, 255, 255);
#endif
}

void UAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		return;
	}

	if (UFootstepComponent* Footsteps = Owner->FindComponentByClass<UFootstepComponent>())
	{
		Footsteps->PlayFootstep(false /* bLanded */);
	}
}

FString UAnimNotify_Footstep::GetNotifyName_Implementation() const
{
	return TEXT("Footstep");
}

