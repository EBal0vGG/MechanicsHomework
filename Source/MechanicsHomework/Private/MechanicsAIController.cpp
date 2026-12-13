#include "MechanicsAIController.h"

#include "BTService_MechanicsAwareness.h"
#include "BTTask_MechanicsMoveGoal.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "BehaviorTree/Tasks/BTTask_MoveTo.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "MechanicsAICharacter.h"
#include "MechanicsCharacter.h"
#include "MechanicsFire.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogMechanicsAI, Log, All);

const FName AMechanicsAIController::HomeLocationKey(TEXT("HomeLocation"));
const FName AMechanicsAIController::TargetActorKey(TEXT("TargetActor"));
const FName AMechanicsAIController::FleeFromKey(TEXT("FleeFrom"));
const FName AMechanicsAIController::TorchExposureKey(TEXT("TorchExposure"));
const FName AMechanicsAIController::MoveLocationKey(TEXT("MoveLocation"));

namespace
{
void SelectBlackboardKey(UBTNode& Node, const FName Key)
{
    // Stock Move To and Blackboard decorator expose this selector as an editor property.
    const FStructProperty* Property = CastFieldChecked<FStructProperty>(
        Node.GetClass()->FindPropertyByName(TEXT("BlackboardKey")));
    Property->ContainerPtrToValuePtr<FBlackboardKeySelector>(&Node)->SelectedKeyName = Key;
}

void RequireKey(UBTCompositeNode& Parent, FBTCompositeChild& Child, const FName Key)
{
    auto* Decorator = NewObject<UBTDecorator_Blackboard>(Parent.GetOuter());
    SelectBlackboardKey(*Decorator, Key);
    CastFieldChecked<FByteProperty>(Decorator->GetClass()->FindPropertyByName(TEXT("OperationType")))
        ->SetPropertyValue_InContainer(Decorator, EBasicKeyOperation::Set);
    CastFieldChecked<FByteProperty>(Decorator->GetClass()->FindPropertyByName(TEXT("FlowAbortMode")))
        ->SetPropertyValue_InContainer(Decorator, EBTFlowAbortMode::Both);
    Child.Decorators.Add(Decorator);
}

void AddMovementMode(UBTComposite_Sequence& Sequence, EMechanicsAIMoveMode Mode)
{
    auto* Goal = NewObject<UBTTask_MechanicsMoveGoal>(Sequence.GetOuter());
    Goal->Mode = Mode;
    Sequence.Children.AddDefaulted_GetRef().ChildTask = Goal;
}

void AddMove(
    UBTComposite_Sequence& Sequence, EMechanicsAIMoveMode Mode, FName GoalKey, float AcceptanceRadius)
{
    AddMovementMode(Sequence, Mode);
    auto* Move = NewObject<UBTTask_MoveTo>(Sequence.GetOuter());
    SelectBlackboardKey(*Move, GoalKey);
    Move->AcceptableRadius = FValueOrBBKey_Float(AcceptanceRadius);
    Move->bAllowPartialPath = FValueOrBBKey_Bool(false);
    Move->bTrackMovingGoal = FValueOrBBKey_Bool(Mode == EMechanicsAIMoveMode::Chase);
    Sequence.Children.AddDefaulted_GetRef().ChildTask = Move;
}

void AddWait(UBTCompositeNode& Parent, float Seconds)
{
    auto* Wait = NewObject<UBTTask_Wait>(Parent.GetOuter());
    Wait->WaitTime = FValueOrBBKey_Float(Seconds);
    Parent.Children.AddDefaulted_GetRef().ChildTask = Wait;
}

template <typename KeyType>
KeyType* AddBlackboardKey(UBlackboardData& Blackboard, FName Name)
{
    FBlackboardEntry& Entry = Blackboard.Keys.AddDefaulted_GetRef();
    auto* Type = NewObject<KeyType>(&Blackboard);
    Entry.EntryName = Name;
    Entry.KeyType = Type;
    return Type;
}

UBehaviorTree* CreateBehaviorTree(UObject& Owner)
{
    using FKeys = AMechanicsAIController;

    auto* Tree = NewObject<UBehaviorTree>(&Owner, TEXT("BT_MechanicsGuard"), RF_Transient);
    auto* Blackboard = NewObject<UBlackboardData>(Tree, TEXT("BB_MechanicsGuard"));
    AddBlackboardKey<UBlackboardKeyType_Object>(*Blackboard, FKeys::TargetActorKey)->BaseClass = AActor::StaticClass();
    AddBlackboardKey<UBlackboardKeyType_Vector>(*Blackboard, FKeys::HomeLocationKey);
    AddBlackboardKey<UBlackboardKeyType_Vector>(*Blackboard, FKeys::FleeFromKey);
    AddBlackboardKey<UBlackboardKeyType_Bool>(*Blackboard, FKeys::TorchExposureKey);
    AddBlackboardKey<UBlackboardKeyType_Vector>(*Blackboard, FKeys::MoveLocationKey);
    Tree->BlackboardAsset = Blackboard;

    auto* Selector = NewObject<UBTComposite_Selector>(Tree);
    Selector->NodeName = TEXT("Retreat, stop in torchlight, chase, or patrol");
    Selector->Services.Add(NewObject<UBTService_MechanicsAwareness>(Tree));
    Tree->RootNode = Selector;

    auto* Flee = NewObject<UBTComposite_Selector>(Tree);
    Flee->NodeName = TEXT("Leave safe zone or flee after interaction");
    FBTCompositeChild& FleeBranch = Selector->Children.AddDefaulted_GetRef();
    FleeBranch.ChildComposite = Flee;
    RequireKey(*Selector, FleeBranch, FKeys::FleeFromKey);

    auto* Escape = NewObject<UBTComposite_Sequence>(Tree);
    Escape->NodeName = TEXT("Run to escape point");
    Flee->Children.AddDefaulted_GetRef().ChildComposite = Escape;
    AddMove(*Escape, EMechanicsAIMoveMode::Flee, FKeys::MoveLocationKey, 40.0f);
    AddWait(*Escape, 0.15f);
    AddWait(*Flee, 0.25f);

    auto* StopInLight = NewObject<UBTComposite_Sequence>(Tree);
    StopInLight->NodeName = TEXT("Stop in torchlight");
    FBTCompositeChild& TorchBranch = Selector->Children.AddDefaulted_GetRef();
    TorchBranch.ChildComposite = StopInLight;
    RequireKey(*Selector, TorchBranch, FKeys::TorchExposureKey);
    AddMovementMode(*StopInLight, EMechanicsAIMoveMode::StopInLight);
    AddWait(*StopInLight, 0.25f);

    auto* Chase = NewObject<UBTComposite_Selector>(Tree);
    Chase->NodeName = TEXT("Chase player");
    FBTCompositeChild& ChaseBranch = Selector->Children.AddDefaulted_GetRef();
    ChaseBranch.ChildComposite = Chase;
    RequireKey(*Selector, ChaseBranch, FKeys::TargetActorKey);

    auto* Approach = NewObject<UBTComposite_Sequence>(Tree);
    Approach->NodeName = TEXT("Run to player");
    Chase->Children.AddDefaulted_GetRef().ChildComposite = Approach;
    AddMove(*Approach, EMechanicsAIMoveMode::Chase, FKeys::TargetActorKey, 50.0f);
    AddWait(*Approach, 0.15f);
    AddWait(*Chase, 0.25f);

    auto* Patrol = NewObject<UBTComposite_Sequence>(Tree);
    Patrol->NodeName = TEXT("Patrol around spawn");
    Selector->Children.AddDefaulted_GetRef().ChildComposite = Patrol;
    AddMove(*Patrol, EMechanicsAIMoveMode::Patrol, FKeys::MoveLocationKey, 45.0f);
    AddWait(*Patrol, 0.35f);
    AddWait(*Selector, 0.25f);
    return Tree;
}
}

void AMechanicsAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    if (!BehaviorTree)
    {
        BehaviorTree = CreateBehaviorTree(*this);
    }

    UBlackboardComponent* Blackboard = GetBlackboardComponent();
    if (!UseBlackboard(BehaviorTree->BlackboardAsset, Blackboard))
    {
        UE_LOG(LogMechanicsAI, Error, TEXT("%s requires a Behavior Tree with a Blackboard."), *GetName());
        return;
    }

    Blackboard->SetValueAsVector(HomeLocationKey, InPawn->GetNavAgentLocation());
    Blackboard->ClearValue(TargetActorKey);
    Blackboard->ClearValue(FleeFromKey);
    Blackboard->ClearValue(TorchExposureKey);
    Blackboard->ClearValue(MoveLocationKey);
    LastAwarenessUpdate = GetWorld()->GetTimeSeconds();
    RefreshPlayerAwareness();

    if (!RunBehaviorTree(BehaviorTree))
    {
        UE_LOG(LogMechanicsAI, Error, TEXT("%s could not start its Behavior Tree."), *GetName());
    }
}

void AMechanicsAIController::OnUnPossess()
{
    if (AMechanicsCharacter* Player = ObservedPlayer.Get())
    {
        Player->OnInteractionTriggered.RemoveDynamic(this, &AMechanicsAIController::OnPlayerInteraction);
    }
    ObservedPlayer.Reset();
    FleeUntil = 0.0;
    LastAwarenessUpdate = 0.0;

    Super::OnUnPossess();
}

void AMechanicsAIController::RefreshPlayerAwareness()
{
    UBlackboardComponent* Blackboard = GetBlackboardComponent();
    AMechanicsAICharacter* Guard = Cast<AMechanicsAICharacter>(GetPawn());
    if (!Blackboard || !Guard || Guard->IsDissolving())
    {
        return;
    }

    AMechanicsCharacter* Player = Cast<AMechanicsCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (ObservedPlayer.Get() != Player)
    {
        if (AMechanicsCharacter* PreviousPlayer = ObservedPlayer.Get())
        {
            PreviousPlayer->OnInteractionTriggered.RemoveDynamic(this, &AMechanicsAIController::OnPlayerInteraction);
        }
        ObservedPlayer = Player;
        if (Player)
        {
            Player->OnInteractionTriggered.AddUniqueDynamic(this, &AMechanicsAIController::OnPlayerInteraction);
        }
    }

    const FVector GuardLocation = Guard->GetActorLocation();
    bool bPlayerIsSafe = false;
    const AMechanicsFire* GuardZone = nullptr;
    for (TActorIterator<AMechanicsFire> Fire(GetWorld()); Fire; ++Fire)
    {
        bPlayerIsSafe |= Player && Fire->IsInsideSafeZone(Player->GetActorLocation());
        if (Fire->IsInsideSafeZone(GuardLocation))
        {
            GuardZone = *Fire;
        }
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (GuardZone)
    {
        Blackboard->SetValueAsVector(FleeFromKey, GuardZone->GetActorLocation());
    }
    else if (Now < FleeUntil)
    {
        Blackboard->SetValueAsVector(FleeFromKey, InteractionOrigin);
    }
    else
    {
        Blackboard->ClearValue(FleeFromKey);
    }

    const bool bWasExposed = Blackboard->GetValueAsBool(TorchExposureKey);
    const bool bTorchExposed = Player && Player->IsIlluminatedByTorch(GuardLocation, Guard);
    Blackboard->SetValueAsBool(TorchExposureKey, bTorchExposed);
    if (bTorchExposed && bWasExposed)
    {
        Guard->ApplyTorchDamage(static_cast<float>(Now - LastAwarenessUpdate));
    }
    LastAwarenessUpdate = Now;

    const bool bAlreadyDetected = Player && Blackboard->GetValueAsObject(TargetActorKey) == Player;
    const float Radius = bAlreadyDetected ? FMath::Max(LoseTargetRadius, DetectionRadius) : DetectionRadius;
    if (Player && !bPlayerIsSafe && FVector::DistSquared(GuardLocation, Player->GetActorLocation()) <= FMath::Square(Radius))
    {
        Blackboard->SetValueAsObject(TargetActorKey, Player);
    }
    else
    {
        Blackboard->ClearValue(TargetActorKey);
    }
}

void AMechanicsAIController::OnPlayerInteraction()
{
    const AMechanicsCharacter* Player = ObservedPlayer.Get();
    const AMechanicsAICharacter* Guard = Cast<AMechanicsAICharacter>(GetPawn());
    if (!Player || !Guard || Guard->IsDissolving())
    {
        return;
    }

    if (FVector::DistSquared(Guard->GetActorLocation(), Player->GetActorLocation()) <= FMath::Square(InteractionRadius))
    {
        InteractionOrigin = Player->GetNavAgentLocation();
        FleeUntil = GetWorld()->GetTimeSeconds() + FleeDuration;
        RefreshPlayerAwareness();
    }
}
