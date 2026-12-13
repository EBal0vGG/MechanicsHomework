#include "MechanicsArenaSubsystem.h"

#include "Animation/AnimInstance.h"
#include "Components/BrushComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Elements/PCGCreatePointsGrid.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "Elements/PCGTransformPoints.h"
#include "Elements/PCGWorldRaycast.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "MechanicsAICharacter.h"
#include "MechanicsFire.h"
#include "MeshSelectors/PCGMeshSelectorWeighted.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "PCGComponent.h"
#include "PCGGraph.h"
#include "PCGVolume.h"
#include "PhysicsEngine/BodySetup.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMechanicsArena, Log, All);

namespace
{
const FVector GuardStart(1100.0, -1000.0, 0.0);
const FVector GuardStartSearchExtent(350.0, 350.0, 600.0);
const FVector ObstacleArea(0.0, 0.0, 420.0);
constexpr int32 MaxGuardSpawnAttempts = 25;

void ConfigureNightLighting(UWorld& World)
{
    for (TActorIterator<ADirectionalLight> Moon(&World); Moon; ++Moon)
    {
        UDirectionalLightComponent* Light = Moon->GetComponent();
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetWorldRotation(FRotator(-27.0, -32.0, 0.0));
        Light->SetIntensity(1.6f);
        Light->SetLightColor(FLinearColor(0.42f, 0.59f, 1.0f));
        Light->SetAtmosphereSunDiskColorScale(FLinearColor(0.13f, 0.19f, 0.30f));
    }

    for (TActorIterator<ASkyAtmosphere> Atmosphere(&World); Atmosphere; ++Atmosphere)
    {
        Atmosphere->GetComponent()->SetSkyLuminanceFactor(FLinearColor(0.07f, 0.09f, 0.17f));
    }

    for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
    {
        Sky->GetLightComponent()->SetIntensity(0.035f);
        Sky->GetLightComponent()->SetLightColor(FLinearColor(0.38f, 0.57f, 1.0f));
    }

    for (TActorIterator<AExponentialHeightFog> Mist(&World); Mist; ++Mist)
    {
        UExponentialHeightFogComponent* Fog = Mist->GetComponent();
        Fog->SetFogDensity(0.020f);
        Fog->SetFogInscatteringColor(FLinearColor(0.015f, 0.027f, 0.063f));
        Fog->SetStartDistance(350.0f);
    }

    for (TActorIterator<APostProcessVolume> Volume(&World); Volume; ++Volume)
    {
        // Lock exposure so the eye adaptation doesn't turn the unlit arena back into daylight.
        FPostProcessSettings& Settings = Volume->Settings;
        Settings.bOverride_AutoExposureMinBrightness = true;
        Settings.bOverride_AutoExposureMaxBrightness = true;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureMinBrightness = 2.0f;
        Settings.AutoExposureMaxBrightness = 2.0f;
        Settings.AutoExposureBias = 0.0f;
    }
}

void SpawnGuideFires(UWorld& World)
{
    // Inside the PCG bands, spaced away from the guard's initial patrol point.
    const FVector Anchors[] =
    {
        FVector(-720.0, 540.0, 0.0), FVector(720.0, 500.0, 0.0), FVector(585.0, -650.0, 0.0)
    };

    FActorSpawnParameters Parameters;
    Parameters.ObjectFlags |= RF_Transient;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (const FVector& Anchor : Anchors)
    {
        FHitResult Ground;
        if (World.LineTraceSingleByChannel(Ground, Anchor + FVector(0.0, 0.0, 380.0),
            Anchor - FVector(0.0, 0.0, 400.0), ECC_WorldDynamic))
        {
            World.SpawnActor<AMechanicsFire>(Ground.ImpactPoint, FRotator::ZeroRotator, Parameters);
        }
        else
        {
            UE_LOG(LogMechanicsArena, Warning, TEXT("No ground for the guide fire at %s."), *Anchor.ToCompactString());
        }
    }
}

template <typename TVolume>
TVolume* SpawnBoxVolume(UWorld& World, FName Name, const FVector& Center, const FVector& Extent)
{
    const FTransform Transform(Center);
    FActorSpawnParameters Parameters;
    Parameters.Name = Name;
    Parameters.ObjectFlags |= RF_Transient;
    Parameters.bDeferConstruction = true;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TVolume* Volume = World.SpawnActor<TVolume>(TVolume::StaticClass(), Transform, Parameters);
    if (!Volume)
    {
        return nullptr;
    }

    // Runtime volumes have no editor brush builder. Supply the box used by their bounds queries.
    UBrushComponent* Brush = Volume->GetBrushComponent();
    Brush->BrushBodySetup = NewObject<UBodySetup>(Brush);
    Brush->BrushBodySetup->AggGeom.BoxElems.Emplace(2.0 * Extent.X, 2.0 * Extent.Y, 2.0 * Extent.Z);
    Brush->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Volume->FinishSpawning(Transform);
    Brush->UpdateBounds();
    return Volume;
}

UPCGGraph* CreateObstacleGraph(UPCGComponent& Component)
{
    UPCGGraph* Graph = NewObject<UPCGGraph>(&Component, TEXT("GuardObstacles"));

    UPCGWorldRaycastElementSettings* Ground = nullptr;
    UPCGNode* GroundNode = Graph->AddNodeOfType(Ground);
    Ground->OriginInputAttribute.SetPointProperty(EPCGPointProperties::Position);
    Ground->RaycastMode = EPCGWorldRaycastMode::NormalizedWithLength;
    Ground->RayLength = 850.0;
    Ground->bUnbounded = true;
    Ground->WorldQueryParams.bIgnorePCGHits = true;
    // The Third Person template floor uses the BlockAllDynamic collision profile.
    Ground->WorldQueryParams.CollisionChannel = ECC_WorldDynamic;

    // The side bands leave the central platform, corner ramps, and guard start clear.
    const FVector BandCenters[] =
    {
        FVector(1200.0, 0.0, 0.0), FVector(-1200.0, 0.0, 0.0),
        FVector(0.0, 1200.0, 0.0), FVector(0.0, -1200.0, 0.0)
    };
    for (const FVector& Center : BandCenters)
    {
        const bool bAlongY = Center.Y == 0.0;
        const FVector OffsetJitter = bAlongY ? FVector(60.0, 30.0, 0.0) : FVector(30.0, 60.0, 0.0);
        UPCGCreatePointsGridSettings* Grid = nullptr;
        UPCGNode* GridNode = Graph->AddNodeOfType(Grid);
        Grid->CoordinateSpace = EPCGCoordinateSpace::OriginalComponent;
        Grid->GridExtents = bAlongY ? FVector(145.0, 1000.0, 25.0) : FVector(1000.0, 145.0, 25.0);
        Grid->CellSize = bAlongY ? FVector(290.0, 400.0, 50.0) : FVector(400.0, 290.0, 50.0);

        UPCGTransformPointsSettings* Scatter = nullptr;
        UPCGNode* ScatterNode = Graph->AddNodeOfType(Scatter);
        Scatter->OffsetMin = Center - OffsetJitter;
        Scatter->OffsetMax = Center + OffsetJitter;
        Graph->AddEdge(GridNode, TEXT("Out"), ScatterNode, TEXT("In"));
        Graph->AddEdge(ScatterNode, TEXT("Out"), GroundNode, TEXT("Origins"));
    }

    // A world raycast replaces the point transform with its hit transform.
    UPCGTransformPointsSettings* Shape = nullptr;
    UPCGNode* ShapeNode = Graph->AddNodeOfType(Shape);
    Shape->RotationMax.Yaw = 360.0;
    Shape->bAbsoluteRotation = true;
    Shape->ScaleMin = FVector(0.75, 0.75, 1.25);
    Shape->ScaleMax = FVector(0.85, 0.85, 1.5);
    Shape->bUniformScale = false;
    Graph->AddEdge(GroundNode, TEXT("Out"), ShapeNode, TEXT("In"));

    UPCGStaticMeshSpawnerSettings* Spawner = nullptr;
    UPCGNode* SpawnerNode = Graph->AddNodeOfType(Spawner);
    Spawner->SetMeshSelectorType(UPCGMeshSelectorWeighted::StaticClass());
    UPCGMeshSelectorWeighted* Selector = CastChecked<UPCGMeshSelectorWeighted>(Spawner->MeshSelectorParameters);
    const TCHAR* MeshPaths[] =
    {
        TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube"),
        TEXT("/Game/LevelPrototyping/Meshes/SM_Cylinder.SM_Cylinder")
    };
    for (const TCHAR* MeshPath : MeshPaths)
    {
        FPCGMeshSelectorWeightedEntry& Entry = Selector->MeshEntries.AddDefaulted_GetRef();
        Entry.Descriptor.StaticMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
        Entry.Descriptor.Mobility = EComponentMobility::Static;
        Entry.Descriptor.bCanEverAffectNavigation = true;
        Entry.Descriptor.bUseDefaultCollision = false;
        Entry.Descriptor.BodyInstance.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    }
    Graph->AddEdge(ShapeNode, TEXT("Out"), SpawnerNode, TEXT("In"));
    Graph->AddEdge(SpawnerNode, TEXT("Out"), Graph->GetOutputNode(), TEXT("Out"));
    return Graph;
}

bool SpawnGuard(UWorld& World, const FVector& GroundLocation)
{
    const float HalfHeight =
        GetDefault<AMechanicsAICharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const FTransform Transform(FRotator(0.0, 135.0, 0.0), GroundLocation + FVector(0.0, 0.0, HalfHeight + 2.0));
    FActorSpawnParameters Parameters;
    Parameters.Name = TEXT("MechanicsGuard");
    Parameters.ObjectFlags |= RF_Transient;
    Parameters.bDeferConstruction = true;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    AMechanicsAICharacter* Guard = World.SpawnActor<AMechanicsAICharacter>(
        AMechanicsAICharacter::StaticClass(), Transform, Parameters);
    if (!Guard)
    {
        return false;
    }

    const TCHAR* MeshPath = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
    const TCHAR* AnimationPath = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C");
    Guard->GetMesh()->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, MeshPath));
    Guard->GetMesh()->SetAnimInstanceClass(LoadClass<UAnimInstance>(nullptr, AnimationPath));
    Guard->FinishSpawning(Transform);
    if (!IsValid(Guard))
    {
        return false;
    }
    UE_LOG(LogMechanicsArena, Display, TEXT("Spawned %s at %s."), *Guard->GetName(), *Guard->GetActorLocation().ToCompactString());
    return true;
}
}

void UMechanicsArenaSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (UWorld::RemovePIEPrefix(InWorld.GetMapName()) != TEXT("Lvl_ThirdPerson"))
    {
        return;
    }

    ConfigureNightLighting(InWorld);
    SpawnGuideFires(InWorld);

    if (InWorld.GetNetMode() != NM_Client)
    {
        if (auto* Volume = SpawnBoxVolume<ANavMeshBoundsVolume>(InWorld, TEXT("GuardNavMeshBounds"),
            FVector(0.0, 0.0, 200.0), FVector(2000.0, 2000.0, 700.0)))
        {
            if (auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&InWorld))
            {
                Navigation->OnNavigationBoundsUpdated(Volume);
            }
        }
    }

    if (auto* Volume = SpawnBoxVolume<APCGVolume>(InWorld, TEXT("GuardPCGVolume"),
        ObstacleArea, FVector(1600.0, 1600.0, 600.0)))
    {
        // The volume owns the generated mesh components and must let them render.
        Volume->GetBrushComponent()->SetHiddenInGame(true);
        Volume->SetActorHiddenInGame(false);
        UPCGComponent* Component = Volume->PCGComponent;
        Component->SetIsPartitioned(false);
        Component->GenerationTrigger = EPCGComponentGenerationTrigger::GenerateOnDemand;
        Component->SetGraphLocal(CreateObstacleGraph(*Component));
        Component->OnPCGGraphGeneratedExternal.AddDynamic(this, &UMechanicsArenaSubsystem::FinishArenaGeneration);
        Component->GenerateLocal(true);
    }
}

void UMechanicsArenaSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    InWorld.GetTimerManager().ClearTimer(GuardSpawnTimer);
    Super::OnWorldEndPlay(InWorld);
}

void UMechanicsArenaSubsystem::FinishArenaGeneration(UPCGComponent* Component)
{
    Component->OnPCGGraphGeneratedExternal.RemoveDynamic(this, &UMechanicsArenaSubsystem::FinishArenaGeneration);
    if (GetWorld()->GetNetMode() == NM_Client)
    {
        return;
    }

    int32 ObstacleCount = 0;
    Component->GetOwner()->ForEachComponent<UInstancedStaticMeshComponent>(false,
        [&ObstacleCount](const UInstancedStaticMeshComponent* Instances)
        {
            ObstacleCount += Instances->GetInstanceCount();
        });
    UE_LOG(LogMechanicsArena, Display, TEXT("PCG generated %d obstacle instances."), ObstacleCount);

    if (auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
    {
        Navigation->Build();
    }
    TrySpawnGuard();
}

void UMechanicsArenaSubsystem::TrySpawnGuard()
{
    UWorld& World = *GetWorld();
    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    FNavLocation Ground;
    if (Navigation && Navigation->ProjectPointToNavigation(GuardStart, Ground, GuardStartSearchExtent)
        && SpawnGuard(World, Ground.Location))
    {
        return;
    }

    // Streamed geometry may reach the navigation octree after the first PCG run.
    if (++GuardSpawnAttempts < MaxGuardSpawnAttempts)
    {
        World.GetTimerManager().SetTimer(GuardSpawnTimer, this, &UMechanicsArenaSubsystem::TrySpawnGuard, 0.2f, false);
        return;
    }
    UE_LOG(LogMechanicsArena, Error, TEXT("Could not spawn the guard on walkable ground near %s."), *GuardStart.ToCompactString());
}
