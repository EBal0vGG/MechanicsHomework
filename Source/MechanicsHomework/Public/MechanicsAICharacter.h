#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MechanicsAICharacter.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS()
class MECHANICSHOMEWORK_API AMechanicsAICharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMechanicsAICharacter();
    virtual void Tick(float DeltaSeconds) override;

    void ApplyTorchDamage(float ExposureSeconds);
    bool IsDissolving() const { return bDissolving; }

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float PatrolRadius = 1100.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float PatrolSpeed = 180.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float ChaseSpeed = 490.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float FleeSpeed = 650.0f;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(EditDefaultsOnly, Category = "Ghost")
    TObjectPtr<UMaterialInterface> GhostMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Ghost", meta = (ClampMin = "1.0"))
    float MaxHealth = 100.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Ghost", meta = (ClampMin = "0.0"))
    float TorchDamagePerSecond = 34.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Ghost", meta = (ClampMin = "0.1"))
    float DissolveDuration = 1.1f;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GhostMaterialInstance;

    float Health = 100.0f;
    float DissolveTime = 0.0f;
    bool bDissolving = false;
};
