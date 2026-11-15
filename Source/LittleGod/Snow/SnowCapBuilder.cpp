// Copyright Epic Games, Inc. All Rights Reserved.

#include "Snow/SnowCapBuilder.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicMesh/MeshNormals.h"
#include "GeometryScript/CreateNewAssetUtilityFunctions.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshBasicEditFunctions.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshRemeshFunctions.h"
#include "GeometryScript/SceneUtilityFunctions.h"
#include "UDynamicMesh.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSnowCap, Log, All);

ASnowCapBuilder::ASnowCapBuilder()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetBoxExtent(FVector(2000.0f, 2000.0f, 1000.0f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// A Static component (the Cap) can only attach to a Static parent.
	Bounds->SetMobility(EComponentMobility::Static);
	RootComponent = Bounds;

	Cap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cap"));
	Cap->SetupAttachment(Bounds);
	Cap->SetUsingAbsoluteLocation(true);
	Cap->SetUsingAbsoluteRotation(true);
	Cap->SetUsingAbsoluteScale(true);
	Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cap->SetCanEverAffectNavigation(false);
	Cap->SetMobility(EComponentMobility::Static);
}

FString ASnowCapBuilder::GetCapAssetName() const
{
	const UWorld* World = GetWorld();
	const FString Name = !CapName.IsEmpty() ? CapName
		: World ? World->GetMapName().Replace(*World->StreamingLevelsPrefix, TEXT("")) : FString();
	return TEXT("SM_SnowCap_") + Name;
}

#if WITH_EDITOR
namespace SnowCap
{
	using UE::Geometry::FDynamicMesh3;
	using UE::Geometry::FIndex2i;
	using UE::Geometry::FIndex3i;

	enum class EEdgeKind : uint8
	{
		Interior,
		Open,	  // The surface drops away: the layer rounds down and hangs over.
		Wall,	  // A wall rises right beyond: the layer runs up to it at full depth.
		Continued // Snow carries on onto the next surface at about the same height: full depth.
	};

	/** Quarter-circle rise from 0 at an open edge to 1 at the rounding distance. */
	double EdgeProfile(double T)
	{
		if (T >= 1.0)
		{
			return 1.0;
		}
		const double U = 1.0 - FMath::Max(T, 0.0);
		return FMath::Sqrt(FMath::Max(1.0 - U * U, 0.0));
	}

	/** Geometry that is really there in the game: visible, not hidden in game, not editor-only. */
	bool IsPresentInGame(const UPrimitiveComponent* Component)
	{
		return Component->IsVisible() && !Component->bHiddenInGame && !Component->IsEditorOnly();
	}
}

void ASnowCapBuilder::BuildSnowCap()
{
	using namespace SnowCap;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FString AssetName = GetCapAssetName();
	// A mirrored box covers the same space; with a negative scale the cut planes below would face inward.
	FTransform BoxTransform = Bounds->GetComponentTransform();
	BoxTransform.SetScale3D(BoxTransform.GetScale3D().GetAbs());
	const FVector BoxExtent = Bounds->GetUnscaledBoxExtent();
	// Computed here rather than read from the component, which may not have refreshed its bounds after an edit.
	const FBox CoarseBox = Bounds->CalcBounds(BoxTransform).GetBox();
	const double MinUpZ = FMath::Cos(FMath::DegreesToRadians(MaxSlopeAngle));

	// Traces must ignore what is not a fixed part of the level: pawns, physics props, excluded actors, hidden or
	// editor-only parts and other builders' layers would otherwise erase snow under them or pull edges towards them.
	// Everything else blocks the sky, even if it does not get snow itself (a movable roof still shelters the ground).
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SnowCap), true, this);
	Query.AddIgnoredActors(ExcludedActors);

	// 1. Gather every static, upward-facing triangle that overlaps the box, in world space.
	UDynamicMesh* Combined = NewObject<UDynamicMesh>(this);
	UDynamicMesh* Part = NewObject<UDynamicMesh>(this);
	int32 SourceCount = 0;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor == this)
		{
			continue;
		}
		if (const ASnowCapBuilder* Other = Cast<ASnowCapBuilder>(Actor))
		{
			Query.AddIgnoredActor(Other);
			if (Other->GetCapAssetName() == AssetName)
			{
				UE_LOG(LogSnowCap, Warning, TEXT("%s: %s writes the same asset %s; give the builders different Cap Names."),
					*GetName(), *Other->GetName(), *AssetName);
			}
			continue;
		}

		const bool bSkipActor = ExcludedActors.Contains(Actor) || Actor->IsHidden() || Actor->IsEditorOnly() || Actor->IsA<APawn>();
		if (bSkipActor)
		{
			Query.AddIgnoredActor(Actor);
			continue;
		}

		TArray<UPrimitiveComponent*> Primitives;
		Actor->GetComponents(Primitives);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (!IsPresentInGame(Primitive) || Primitive->IsSimulatingPhysics())
			{
				Query.AddIgnoredComponent(Primitive);
				continue;
			}

			UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Primitive);
			if (!Component || Component->Mobility != EComponentMobility::Static || Component->IsA<UInstancedStaticMeshComponent>()
				|| !Component->GetStaticMesh() || !CoarseBox.Intersect(Component->Bounds.GetBox()))
			{
				continue;
			}

			Part->Reset();
			FTransform LocalToWorld;
			EGeometryScriptOutcomePins Outcome;
			UGeometryScriptLibrary_SceneUtilityFunctions::CopyMeshFromComponent(
				Component, Part, FGeometryScriptCopyMeshFromComponentOptions(), true, LocalToWorld, Outcome);
			if (Outcome != EGeometryScriptOutcomePins::Success)
			{
				continue;
			}

			Part->EditMesh([&](FDynamicMesh3& Mesh)
			{
				TArray<int32> Remove;
				for (const int32 Tri : Mesh.TriangleIndicesItr())
				{
					if (Mesh.GetTriNormal(Tri).Z < MinUpZ)
					{
						Remove.Add(Tri);
					}
				}
				for (const int32 Tri : Remove)
				{
					Mesh.RemoveTriangle(Tri);
				}
				// The layer is shaded by world position only; dropping the source attributes lets differently
				// textured surfaces merge into one remeshable sheet.
				Mesh.DiscardAttributes();
			});

			if (Part->GetTriangleCount() > 0)
			{
				UGeometryScriptLibrary_MeshBasicEditFunctions::AppendMesh(Combined, Part, FTransform::Identity);
				++SourceCount;
			}
		}
	}

	// 2. Trim to the box exactly, so large source faces neither vanish nor spill far outside it.
	FGeometryScriptMeshPlaneCutOptions CutOptions;
	CutOptions.bFillHoles = false;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		for (const double Sign : { 1.0, -1.0 })
		{
			FVector Local = FVector::ZeroVector;
			Local[Axis] = Sign;
			const FVector Normal = BoxTransform.TransformVectorNoScale(Local);
			const FVector Origin = BoxTransform.TransformPosition(Local * BoxExtent);
			// The cut removes everything on the side the frame's Z axis points to.
			UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(
				Combined, FTransform(FRotationMatrix::MakeFromZ(Normal).ToQuat(), Origin), CutOptions);
		}
	}

	if (Combined->GetTriangleCount() == 0)
	{
		UE_LOG(LogSnowCap, Warning, TEXT("%s: no upward-facing static surface inside the box."), *GetName());
		return;
	}

	// 3. Even triangles everywhere, so edges can round off and lumps can show on large flat faces.
	FGeometryScriptRemeshOptions RemeshOptions;
	RemeshOptions.bDiscardAttributes = true;
	RemeshOptions.MeshBoundaryConstraint = EGeometryScriptRemeshEdgeConstraintType::Refine;
	FGeometryScriptUniformRemeshOptions UniformOptions;
	UniformOptions.TargetType = EGeometryScriptUniformRemeshTargetType::TargetEdgeLength;
	UniformOptions.TargetEdgeLength = Resolution;
	UGeometryScriptLibrary_RemeshingFunctions::ApplyUniformRemesh(Combined, RemeshOptions, UniformOptions);

	Combined->EditMesh([&](FDynamicMesh3& Mesh)
	{
		// 4. Snow only falls where the sky is open: drop triangles under roofs and overhangs.
		{
			TArray<bool> Covered;
			Covered.Init(false, Mesh.MaxVertexID());
			for (const int32 Vertex : Mesh.VertexIndicesItr())
			{
				const FVector Start = FVector(Mesh.GetVertex(Vertex)) + FVector(0.0, 0.0, 2.0);
				FHitResult Hit;
				Covered[Vertex] = World->LineTraceSingleByChannel(Hit, Start, Start + FVector(0.0, 0.0, 10000.0), ECC_Visibility, Query);
			}

			TArray<int32> Remove;
			for (const int32 Tri : Mesh.TriangleIndicesItr())
			{
				const FIndex3i V = Mesh.GetTriangle(Tri);
				if (Covered[V.A] || Covered[V.B] || Covered[V.C])
				{
					Remove.Add(Tri);
				}
			}
			for (const int32 Tri : Remove)
			{
				Mesh.RemoveTriangle(Tri);
			}
		}

		// 5. Classify the border: where does each edge of the layer end?
		TArray<FVector> Outward;
		Outward.Init(FVector::ZeroVector, Mesh.MaxVertexID());
		for (const int32 Edge : Mesh.BoundaryEdgeIndicesItr())
		{
			const FIndex2i EV = Mesh.GetEdgeV(Edge);
			const FVector A(Mesh.GetVertex(EV.A));
			const FVector B(Mesh.GetVertex(EV.B));
			FVector Side = FVector::CrossProduct(B - A, FVector::UpVector).GetSafeNormal2D();
			const FVector Inside = FVector(Mesh.GetTriCentroid(Mesh.GetEdgeT(Edge).A)) - (A + B) * 0.5;
			if (FVector::DotProduct(Side, Inside) > 0.0)
			{
				Side = -Side;
			}
			Outward[EV.A] += Side;
			Outward[EV.B] += Side;
		}

		// Snow beyond an edge is looked up on the unlifted layer itself, so an edge only counts as continued where
		// the next surface really gets snow.
		const UE::Geometry::FDynamicMeshAABBTree3 Layer(&Mesh);
		const double ProbeDistance = Resolution * 0.5;
		const double MaxSlopeDrop = ProbeDistance * FMath::Tan(FMath::DegreesToRadians(MaxSlopeAngle));

		TArray<EEdgeKind> Kind;
		Kind.Init(EEdgeKind::Interior, Mesh.MaxVertexID());
		TArray<TPair<int32, FVector3d>> Snaps;
		int32 OpenCount = 0;
		for (const int32 Vertex : Mesh.VertexIndicesItr())
		{
			if (!Mesh.IsBoundaryVertex(Vertex))
			{
				continue;
			}

			const FVector Dir = Outward[Vertex].GetSafeNormal2D();
			Outward[Vertex] = Dir;
			Kind[Vertex] = EEdgeKind::Open;
			if (Dir.IsZero())
			{
				// A tip where opposite edges cancel: no direction to look in.
				++OpenCount;
				continue;
			}

			const FVector P(Mesh.GetVertex(Vertex));
			const FVector WallStart = P + FVector(0.0, 0.0, Thickness * 0.5) - Dir;
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, WallStart, WallStart + Dir * (WallSearchDistance + 1.0), ECC_Visibility, Query))
			{
				Kind[Vertex] = EEdgeKind::Wall;
				// Close the gap left by the remesh so the layer meets the wall. Applied after classification so the
				// neighbours' probes still see the layer as it was.
				Snaps.Emplace(Vertex, FVector3d(Hit.ImpactPoint.X - Dir.X, Hit.ImpactPoint.Y - Dir.Y, P.Z));
				continue;
			}

			const FVector Beyond = P + Dir * ProbeDistance;
			const FRay3d Down(FVector3d(Beyond.X, Beyond.Y, Beyond.Z + Thickness), FVector3d(0.0, 0.0, -1.0), true);
			double HitT = 0.0;
			int32 HitTri = INDEX_NONE;
			if (Layer.FindNearestHitTriangle(Down, HitT, HitTri, UE::Geometry::IMeshSpatial::FQueryOptions(Thickness + StepTolerance + MaxSlopeDrop)))
			{
				// Only the drop the snow beyond's own slope makes over the probe distance is a continuation (a ramp
				// going down); a flat floor below a curb is a step, and the layer must round down to it.
				const double SlopeZ = FMath::Clamp(Mesh.GetTriNormal(HitTri).Z, MinUpZ, 1.0);
				const double SlopeDrop = ProbeDistance * FMath::Sqrt(1.0 - SlopeZ * SlopeZ) / SlopeZ;
				if (HitT - Thickness <= StepTolerance + SlopeDrop)
				{
					Kind[Vertex] = EEdgeKind::Continued;
					continue;
				}
			}

			++OpenCount;
		}
		for (const TPair<int32, FVector3d>& Snap : Snaps)
		{
			Mesh.SetVertex(Snap.Key, Snap.Value);
		}

		// 6. Distance from every vertex to the nearest open edge, measured along the surface.
		TArray<double> Distance;
		Distance.Init(TNumericLimits<double>::Max(), Mesh.MaxVertexID());
		using FQueued = TPair<double, int32>;
		TArray<FQueued> Queue;
		const auto Closer = [](const FQueued& L, const FQueued& R) { return L.Key < R.Key; };
		for (const int32 Vertex : Mesh.VertexIndicesItr())
		{
			if (Kind[Vertex] == EEdgeKind::Open)
			{
				Distance[Vertex] = 0.0;
				Queue.HeapPush(FQueued(0.0, Vertex), Closer);
			}
		}
		while (Queue.Num() > 0)
		{
			FQueued Top;
			Queue.HeapPop(Top, Closer);
			if (Top.Key > Distance[Top.Value] || Top.Key >= EdgeRoundness)
			{
				continue;
			}
			const FVector3d From = Mesh.GetVertex(Top.Value);
			Mesh.EnumerateVertexVertices(Top.Value, [&](int32 Next)
			{
				const double D = Top.Key + UE::Geometry::Distance(From, Mesh.GetVertex(Next));
				if (D < Distance[Next])
				{
					Distance[Next] = D;
					Queue.HeapPush(FQueued(D, Next), Closer);
				}
			});
		}

		// 7. Lift by the snow depth: rounded down at open edges, lumpy on top.
		const double LumpFrequency = 1.0 / LumpSize;
		const double DriftFrequency = LumpFrequency * 0.15;
		TArray<FVector3d> PreLift;
		PreLift.Init(FVector3d::Zero(), Mesh.MaxVertexID());
		for (const int32 Vertex : Mesh.VertexIndicesItr())
		{
			PreLift[Vertex] = Mesh.GetVertex(Vertex);
			FVector P(Mesh.GetVertex(Vertex));
			const double Profile = EdgeProfile(Distance[Vertex] / EdgeRoundness);
			const double Depth = Thickness * (1.0 + DepthVariation * FMath::PerlinNoise3D(P * DriftFrequency));
			const double Lumps = LumpHeight * FMath::PerlinNoise3D(P * LumpFrequency + FVector(17.3, 5.1, 0.0));
			P.Z += (Depth + Lumps) * Profile;

			if (Kind[Vertex] == EEdgeKind::Open)
			{
				P += Outward[Vertex] * EdgeOverhang;
				P.Z -= EdgeDroop;
			}
			Mesh.SetVertex(Vertex, FVector3d(P));
		}

		// 8. Smooth normals and a planar UV (the snow material works in world space; the UV only keeps tangents valid).
		Mesh.EnableAttributes();
		UE::Geometry::FMeshNormals::InitializeOverlayToPerVertexNormals(Mesh.Attributes()->PrimaryNormals(), false);
		// UV2 and UV3 hold the snow lift in cm (X,Y in UV2; Z in UV3's U), so a material can collapse the layer onto the
		// surface as it melts. Channel 1 only copies UV0 and carries no data, because lightmap UV generation may write there.
		Mesh.Attributes()->SetNumUVLayers(4);
		for (int32 LayerIndex = 0; LayerIndex < 4; ++LayerIndex)
		{
			UE::Geometry::FDynamicMeshUVOverlay* UVs = Mesh.Attributes()->GetUVLayer(LayerIndex);
			UVs->ClearElements();
			TArray<int32> UVOfVertex;
			UVOfVertex.Init(INDEX_NONE, Mesh.MaxVertexID());
			for (const int32 Vertex : Mesh.VertexIndicesItr())
			{
				const FVector3d P = Mesh.GetVertex(Vertex);
				const FVector3d D = P - PreLift[Vertex];
				FVector2f UV(P.X / 100.0, P.Y / 100.0);
				if (LayerIndex == 2)
				{
					UV = FVector2f(D.X, D.Y);
				}
				else if (LayerIndex == 3)
				{
					UV = FVector2f(D.Z, 0.0);
				}
				UVOfVertex[Vertex] = UVs->AppendElement(UV);
			}
			for (const int32 Tri : Mesh.TriangleIndicesItr())
			{
				const FIndex3i V = Mesh.GetTriangle(Tri);
				UVs->SetTriangle(Tri, FIndex3i(UVOfVertex[V.A], UVOfVertex[V.B], UVOfVertex[V.C]));
			}
		}

		UE_LOG(LogSnowCap, Log, TEXT("%s: %d source meshes, %d triangles, %d open edge vertices, %d wall edge vertices."),
			*GetName(), SourceCount, Mesh.TriangleCount(), OpenCount, Snaps.Num());
	});

	if (Combined->GetTriangleCount() == 0)
	{
		UE_LOG(LogSnowCap, Warning, TEXT("%s: every surface inside the box is covered from the sky."), *GetName());
		return;
	}

	// 9. Save into the builder's mesh asset, creating it the first time. Both paths build tangents the same way.
	const FString AssetPath = AssetFolder / AssetName;
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(AssetPath + TEXT(".") + AssetName), nullptr, LOAD_NoWarn | LOAD_Quiet);
	EGeometryScriptOutcomePins Outcome = EGeometryScriptOutcomePins::Failure;
	if (Mesh)
	{
		FGeometryScriptCopyMeshToAssetOptions Options;
		Options.bEnableRecomputeTangents = true;
		UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshToStaticMesh(
			Combined, Mesh, Options, FGeometryScriptMeshWriteLOD(), Outcome, false);
	}
	else
	{
		FGeometryScriptCreateNewStaticMeshAssetOptions Options;
		Options.bEnableCollision = false;
		Options.bEnableRecomputeTangents = true;
		Mesh = UGeometryScriptLibrary_CreateNewAssetFunctions::CreateNewStaticMeshAssetFromMesh(Combined, AssetPath, Options, Outcome);
	}

	if (Outcome != EGeometryScriptOutcomePins::Success || !Mesh)
	{
		UE_LOG(LogSnowCap, Error, TEXT("%s: could not write %s."), *GetName(), *AssetPath);
		return;
	}

	Modify();
	Cap->Modify();
	Cap->SetWorldTransform(FTransform::Identity);
	Cap->SetStaticMesh(Mesh);
	Cap->SetMaterial(0, SnowMaterial);
	Mesh->MarkPackageDirty();
	UE_LOG(LogSnowCap, Log, TEXT("%s: wrote %s. Save it with the level."), *GetName(), *AssetPath);
}
#else
void ASnowCapBuilder::BuildSnowCap()
{
}
#endif
