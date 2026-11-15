// Copyright Epic Games, Inc. All Rights Reserved.

#include "Snow/SnowmanBuildSpot.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/RollableObject.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASnowmanBuildSpot::ASnowmanBuildSpot()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BasePlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasePlate"));
	BasePlate->SetupAttachment(SceneRoot);
	BasePlate->SetRelativeLocation(FVector(0.0f, 0.0f, 2.5f));
	BasePlate->SetRelativeScale3D(FVector(1.4f, 1.4f, 0.05f));
	BasePlate->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BasePlate->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		BasePlate->SetStaticMesh(CylinderFinder.Object);
	}
}

void ASnowmanBuildSpot::BeginPlay()
{
	Super::BeginPlay();

	SetupSlots();

	if (bSpawnTestSetup)
	{
		SpawnTestItems();
	}
}

void ASnowmanBuildSpot::SetupSlots()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Origin = GetActorLocation();
	const FRotator Rotation = GetActorRotation();

	// Spawns one slot configured before its BeginPlay runs. Construction is deferred because a slot spawned from this
	// BeginPlay begins play inside SpawnActor, and ACarrySlot::BeginPlay needs its item tag and restore flag.
	// The name derives from this actor's so checkpoints can find the slot after a reload; generated names carry a
	// number that changes on every level load in packaged builds.
	auto SpawnSlot = [this, World](const TCHAR* SlotSuffix, const FVector& Location, const FRotator& SlotRotation,
		FName ItemTag, FName PlacedFlag, ACarrySlot* LowerSlot, float OverlapRadius) -> ACarrySlot*
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Name = FName(*FString::Printf(TEXT("%s_%s"), *GetName(), SlotSuffix));
		SpawnParams.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.bDeferConstruction = true;

		ACarrySlot* Slot = World->SpawnActor<ACarrySlot>(ACarrySlot::StaticClass(), Location, SlotRotation, SpawnParams);
		if (!Slot)
		{
			return nullptr;
		}

		Slot->SetRequiredItemTag(ItemTag);
		Slot->SetAutoPlaceOnOverlap(bAutoPlaceOnOverlap);
		Slot->SetPrerequisiteLowerSlot(LowerSlot);
		Slot->SetOnPlacedEffect(PlacedFlag.ToString());
		Slot->SetRestoredByFlag(PlacedFlag);
		if (USphereComponent* Sphere = Slot->GetOverlapSphere())
		{
			Sphere->SetSphereRadius(OverlapRadius);
		}

		Slot->FinishSpawning(FTransform(SlotRotation, Location));
		Slot->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		return Slot;
	};

	// 1. Body Slot
	const FVector BodyLoc = Origin + Rotation.RotateVector(FVector(0.0f, 0.0f, BodyHeight));
	BodySlot = SpawnSlot(TEXT("BodySlot"), BodyLoc, Rotation, BodyItemTag, BodyPlacedFlag, nullptr, AutoPlaceRadius);

	// 2. Head Slot
	const FVector HeadLoc = Origin + Rotation.RotateVector(FVector(0.0f, 0.0f, HeadHeight));
	HeadSlot = SpawnSlot(TEXT("HeadSlot"), HeadLoc, Rotation, HeadItemTag, HeadPlacedFlag, BodySlot, AutoPlaceRadius);

	if (BodySlot && HeadSlot)
	{
		BodySlot->SetDependentUpperSlot(HeadSlot);
	}

	// 3. Hat Slot (Placed on top of Head)
	const FVector HatLoc = Origin + Rotation.RotateVector(HatOffset);
	HatSlot = SpawnSlot(TEXT("HatSlot"), HatLoc, Rotation, HatItemTag, HatPlacedFlag, HeadSlot, AutoPlaceRadius * 0.7f);

	// 4. Nose Slot (Placed in front of Head)
	const FVector NoseLoc = Origin + Rotation.RotateVector(NoseOffset);
	const FRotator NoseRot = Rotation + FRotator(0.0f, 0.0f, 90.0f); // Point forward
	NoseSlot = SpawnSlot(TEXT("NoseSlot"), NoseLoc, NoseRot, NoseItemTag, NosePlacedFlag, HeadSlot, AutoPlaceRadius * 0.6f);
}

void ASnowmanBuildSpot::SpawnTestItems()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UStaticMesh* SphereMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	UStaticMesh* ConeMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
	UStaticMesh* CylinderMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	const FVector Right = GetActorRightVector();

	// Lambda helper to configure spawned test carryable
	auto ConfigureTestItem = [](ACarryableObject* Obj, UStaticMesh* Mesh, const FVector& Scale, FName ItemTag)
	{
		if (!Obj)
		{
			return;
		}

		Obj->SetItemTag(ItemTag);
		Obj->SetDropFromCarrierHoldLocation(true);
		Obj->SetSimulatePhysicsWhenDropped(true);

		if (UStaticMeshComponent* MeshComp = Obj->GetMeshComponent())
		{
			if (Mesh)
			{
				MeshComp->SetStaticMesh(Mesh);
			}
			MeshComp->SetWorldScale3D(Scale);
			MeshComp->SetMobility(EComponentMobility::Movable);
			MeshComp->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
			MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			MeshComp->SetGenerateOverlapEvents(true);
			MeshComp->SetSimulatePhysics(true);
			MeshComp->SetEnableGravity(true);
			MeshComp->WakeRigidBody();
		}
	};

	// Lambda helper to configure spawned test rollable snowball
	auto ConfigureRollableItem = [](ARollableObject* Obj, UStaticMesh* Mesh, float Radius, FName ItemTag)
	{
		if (!Obj)
		{
			return;
		}

		Obj->SetItemTag(ItemTag);
		Obj->SetRollingRadius(Radius);

		if (UStaticMeshComponent* MeshComp = Obj->GetMeshComponent())
		{
			if (Mesh && !MeshComp->GetStaticMesh())
			{
				MeshComp->SetStaticMesh(Mesh);
			}
			const float ScaleFactor = Radius / 50.0f;
			MeshComp->SetRelativeScale3D(FVector(ScaleFactor));
		}
	};

	UClass* SnowballBPClass = LoadClass<ARollableObject>(nullptr, TEXT("/Game/Game/Blueprints/BP_Snowball.BP_Snowball_C"));
	UClass* RollableClassToSpawn = SnowballBPClass ? SnowballBPClass : ARollableObject::StaticClass();

	// 1. Rollable Body Snowball (large heavy snowball: rolled by bump or two-handed E roll)
	const FVector RollBodyLoc = Origin + Forward * 220.0f - Right * 160.0f + FVector(0.0f, 0.0f, 60.0f);
	ARollableObject* RollBodyObj = World->SpawnActor<ARollableObject>(RollableClassToSpawn, RollBodyLoc, FRotator::ZeroRotator, SpawnParams);
	ConfigureRollableItem(RollBodyObj, SphereMesh, 50.0f, BodyItemTag);
	if (RollBodyObj)
	{
		RollBodyObj->SetHeavyRollMode(true);
	}

	// 2. Rollable Head Snowball (light snowball: can be rolled by bump or picked up in hands with E)
	const FVector RollHeadLoc = Origin + Forward * 220.0f - Right * 60.0f + FVector(0.0f, 0.0f, 45.0f);
	ARollableObject* RollHeadObj = World->SpawnActor<ARollableObject>(RollableClassToSpawn, RollHeadLoc, FRotator::ZeroRotator, SpawnParams);
	ConfigureRollableItem(RollHeadObj, SphereMesh, 35.0f, HeadItemTag);
	if (RollHeadObj)
	{
		RollHeadObj->SetHeavyRollMode(false);
	}

	// 3. Carryable Head Snowball (can also be picked up with E and placed/dropped on top)
	const FVector HeadSpawnLoc = Origin + Forward * 200.0f + Right * 20.0f + FVector(0.0f, 0.0f, 40.0f);
	ACarryableObject* HeadObj = World->SpawnActor<ACarryableObject>(ACarryableObject::StaticClass(), HeadSpawnLoc, FRotator::ZeroRotator, SpawnParams);
	ConfigureTestItem(HeadObj, SphereMesh, FVector(0.7f, 0.7f, 0.7f), HeadItemTag);

	// 4. Hat (Carryable decoration)
	const FVector HatSpawnLoc = Origin + Forward * 200.0f + Right * 90.0f + FVector(0.0f, 0.0f, 25.0f);
	ACarryableObject* HatObj = World->SpawnActor<ACarryableObject>(ACarryableObject::StaticClass(), HatSpawnLoc, FRotator::ZeroRotator, SpawnParams);
	ConfigureTestItem(HatObj, CylinderMesh, FVector(0.4f, 0.4f, 0.4f), HatItemTag);

	// 5. Carrot Nose (Carryable decoration)
	const FVector NoseSpawnLoc = Origin + Forward * 200.0f + Right * 150.0f + FVector(0.0f, 0.0f, 20.0f);
	ACarryableObject* NoseObj = World->SpawnActor<ACarryableObject>(ACarryableObject::StaticClass(), NoseSpawnLoc, FRotator(0.0f, 0.0f, 90.0f), SpawnParams);
	ConfigureTestItem(NoseObj, ConeMesh, FVector(0.15f, 0.15f, 0.35f), NoseItemTag);
}

bool ASnowmanBuildSpot::IsSnowmanComplete() const
{
	return BodySlot && BodySlot->IsOccupied() &&
	       HeadSlot && HeadSlot->IsOccupied() &&
	       HatSlot && HatSlot->IsOccupied() &&
	       NoseSlot && NoseSlot->IsOccupied();
}

