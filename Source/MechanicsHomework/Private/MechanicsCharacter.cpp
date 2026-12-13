#include "MechanicsCharacter.h"

#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputTriggers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MechanicsFire.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogMechanicsCharacter, Log, All);

namespace
{
constexpr float TorchBurnTime = 30.0f;
constexpr float FullTorchRadius = 700.0f;
constexpr float LowTorchRadius = 245.0f;
constexpr float FullTorchIntensity = 1300.0f;
constexpr float LowTorchIntensity = 180.0f;
const FName TorchGlowParameter(TEXT("Glow"));
}

AMechanicsCharacter::AMechanicsCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> HandleMesh(
        TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TipMesh(
        TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlameMaterial(
        TEXT("/Game/ThirdPerson/Materials/M_TorchFlame.M_TorchFlame"));
    TorchFlameMaterial = FlameMaterial.Object;

    TorchHandle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchHandle"));
    TorchHandle->SetupAttachment(GetRootComponent());
    TorchHandle->SetRelativeLocation(FVector(38.0f, 43.0f, 4.0f));
    TorchHandle->SetRelativeScale3D(FVector(0.055f, 0.055f, 0.46f));
    TorchHandle->SetStaticMesh(HandleMesh.Object);
    TorchHandle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TorchHandle->SetCanEverAffectNavigation(false);
    TorchHandle->SetCastShadow(false);

    TorchTip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchTip"));
    TorchTip->SetupAttachment(GetRootComponent());
    TorchTip->SetRelativeLocation(FVector(38.0f, 43.0f, 29.0f));
    TorchTip->SetRelativeScale3D(FVector(0.13f, 0.13f, 0.19f));
    TorchTip->SetStaticMesh(TipMesh.Object);
    TorchTip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TorchTip->SetCanEverAffectNavigation(false);
    TorchTip->SetCastShadow(false);

    TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
    TorchLight->SetupAttachment(GetRootComponent());
    TorchLight->SetRelativeLocation(FVector(38.0f, 43.0f, 39.0f));
    TorchLight->SetMobility(EComponentMobility::Movable);
    TorchLight->SetLightColor(FColor(255, 166, 88));
    TorchLight->SetIntensityUnits(ELightUnits::Lumens);
    TorchLight->SetAttenuationRadius(FullTorchRadius);
    TorchLight->SetIntensity(FullTorchIntensity);
    TorchLight->SetVisibility(false);
}

void AMechanicsCharacter::BeginPlay()
{
    // Initialize runtime values before Super dispatches the Blueprint BeginPlay event.
    MaxStamina = FMath::Max(1.0f, MaxStamina);
    Stamina = MaxStamina;
    bSprintHeld = false;
    bIsSprinting = false;
    TorchFuel = TorchBurnTime;
    bTorchLit = false;

    if (TorchFlameMaterial)
    {
        TorchFlame = UMaterialInstanceDynamic::Create(TorchFlameMaterial, this);
        TorchTip->SetMaterial(0, TorchFlame);
    }
    UpdateTorchVisuals();

    Super::BeginPlay();
    OnInteractionTriggered.AddUniqueDynamic(this, &AMechanicsCharacter::RefillAtNearbyFire);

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

    const APlayerController* PlayerController = Cast<APlayerController>(GetController());
    ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
    auto* InputSubsystem = LocalPlayer
        ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (InputSubsystem)
    {
        if (!TorchMappingContext)
        {
            ToggleTorchAction = NewObject<UInputAction>(this, TEXT("IA_ToggleTorch"));
            ToggleTorchAction->ValueType = EInputActionValueType::Boolean;
            TorchMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Torch"));
            TorchMappingContext->MapKey(ToggleTorchAction.Get(), EKeys::F);
        }

        if (TorchInputSubsystem.Get() != InputSubsystem)
        {
            RemoveTorchInputMapping();
            InputSubsystem->AddMappingContext(TorchMappingContext.Get(), 0);
            TorchInputSubsystem = InputSubsystem;
        }
        EnhancedInput->BindAction(ToggleTorchAction.Get(), ETriggerEvent::Started,
            this, &AMechanicsCharacter::ToggleTorch);
    }
}

void AMechanicsCharacter::RemoveTorchInputMapping()
{
    if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = TorchInputSubsystem.Get())
    {
        InputSubsystem->RemoveMappingContext(TorchMappingContext.Get());
    }
    TorchInputSubsystem.Reset();
}

void AMechanicsCharacter::ToggleTorch()
{
    bTorchLit = !bTorchLit && TorchFuel > 0.0f;
    UpdateTorchVisuals();
}

void AMechanicsCharacter::RefillAtNearbyFire()
{
    if (AMechanicsFire::IsNearFire(*this))
    {
        TorchFuel = TorchBurnTime;
        UpdateTorchVisuals();
    }
}

void AMechanicsCharacter::UpdateTorchVisuals()
{
    const float FuelFraction = TorchFuel / TorchBurnTime;
    TorchLight->SetAttenuationRadius(FMath::Lerp(LowTorchRadius, FullTorchRadius, FuelFraction));
    TorchLight->SetIntensity(FMath::Lerp(LowTorchIntensity, FullTorchIntensity, FuelFraction));
    TorchLight->SetVisibility(bTorchLit);
    if (TorchFlame)
    {
        TorchFlame->SetScalarParameterValue(TorchGlowParameter,
            bTorchLit ? FMath::Lerp(0.3f, 1.0f, FuelFraction) : 0.0f);
    }
}

bool AMechanicsCharacter::IsIlluminatedByTorch(const FVector& Target, const AActor* TargetActor) const
{
    if (!bTorchLit)
    {
        return false;
    }

    const FVector LightOrigin = TorchLight->GetComponentLocation();
    if (FVector::DistSquared(LightOrigin, Target) > FMath::Square(TorchLight->AttenuationRadius))
    {
        return false;
    }

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TorchVisibility), false, this);
    QueryParams.AddIgnoredActor(TargetActor);
    return !GetWorld()->LineTraceTestByChannel(LightOrigin, Target, ECC_Visibility, QueryParams);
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

    if (bTorchLit)
    {
        TorchFuel = FMath::Max(0.0f, TorchFuel - ElapsedSeconds);
        bTorchLit = TorchFuel > 0.0f;
        UpdateTorchVisuals();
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
        FString::Printf(TEXT("Stamina: %.1f / %.1f | %s\nTorch [F]: %s | Fuel: %.1f / %.0f s | E: refill at fire"),
            Stamina, Capacity, Hint, bTorchLit ? TEXT("On") : TEXT("Off"), TorchFuel, TorchBurnTime));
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
    RemoveTorchInputMapping();
    bTorchLit = false;
    UpdateTorchVisuals();
    Super::UnPossessed();
}

void AMechanicsCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopSprint();
    RemoveStaminaDisplay();
    RemoveTorchInputMapping();
    OnInteractionTriggered.RemoveDynamic(this, &AMechanicsCharacter::RefillAtNearbyFire);
    Super::EndPlay(EndPlayReason);
}
