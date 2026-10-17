#include "MechanicsCharacter.h"

#include "EnhancedInputComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputTriggers.h"

DEFINE_LOG_CATEGORY_STATIC(LogMechanicsCharacter, Log, All);

AMechanicsCharacter::AMechanicsCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AMechanicsCharacter::BeginPlay()
{
    // Initialize runtime values before Super dispatches the Blueprint BeginPlay event.
    MaxStamina = FMath::Max(1.0f, MaxStamina);
    Stamina = MaxStamina;
    bSprintHeld = false;
    bIsSprinting = false;

    Super::BeginPlay();

    // Blueprint initialization may configure movement, so capture its final initial speed.
    if (const UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        WalkSpeed = Movement->MaxWalkSpeed;
        bHasCapturedWalkSpeed = true;
    }

    UpdateStaminaDisplay();
}

void AMechanicsCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!EnhancedInput)
    {
        UE_LOG(LogMechanicsCharacter, Error,
            TEXT("%s requires an Enhanced Input Component. Check Project Settings > Input."),
            *GetNameSafe(this));
        return;
    }

    if (SprintAction)
    {
        EnhancedInput->BindAction(SprintAction.Get(), ETriggerEvent::Started,
            this, &AMechanicsCharacter::StartSprint);
        EnhancedInput->BindAction(SprintAction.Get(), ETriggerEvent::Completed,
            this, &AMechanicsCharacter::StopSprint);
        EnhancedInput->BindAction(SprintAction.Get(), ETriggerEvent::Canceled,
            this, &AMechanicsCharacter::StopSprint);
    }
    else
    {
        UE_LOG(LogMechanicsCharacter, Warning,
            TEXT("%s: assign IA_Sprint to SprintAction in Blueprint Class Defaults."),
            *GetNameSafe(this));
    }

    if (InteractAction)
    {
        // Started fires once per press; Triggered would repeat while a plain Boolean is held.
        EnhancedInput->BindAction(InteractAction.Get(), ETriggerEvent::Started,
            this, &AMechanicsCharacter::Interact);
    }
    else
    {
        UE_LOG(LogMechanicsCharacter, Warning,
            TEXT("%s: assign IA_Interact to InteractAction in Blueprint Class Defaults."),
            *GetNameSafe(this));
    }
}

void AMechanicsCharacter::StartSprint()
{
    if (bSprintHeld)
    {
        return;
    }

    bSprintHeld = true;
    SetSprinting(Stamina > 0.0f);
}

void AMechanicsCharacter::StopSprint()
{
    bSprintHeld = false;
    SetSprinting(false);
}

void AMechanicsCharacter::SetSprinting(bool bEnabled)
{
    const bool bShouldSprint = bEnabled && Stamina > 0.0f;
    if (bShouldSprint == bIsSprinting)
    {
        return;
    }

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (bShouldSprint && !Movement)
    {
        return;
    }

    if (bShouldSprint)
    {
        // Also respect any deliberate walk-speed change made between sprint attempts.
        WalkSpeed = Movement->MaxWalkSpeed;
        bHasCapturedWalkSpeed = true;
    }

    bIsSprinting = bShouldSprint;
    if (Movement && bHasCapturedWalkSpeed)
    {
        Movement->MaxWalkSpeed = bIsSprinting
            ? WalkSpeed * FMath::Max(1.0f, SprintSpeedMultiplier)
            : WalkSpeed;
    }
}

void AMechanicsCharacter::Interact()
{
    // The required Print String belongs to the Blueprint subscriber, not this handler.
    OnInteractionTriggered.Broadcast();
}

void AMechanicsCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const float ElapsedSeconds = FMath::Max(0.0f, DeltaSeconds);
    const float Capacity = FMath::Max(1.0f, MaxStamina);
    Stamina = FMath::Clamp(Stamina, 0.0f, Capacity);

    if (bIsSprinting)
    {
        Stamina = FMath::Max(0.0f,
            Stamina - FMath::Max(0.0f, StaminaDrainPerSecond) * ElapsedSeconds);

        if (Stamina <= 0.0f)
        {
            // Keep bSprintHeld true. No regeneration or automatic restart until release.
            SetSprinting(false);
        }
    }
    else if (!bSprintHeld)
    {
        Stamina = FMath::Min(Capacity,
            Stamina + FMath::Max(0.0f, StaminaRecoveryPerSecond) * ElapsedSeconds);
    }

    UpdateStaminaDisplay();
}

uint64 AMechanicsCharacter::GetStaminaMessageKey() const
{
    // A stable actor-specific key replaces this line instead of adding one every frame.
    return (static_cast<uint64>(0x4D454348) << 32) | static_cast<uint64>(GetUniqueID());
}

void AMechanicsCharacter::UpdateStaminaDisplay()
{
    if (!GEngine || !IsLocallyControlled() || !IsPlayerControlled())
    {
        RemoveStaminaDisplay();
        return;
    }

    const float Capacity = FMath::Max(1.0f, MaxStamina);
    const bool bExhausted = Stamina <= 0.0f;
    const FColor Color = bExhausted ? FColor::Red
        : (Stamina <= Capacity * 0.25f ? FColor::Yellow : FColor::Green);
    const TCHAR* Hint = bExhausted && bSprintHeld
        ? TEXT("Exhausted: release Shift to recover")
        : (bIsSprinting ? TEXT("Sprinting") : TEXT("Shift: sprint | E: interact"));

    // Debug text is suitable for PIE/Development, the same context as the required Print String.
    GEngine->AddOnScreenDebugMessage(GetStaminaMessageKey(), 1.5f, Color,
        FString::Printf(TEXT("Stamina: %.1f / %.1f | %s"), Stamina, Capacity, Hint));
    bStaminaDisplayVisible = true;
}

void AMechanicsCharacter::RemoveStaminaDisplay()
{
    if (GEngine && bStaminaDisplayVisible)
    {
        GEngine->RemoveOnScreenDebugMessage(GetStaminaMessageKey());
    }
    bStaminaDisplayVisible = false;
}

void AMechanicsCharacter::UnPossessed()
{
    StopSprint();
    RemoveStaminaDisplay();
    Super::UnPossessed();
}

void AMechanicsCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopSprint();
    RemoveStaminaDisplay();
    Super::EndPlay(EndPlayReason);
}
