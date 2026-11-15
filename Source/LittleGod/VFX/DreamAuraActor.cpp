// Copyright Epic Games, Inc. All Rights Reserved.

#include "VFX/DreamAuraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADreamAuraActor::ADreamAuraActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	SparkleInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SparkleInstances"));
	SparkleInstances->SetupAttachment(SceneRoot);
	if (SphereFinder.Succeeded())
	{
		SparkleInstances->SetStaticMesh(SphereFinder.Object);
	}
	SparkleInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SparkleInstances->SetCastShadow(false);

	DreamLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DreamLight"));
	DreamLight->SetupAttachment(SceneRoot);
	DreamLight->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	DreamLight->SetIntensity(2200.0f);
	DreamLight->SetAttenuationRadius(450.0f);
	DreamLight->SetLightColor(FLinearColor(0.85f, 0.75f, 1.0f)); // soft dreamy pastel lavender/gold
	DreamLight->SetCastShadows(false);
}

void ADreamAuraActor::BeginPlay()
{
	Super::BeginPlay();

	Sparkles.Empty();
	if (SparkleInstances)
	{
		SparkleInstances->ClearInstances();
		for (int32 i = 0; i < SparkleCount; ++i)
		{
			FSparkleData Data;
			Data.Phase = FMath::FRandRange(0.0f, 2.0f * PI);
			Data.Angle = FMath::FRandRange(0.0f, 2.0f * PI);
			Data.RadialDist = FMath::FRandRange(30.0f, FloatRadius);
			Data.CurrentZ = FMath::FRandRange(10.0f, FloatHeight);
			Data.SpeedMultiplier = FMath::FRandRange(0.7f, 1.3f);
			Sparkles.Add(Data);

			SparkleInstances->AddInstance(FTransform::Identity);
		}
	}
}

void ADreamAuraActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	// Gentle ambient dream light breathing pulse
	if (DreamLight)
	{
		const float Pulse = 1.0f + 0.12f * FMath::Sin(Time * 2.2f);
		DreamLight->SetIntensity(2200.0f * Pulse);
	}

	const int32 Count = Sparkles.Num();
	for (int32 i = 0; i < Count; ++i)
	{
		FSparkleData& S = Sparkles[i];
		S.CurrentZ += RiseSpeed * S.SpeedMultiplier * DeltaTime;
		if (S.CurrentZ > FloatHeight)
		{
			S.CurrentZ = 5.0f;
			S.RadialDist = FMath::FRandRange(20.0f, FloatRadius);
			S.Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		}

		S.Angle += 0.25f * DeltaTime * S.SpeedMultiplier;
		const float SwirlX = FMath::Cos(S.Angle) * S.RadialDist;
		const float SwirlY = FMath::Sin(S.Angle) * S.RadialDist;

		// Twinkle scale envelope (fades in near bottom, twinkles in middle, fades out near top)
		const float HeightRatio = FMath::Clamp(S.CurrentZ / FloatHeight, 0.0f, 1.0f);
		const float Envelope = FMath::Sin(HeightRatio * PI);
		const float Twinkle = 0.8f + 0.35f * FMath::Sin(Time * 5.0f + S.Phase);
		const float FinalScale = 0.08f * Envelope * Twinkle;

		const FVector LocalPos(SwirlX, SwirlY, S.CurrentZ);
		const FTransform Transform(FRotator::ZeroRotator, LocalPos, FVector(FinalScale));
		if (SparkleInstances)
		{
			SparkleInstances->UpdateInstanceTransform(i, Transform, true, false);
		}
	}

	if (SparkleInstances)
	{
		SparkleInstances->MarkRenderStateDirty();
	}
}

