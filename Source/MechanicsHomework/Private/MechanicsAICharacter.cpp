#include "MechanicsAICharacter.h"

#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MechanicsAIController.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogMechanicsGhost, Log, All);

namespace
{
const FName DamageParameter(TEXT("Damage"));
const FName DissolveParameter(TEXT("Dissolve"));
}

AMechanicsAICharacter::AMechanicsAICharacter()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Game/ThirdPerson/Materials/M_Ghost.M_Ghost"));
    GhostMaterial = Material.Object;

    PrimaryActorTick.bCanEverTick = true;
    AIControllerClass = AMechanicsAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
    bUseControllerRotationYaw = false;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
    Movement->MaxWalkSpeed = PatrolSpeed;
    // ABP_Unarmed enters locomotion when the movement component reports acceleration.
    Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;
    GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -96.0), FRotator(0.0, -90.0, 0.0));
    GetMesh()->SetCollisionProfileName(TEXT("NoCollision"));
}

void AMechanicsAICharacter::BeginPlay()
{
    Super::BeginPlay();
    Health = MaxHealth;

    if (GhostMaterial)
    {
        GhostMaterialInstance = UMaterialInstanceDynamic::Create(GhostMaterial, this);
        GhostMaterialInstance->SetScalarParameterValue(DamageParameter, 0.0f);
        GhostMaterialInstance->SetScalarParameterValue(DissolveParameter, 0.0f);
        for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
        {
            GetMesh()->SetMaterial(Slot, GhostMaterialInstance);
        }
    }
}

void AMechanicsAICharacter::ApplyTorchDamage(float ExposureSeconds)
{
    if (bDissolving || ExposureSeconds <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - TorchDamagePerSecond * ExposureSeconds);
    if (GhostMaterialInstance)
    {
        GhostMaterialInstance->SetScalarParameterValue(DamageParameter, 1.0f - Health / MaxHealth);
    }

    if (Health == 0.0f)
    {
        bDissolving = true;
        GetCharacterMovement()->DisableMovement();
        SetActorEnableCollision(false);
        UE_LOG(LogMechanicsGhost, Display, TEXT("%s is dissolving after torch damage."), *GetName());
    }
}

void AMechanicsAICharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bDissolving)
    {
        return;
    }

    // Stop the tree on the actor tick, outside the service that dealt the lethal damage.
    if (DissolveTime == 0.0f)
    {
        if (const AMechanicsAIController* AI = Cast<AMechanicsAIController>(GetController()))
        {
            if (UBrainComponent* Brain = AI->GetBrainComponent())
            {
                Brain->StopLogic(TEXT("Ghost banished"));
            }
        }
    }

    DissolveTime += DeltaSeconds;
    if (GhostMaterialInstance)
    {
        GhostMaterialInstance->SetScalarParameterValue(DissolveParameter,
            FMath::Clamp(DissolveTime / DissolveDuration, 0.0f, 1.0f));
    }
    if (DissolveTime >= DissolveDuration)
    {
        Destroy();
    }
}
