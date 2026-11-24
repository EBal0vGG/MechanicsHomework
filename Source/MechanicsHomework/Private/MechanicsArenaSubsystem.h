#pragma once

#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "MechanicsArenaSubsystem.generated.h"

class UPCGComponent;

UCLASS()
class UMechanicsArenaSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;

private:
    UFUNCTION()
    void FinishArenaGeneration(UPCGComponent* Component);

    void TrySpawnGuard();

    FTimerHandle GuardSpawnTimer;
    int32 GuardSpawnAttempts = 0;
};
