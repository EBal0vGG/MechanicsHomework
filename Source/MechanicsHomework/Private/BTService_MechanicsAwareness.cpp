#include "BTService_MechanicsAwareness.h"

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "MechanicsAIController.h"

UBTService_MechanicsAwareness::UBTService_MechanicsAwareness()
{
    NodeName = TEXT("Update player awareness");
    INIT_SERVICE_NODE_NOTIFY_FLAGS();
    Interval = 0.15f;
    RandomDeviation = 0.0f;
    bCallTickOnSearchStart = true;
}

void UBTService_MechanicsAwareness::TickNode(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    if (AMechanicsAIController* Controller = Cast<AMechanicsAIController>(OwnerComp.GetAIOwner()))
    {
        Controller->RefreshPlayerAwareness();
    }
}
