#include "MechanicsAICharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MechanicsAIController.h"

AMechanicsAICharacter::AMechanicsAICharacter()
{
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
