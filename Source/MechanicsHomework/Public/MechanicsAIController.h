#pragma once

#include "AIController.h"
#include "MechanicsAIController.generated.h"

class AMechanicsCharacter;
class UBehaviorTree;

UCLASS()
class MECHANICSHOMEWORK_API AMechanicsAIController : public AAIController
{
    GENERATED_BODY()

public:
    static const FName HomeLocationKey;
    static const FName TargetActorKey;
    static const FName FleeFromKey;
    static const FName TorchExposureKey;
    static const FName MoveLocationKey;

    void RefreshPlayerAwareness();

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    UFUNCTION()
    void OnPlayerInteraction();

    UPROPERTY(Transient)
    TObjectPtr<UBehaviorTree> BehaviorTree;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float DetectionRadius = 950.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float LoseTargetRadius = 1350.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "1.0"))
    float InteractionRadius = 650.0f;

    UPROPERTY(EditDefaultsOnly, Category = "AI", meta = (ClampMin = "0.1"))
    float FleeDuration = 3.0f;

    TWeakObjectPtr<AMechanicsCharacter> ObservedPlayer;
    FVector InteractionOrigin = FVector::ZeroVector;
    double FleeUntil = 0.0;
    double LastAwarenessUpdate = 0.0;
};
