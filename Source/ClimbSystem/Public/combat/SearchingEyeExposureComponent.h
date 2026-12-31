// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SearchingEyeExposureComponent.generated.h"

class ASearchingEye;
class ACharacter;
class UCharacterMovementComponent;
class UDamageHandlerComponent;
class APlayerController;
class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSearchingEyeCaught, ASearchingEye*, Eye);

/**
 * Temporarily immobilizes a character and applies periodic damage when a Searching Eye catches them.
 * Added automatically to ACombatCharacterBase.
 */
UCLASS(ClassGroup=(Stealth), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API USearchingEyeExposureComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USearchingEyeExposureComponent();

	UFUNCTION(BlueprintCallable, Category="Stealth|Searching Eye")
	bool BeginCaughtSequence(ASearchingEye* SourceEye, float Duration, float DamagePerTick, float DamageInterval);

	UFUNCTION(BlueprintCallable, Category="Stealth|Searching Eye")
	void CancelCaughtSequence();

	UFUNCTION(BlueprintPure, Category="Stealth|Searching Eye")
	bool IsCaught() const { return bIsCaught; }

	bool IsCaughtBy(const ASearchingEye* Eye) const { return bIsCaught && ActiveSourceEye == Eye; }

	UPROPERTY(BlueprintAssignable, Category="Stealth|Searching Eye")
	FOnSearchingEyeCaught OnCaughtStarted;

	UPROPERTY(BlueprintAssignable, Category="Stealth|Searching Eye")
	FOnSearchingEyeCaught OnCaughtEnded;

	UPROPERTY(Transient, BlueprintReadOnly, Category="Stealth|Searching Eye")
	float RemainingCaptureTime = 0.0f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FLockedMovement
	{
		TWeakObjectPtr<ACharacter> Character;
		TEnumAsByte<EMovementMode> Mode = MOVE_Walking;
		uint8 CustomMode = 0;
	};

	UPROPERTY(Transient)
	TObjectPtr<ASearchingEye> ActiveSourceEye = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UDamageHandlerComponent> CachedDamageHandler = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage = nullptr;

	TWeakObjectPtr<APlayerController> InputLockedController;
	TArray<FLockedMovement> LockedMovements;

	bool bIsCaught = false;
	float ImmuneUntilTime = 0.0f;
	float ImmunityDuration = 0.0f;
	float DamagePerTick = 0.0f;
	float DamageIntervalSeconds = 0.35f;
	float TimeUntilNextDamage = 0.0f;

	void LockMovement(ACharacter* Character);
	void RestoreMovement();
	void SetCombatLocked(bool bLocked);
	void PlayCaughtMontage();
	void ApplyExposureDamage();
	void EndCaughtSequence();
};
