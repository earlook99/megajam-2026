#include "Story/StoryLightStages.h"
#include "Story/StoryStateSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"
#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Light.h"

AStoryLightStages::AStoryLightStages()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AStoryLightStages::BeginPlay()
{
	Super::BeginPlay();

	const UGameInstance* GameInstance = GetGameInstance();
	UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Story)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: StoryStateSubsystem not found."), *GetName());
		return;
	}

	Story->OnFlagChanged.AddDynamic(this, &AStoryLightStages::HandleFlagChanged);
	BoundStory = Story;

	CurrentStage = CountHeldConditions();
	BlendFrom.Reset();
	ApplyBlend(1.0f);

	if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
	{
		Settings->UpdateSunAmbienceByStage(CurrentStage, FMath::Max(1, Conditions.Num()), 0.5f);
	}
}

void AStoryLightStages::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &AStoryLightStages::HandleFlagChanged);
	}
	BoundStory.Reset();

	Super::EndPlay(EndPlayReason);
}

void AStoryLightStages::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	BlendElapsed += DeltaSeconds;
	const float Alpha = BlendSeconds > 0.0f ? FMath::Clamp(BlendElapsed / BlendSeconds, 0.0f, 1.0f) : 1.0f;
	ApplyBlend(Alpha);

	if (Alpha >= 1.0f)
	{
		SetActorTickEnabled(false);
	}
}

void AStoryLightStages::HandleFlagChanged(FName Flag, bool bNewValue)
{
	const int32 NewStage = CountHeldConditions();
	if (NewStage == CurrentStage)
	{
		return;
	}
	CurrentStage = NewStage;

	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
		{
			Settings->UpdateSunAmbienceByStage(CurrentStage, FMath::Max(1, Conditions.Num()), FMath::Max(0.5f, BlendSeconds));
		}
	}

	// Start from what the lights show now, so a change in the middle of a blend does not jump.
	BlendFrom.SetNum(Tracks.Num());
	for (int32 Index = 0; Index < Tracks.Num(); ++Index)
	{
		const ALight* Light = Tracks[Index].Light;
		if (const ULightComponent* Component = Light ? Light->GetLightComponent() : nullptr)
		{
			BlendFrom[Index].Intensity = Component->Intensity;
			BlendFrom[Index].Color = Component->GetLightColor();
		}
	}

	BlendElapsed = 0.0f;
	if (BlendSeconds > 0.0f)
	{
		SetActorTickEnabled(true);
	}
	else
	{
		ApplyBlend(1.0f);
	}
}

int32 AStoryLightStages::CountHeldConditions() const
{
	const UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story)
	{
		return 0;
	}

	int32 Held = 0;
	for (const FString& Condition : Conditions)
	{
		// An empty or blank condition evaluates to true, which would shift every stage up by one.
		if (!Condition.TrimStartAndEnd().IsEmpty() && Story->EvaluateCondition(Condition))
		{
			++Held;
		}
	}
	return Held;
}

void AStoryLightStages::ApplyBlend(float Alpha)
{
	for (int32 Index = 0; Index < Tracks.Num(); ++Index)
	{
		const FStoryLightTrack& Track = Tracks[Index];
		ULightComponent* Component = Track.Light ? Track.Light->GetLightComponent() : nullptr;
		if (!Component || Track.Stages.IsEmpty())
		{
			continue;
		}

		const FStoryLightStage& Target = Track.Stages[FMath::Min(CurrentStage, Track.Stages.Num() - 1)];
		const FStoryLightStage& From = (Alpha < 1.0f && BlendFrom.IsValidIndex(Index)) ? BlendFrom[Index] : Target;

		Component->SetIntensity(FMath::Lerp(From.Intensity, Target.Intensity, Alpha));
		Component->SetLightColor(FMath::Lerp(From.Color, Target.Color, Alpha));
	}
}
