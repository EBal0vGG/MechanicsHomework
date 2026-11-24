#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MechanicsAICharacter.generated.h"

UCLASS()
class MECHANICSHOMEWORK_API AMechanicsAICharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMechanicsAICharacter();

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float PatrolRadius = 1100.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float PatrolSpeed = 180.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float ChaseSpeed = 490.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float FleeSpeed = 650.0f;
};
