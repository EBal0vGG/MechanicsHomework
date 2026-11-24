#pragma once

#include "BehaviorTree/BTService.h"
#include "BTService_MechanicsAwareness.generated.h"

UCLASS()
class MECHANICSHOMEWORK_API UBTService_MechanicsAwareness : public UBTService
{
    GENERATED_BODY()

public:
    UBTService_MechanicsAwareness();

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
