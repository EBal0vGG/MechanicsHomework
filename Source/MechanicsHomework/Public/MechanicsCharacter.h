#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MechanicsCharacter.generated.h"

class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputComponent;
class UInputMappingContext;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInteractionTriggered);

/**
 * Extra mechanics for the Blueprint Third Person Template.
 * Keep the template's movement, jump, camera and mapping-context setup in its Blueprint.
 */
UCLASS()
class MECHANICSHOMEWORK_API AMechanicsCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMechanicsCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void UnPossessed() override;

    bool IsIlluminatedByTorch(const FVector& Target, const AActor* TargetActor = nullptr) const;

    /** Bind a Blueprint event to this delegate to print "Interaction triggered!". */
    UPROPERTY(BlueprintAssignable, Category = "Mechanics|Interaction")
    FOnInteractionTriggered OnInteractionTriggered;

    /** The actual sprint state, including the forced stop when stamina reaches zero. */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Mechanics|Sprint")
    bool bIsSprinting = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Mechanics|Stamina")
    float Stamina = 100.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Stamina",
        meta = (ClampMin = "1.0", UIMin = "1.0"))
    float MaxStamina = 100.0f;

    /** Assign IA_Sprint, a Boolean Input Action mapped to Left Shift in the template context. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Input")
    TObjectPtr<UInputAction> SprintAction = nullptr;

    /** Assign IA_Interact, a Boolean Input Action mapped to E in the template context. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Input")
    TObjectPtr<UInputAction> InteractAction = nullptr;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Multiplies the template's actual MaxWalkSpeed instead of replacing its default. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Sprint",
        meta = (ClampMin = "1.0", UIMin = "1.0"))
    float SprintSpeedMultiplier = 1.8f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Stamina",
        meta = (ClampMin = "0.0", UIMin = "0.0"))
    float StaminaDrainPerSecond = 25.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics|Stamina",
        meta = (ClampMin = "0.0", UIMin = "0.0"))
    float StaminaRecoveryPerSecond = 20.0f;

private:
    void StartSprint();
    void StopSprint();
    void Interact();
    void SetSprinting(bool bEnabled);
    void UpdateStaminaDisplay();
    void RemoveStaminaDisplay();
    uint64 GetStaminaMessageKey() const;

    void RemoveTorchInputMapping();
    void ToggleTorch();
    void UpdateTorchVisuals();

    UFUNCTION()
    void RefillAtNearbyFire();

    UPROPERTY(VisibleAnywhere, Category = "Mechanics|Torch")
    TObjectPtr<UStaticMeshComponent> TorchHandle;

    UPROPERTY(VisibleAnywhere, Category = "Mechanics|Torch")
    TObjectPtr<UStaticMeshComponent> TorchTip;

    UPROPERTY(VisibleAnywhere, Category = "Mechanics|Torch")
    TObjectPtr<UPointLightComponent> TorchLight;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> TorchFlameMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TorchFlame;

    UPROPERTY(Transient)
    TObjectPtr<UInputAction> ToggleTorchAction;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> TorchMappingContext;

    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> TorchInputSubsystem;
    float TorchFuel = 0.0f;
    bool bTorchLit = false;

    // Deliberately stays true after exhaustion: release Shift before recovering/restarting.
    bool bSprintHeld = false;
    bool bHasCapturedWalkSpeed = false;
    bool bStaminaDisplayVisible = false;
    float WalkSpeed = 0.0f;
};
