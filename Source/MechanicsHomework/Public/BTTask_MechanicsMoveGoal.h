#pragma once

#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_MechanicsMoveGoal.generated.h"

UENUM()
enum class EMechanicsAIMoveMode : uint8
{
    Patrol,
    Chase,
    Flee,
    StopInLight
};

UCLASS()
class MECHANICSHOMEWORK_API UBTTask_MechanicsMoveGoal : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UBTTask_MechanicsMoveGoal();

    UPROPERTY(EditAnywhere, Category = "AI")
    EMechanicsAIMoveMode Mode = EMechanicsAIMoveMode::Patrol;

    virtual FString GetStaticDescription() const override;

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
