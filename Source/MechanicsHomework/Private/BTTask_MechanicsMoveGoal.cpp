#include "BTTask_MechanicsMoveGoal.h"

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MechanicsAICharacter.h"
#include "MechanicsAIController.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace
{
bool FindFleeGoal(
    UNavigationSystemV1& Navigation,
    const ANavigationData& NavData,
    const AMechanicsAICharacter& Guard,
    const FVector& Source,
    FVector& Goal)
{
    const FVector Start = Guard.GetNavAgentLocation();
    FVector Away = (Start - Source).GetSafeNormal2D();
    if (Away.IsNearlyZero())
    {
        Away = Guard.GetActorForwardVector().GetSafeNormal2D();
    }

    const double StartDistance = FVector::Dist2D(Start, Source);
    double BestScore = 0.0;
    const float Angles[] = { 0.0f, -30.0f, 30.0f, -60.0f, 60.0f, -90.0f, 90.0f };
    const float Distances[] = { 750.0f, 430.0f };

    for (const float Distance : Distances)
    {
        for (const float Angle : Angles)
        {
            const FVector Candidate = Start + Away.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            FNavLocation Projected;
            if (!Navigation.ProjectPointToNavigation(Candidate, Projected, FVector(140.0, 140.0, 250.0), &NavData))
            {
                continue;
            }

            const double Gain = FVector::Dist2D(Projected.Location, Source) - StartDistance;
            if (Gain < 100.0)
            {
                continue;
            }

            FPathFindingQuery Query(&Guard, NavData, Start, Projected.Location);
            Query.SetAllowPartialPaths(false);
            const FPathFindingResult Result = Navigation.FindPathSync(Query);
            if (!Result.IsSuccessful() || !Result.Path.IsValid() || Result.Path->IsPartial())
            {
                continue;
            }

            // Avoid escape routes that initially circle back close to the interaction.
            double PathClearance = StartDistance;
            const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
            const FVector Source2D(Source.X, Source.Y, 0.0);
            for (int32 Index = 1; Index < Points.Num(); ++Index)
            {
                const FVector& From = Points[Index - 1].Location;
                const FVector& To = Points[Index].Location;
                const FVector NearestPoint = FMath::ClosestPointOnSegment(Source2D,
                    FVector(From.X, From.Y, 0.0), FVector(To.X, To.Y, 0.0));
                PathClearance = FMath::Min(PathClearance, FVector::Dist2D(NearestPoint, Source2D));
            }

            const double Score = Gain - 0.2 * Result.Path->GetLength() - 2.0 * (StartDistance - PathClearance);
            if (Score > BestScore)
            {
                BestScore = Score;
                Goal = Projected.Location;
            }
        }
    }
    return BestScore > 0.0;
}
}

UBTTask_MechanicsMoveGoal::UBTTask_MechanicsMoveGoal()
{
    NodeName = TEXT("Prepare movement goal");
}

FString UBTTask_MechanicsMoveGoal::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s: %s"), *Super::GetStaticDescription(),
        *StaticEnum<EMechanicsAIMoveMode>()->GetNameStringByValue(static_cast<int64>(Mode)));
}

EBTNodeResult::Type UBTTask_MechanicsMoveGoal::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* Controller = OwnerComp.GetAIOwner();
    UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    AMechanicsAICharacter* Guard = Controller ? Cast<AMechanicsAICharacter>(Controller->GetPawn()) : nullptr;
    if (!Guard || !Blackboard || Guard->IsDissolving())
    {
        return EBTNodeResult::Failed;
    }

    UCharacterMovementComponent* Movement = Guard->GetCharacterMovement();
    if (Mode == EMechanicsAIMoveMode::StopInLight)
    {
        Controller->StopMovement();
        Movement->StopMovementImmediately();
        return EBTNodeResult::Succeeded;
    }
    if (Mode == EMechanicsAIMoveMode::Chase)
    {
        Movement->MaxWalkSpeed = Guard->ChaseSpeed;
        return EBTNodeResult::Succeeded;
    }

    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Guard->GetWorld());
    const ANavigationData* NavData = Navigation
        ? Navigation->GetNavDataForProps(Guard->GetNavAgentPropertiesRef(), Guard->GetNavAgentLocation())
        : nullptr;
    if (!NavData)
    {
        return EBTNodeResult::Failed;
    }

    const bool bFlee = Mode == EMechanicsAIMoveMode::Flee;
    Movement->MaxWalkSpeed = bFlee ? Guard->FleeSpeed : Guard->PatrolSpeed;
    Blackboard->ClearValue(AMechanicsAIController::MoveLocationKey);

    FVector Goal;
    if (bFlee)
    {
        const FVector Source = Blackboard->GetValueAsVector(AMechanicsAIController::FleeFromKey);
        if (!FAISystem::IsValidLocation(Source) || !FindFleeGoal(*Navigation, *NavData, *Guard, Source, Goal))
        {
            return EBTNodeResult::Failed;
        }
    }
    else
    {
        FNavLocation Reachable;
        const FVector Home = Blackboard->GetValueAsVector(AMechanicsAIController::HomeLocationKey);
        if (!FAISystem::IsValidLocation(Home)
            || !Navigation->GetRandomReachablePointInRadius(Home, Guard->PatrolRadius, Reachable,
                Navigation->GetNavDataForProps(Guard->GetNavAgentPropertiesRef(), Home)))
        {
            return EBTNodeResult::Failed;
        }
        Goal = Reachable.Location;
    }

    Blackboard->SetValueAsVector(AMechanicsAIController::MoveLocationKey, Goal);
    return EBTNodeResult::Succeeded;
}
