#include "MechanicsFire.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const FVector SafeZoneExtent(260.0, 260.0, 190.0);
constexpr double RefillDistance = 205.0;
}

AMechanicsFire::AMechanicsFire()
{
    USceneComponent* Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
    SetRootComponent(Anchor);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireMaterial(
        TEXT("/Game/ThirdPerson/Materials/M_TorchFlame.M_TorchFlame"));

    UStaticMeshComponent* StoneBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneBase"));
    StoneBase->SetupAttachment(Anchor);
    StoneBase->SetStaticMesh(Cylinder.Object);
    StoneBase->SetRelativeLocation(FVector(0.0, 0.0, 14.0));
    StoneBase->SetRelativeScale3D(FVector(0.64, 0.64, 0.28));
    StoneBase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StoneBase->SetCanEverAffectNavigation(false);

    UStaticMeshComponent* Flame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
    Flame->SetupAttachment(Anchor);
    Flame->SetStaticMesh(Cone.Object);
    Flame->SetMaterial(0, FireMaterial.Object);
    Flame->SetRelativeLocation(FVector(0.0, 0.0, 53.0));
    Flame->SetRelativeScale3D(FVector(0.45, 0.45, 0.64));
    Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flame->SetCanEverAffectNavigation(false);
    Flame->SetCastShadow(false);

    UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
    Light->SetupAttachment(Anchor);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation(FVector(0.0, 0.0, 100.0));
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetIntensity(2500.0f);
    Light->SetAttenuationRadius(650.0f);
    Light->SetLightColor(FLinearColor(1.0f, 0.46f, 0.18f));
    Light->SetSourceRadius(15.0f);

    // The light and meshes do not block the player. Only the AI navmesh is carved out.
    UNavModifierComponent* SafeZone = CreateDefaultSubobject<UNavModifierComponent>(TEXT("SafeZone"));
    SafeZone->AreaClass = UNavArea_Null::StaticClass();
    SafeZone->FailsafeExtent = SafeZoneExtent;
    SafeZone->bIncludeAgentHeight = false;
}

bool AMechanicsFire::IsInsideSafeZone(const FVector& Location) const
{
    return FBox::BuildAABB(GetActorLocation(), SafeZoneExtent).IsInsideOrOn(Location);
}

bool AMechanicsFire::IsNearFire(const AActor& Actor)
{
    for (TActorIterator<AMechanicsFire> Fire(Actor.GetWorld()); Fire; ++Fire)
    {
        const FVector Offset = Actor.GetActorLocation() - Fire->GetActorLocation();
        if (Offset.SizeSquared2D() <= FMath::Square(RefillDistance) && FMath::Abs(Offset.Z) < SafeZoneExtent.Z)
        {
            return true;
        }
    }
    return false;
}
