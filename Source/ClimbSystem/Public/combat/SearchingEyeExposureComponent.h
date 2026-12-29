// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "SearchingEyeExposureComponent.generated.h"

class ASearchingEye;
class ACharacter;
class UCharacterMovementComponent;
class UDamageHandlerComponent;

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

	UPROPERTY(BlueprintAssignable, Category="Stealth|Searching Eye")
	FOnSearchingEyeCaught OnCaughtStarted;

	UPROPERTY(BlueprintAssignable, Category="Stealth|Searching Eye")
	FOnSearchingEyeCaught OnCaughtEnded;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ASearchingEye> ActiveSourceEye = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> CachedMovementComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UDamageHandlerComponent> CachedDamageHandler = nullptr;

	FTimerHandle CaptureTimer;
	FTimerHandle DamageTimer;

	TEnumAsByte<EMovementMode> PreviousMovementMode = MOVE_Walking;
	uint8 PreviousCustomMovementMode = 0;
	bool bIsCaught = false;
	float DamagePerTick = 0.0f;

	void ApplyExposureDamage();
	void EndCaughtSequence();
};
