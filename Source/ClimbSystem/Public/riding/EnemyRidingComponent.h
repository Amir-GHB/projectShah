// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "riding/RidingTypes.h"
#include "EnemyRidingComponent.generated.h"

class AEnemyCharacter;
class AHorseCharacter;
class AActor;
class UAnimMontage;

/** AI-only riding flow. The enemy remains possessed; movement is forwarded to its horse. */
UCLASS(ClassGroup=(Riding), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UEnemyRidingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnemyRidingComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Enemy|Riding")
	ERidingState RidingState = ERidingState::Unmounted;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Enemy|Riding")
	EHorseMountDirection MountDirection = EHorseMountDirection::None;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Enemy|Riding")
	TObjectPtr<AHorseCharacter> CurrentHorse = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting", meta=(ClampMin="100.0"))
	float HorseSearchRadius = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting", meta=(ClampMin="50.0"))
	float MountStartDistance = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting", meta=(ClampMin="0.05"))
	float MountTransitionDuration = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting", meta=(ClampMin="1.0"))
	float HorseReservationTimeout = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting")
	TObjectPtr<UAnimMontage> MountLeftMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting")
	TObjectPtr<UAnimMontage> MountRightMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Mounting")
	TObjectPtr<UAnimMontage> MountRearMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Movement", meta=(ClampMin="0.0"))
	float MountedWalkSpeed = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Movement", meta=(ClampMin="0.0"))
	float MountedTurnRate = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Riding|Movement", meta=(ClampMin="0.0"))
	float MountedStopDistance = 210.0f;

	UFUNCTION(BlueprintPure, Category="Enemy|Riding")
	bool IsMounted() const { return RidingState == ERidingState::Mounted && IsValid(CurrentHorse); }

	UFUNCTION(BlueprintPure, Category="Enemy|Riding")
	AHorseCharacter* GetCurrentHorse() const { return CurrentHorse; }

	/** Drives the horse toward a combat approach point. Returns true once within StopDistance. */
	bool DriveHorseTowardLocation(const FVector& Location, float StopDistance, float DeltaTime);
	void StopHorse();
	void ReleaseHorse(bool bDetachRider = true, bool bRestoreMovement = true);

private:
	TWeakObjectPtr<AEnemyCharacter> Enemy;
	FTransform TransitionStart = FTransform::Identity;
	FTransform TransitionTarget = FTransform::Identity;
	float TransitionElapsed = 0.0f;
	float LastSearchTime = -1000.0f;
	float LastMoveRequestTime = -1000.0f;
	float ReservationStartTime = -1000.0f;
	FVector LastMoveGoal = FVector::ZeroVector;
	ECollisionEnabled::Type PreviousCapsuleCollision = ECollisionEnabled::QueryAndPhysics;
	bool bTransitioning = false;
	bool bPreviousUseControllerRotationYaw = false;
	bool bHasCapturedRiderRotationSetting = false;
	bool bPausedBrainForMount = false;

	void SearchAndApproachHorse();
	void BeginMount(AHorseCharacter* Horse, EHorseMountDirection Direction);
	void FinishMount();
	FVector GetMountApproachLocation(const AHorseCharacter* Horse, EHorseMountDirection Direction) const;
};
