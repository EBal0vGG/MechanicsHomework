#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MechanicsFire.generated.h"

UCLASS()
class MECHANICSHOMEWORK_API AMechanicsFire : public AActor
{
    GENERATED_BODY()

public:
    AMechanicsFire();

    bool IsInsideSafeZone(const FVector& Location) const;
    static bool IsNearFire(const AActor& Actor);
};
