// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "riding/RidingTypes.h"
#include "riding/HorseThreatAwarenessComponent.h"
#include "HorseCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class URidingComponent;
class UCombatComponent;
class UHorseWeaponStashComponent;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorseSprintStateChanged, bool, bSprinting);

UCLASS(Blueprintable)
class CLIMBSYSTEM_API AHorseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHorseCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse|Stash")
	TObjectPtr<UHorseWeaponStashComponent> WeaponStashComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse|Awareness")
	TObjectPtr<UHorseThreatAwarenessComponent> ThreatAwarenessComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FName RiderAttachSocketName = TEXT("Rider_Socket");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FTransform LeftMountOffset = FTransform(FRotator::ZeroRotator, FVector(0.0f, -110.0f, 0.0f));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FTransform RightMountOffset = FTransform(FRotator::ZeroRotator, FVector(0.0f, 110.0f, 0.0f));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FTransform RearMountOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(-150.0f, 0.0f, 0.0f));


	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FVector LeftDismountOffset = FVector(0.0f, -180.0f, 35.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FVector RightDismountOffset = FVector(0.0f, 180.0f, 35.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Riding")
	FVector RearDismountOffset = FVector(-220.0f, 0.0f, 35.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement", meta = (ClampMin = "0.0"))
	float WalkSpeed = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement", meta = (ClampMin = "0.0"))
	float SprintSpeed = 850.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement", meta = (ClampMin = "0.0"))
	float ReverseSpeed = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement", meta = (ClampMin = "0.0"))
	float TurnRate = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement")
	bool bAllowReverseMovement = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Movement")
	bool bAllowStrafeMovement = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> DismountAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> NextWeaponAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> GuardAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> ParryAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> TargetLockAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> HideAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Input")
	TObjectPtr<UInputAction> WeaponWheelAction;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Horse|Riding")
	TObjectPtr<ACharacter> CurrentRider = nullptr;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> MountReservationOwner;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Horse|Riding")
	ERidingState RidingState = ERidingState::Unmounted;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Horse|Movement")
	bool bIsSprinting = false;

	UFUNCTION(BlueprintPure, Category = "Horse|Riding")
	bool CanAcceptRider() const;
	bool CanAcceptRiderFor(const AActor* Rider) const;
	bool TryReserveForRider(AActor* Rider);
	void ReleaseRiderReservation(AActor* Rider);
	AActor* GetReservedRider() const { return MountReservationOwner.Get(); }

	UFUNCTION(BlueprintPure, Category = "Horse|Riding")
	FTransform GetMountWorldTransform(EHorseMountDirection Direction) const;

	UFUNCTION(BlueprintPure, Category = "Horse|Riding")
	FTransform GetDismountWorldTransform(EHorseMountDirection Direction) const;

	UFUNCTION(BlueprintCallable, Category = "Horse|Riding")
	void SetCurrentRider(ACharacter* Rider);

	UFUNCTION(BlueprintCallable, Category = "Horse|Riding")
	void SetRidingState(ERidingState NewState);

	/** Sprint *request* (input held). The horse only actually sprints (bIsSprinting) while it is also moving forward
	 *  (works while aiming too). Passing false stops sprinting immediately. */
	UFUNCTION(BlueprintCallable, Category = "Horse|Movement")
	void SetSprinting(bool bEnable);

	/** Sets the speed target for an unpossessed horse driven by an AI rider. */
	void SetAIMovementSpeed(float Speed);

	UFUNCTION(BlueprintPure, Category = "Horse|Sprint")
	bool CanStartSprint() const;

	/** Fired when the horse actually starts/stops sprinting (for UI, audio, VFX). */
	UPROPERTY(BlueprintAssignable, Category = "Horse|Sprint")
	FHorseSprintStateChanged OnSprintStateChanged;

	// ---------------- Sprint settings (speeds: WalkSpeed / SprintSpeed above) ----------------

	/** How fast the max speed changes between walk/sprint/reverse (cm/s per second). Lower = slower gallop build-up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Sprint", meta = (ClampMin = "1.0"))
	float SpeedChangeRate = 500.0f;

	/** Turn rate multiplier at full sprint speed (blended in with speed). <1 = wider turns when galloping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Sprint", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SprintTurnRateScale = 0.55f;

	/** Extra camera FOV (degrees) at full sprint speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Sprint|Camera")
	float SprintFOVBoost = 8.0f;

	/** Extra spring-arm length at full sprint speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Sprint|Camera")
	float SprintArmLengthBoost = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Sprint|Camera", meta = (ClampMin = "0.0"))
	float SprintCameraInterpSpeed = 4.0f;

	void SetRiderInputActions(UInputAction* Move, UInputAction* Look, UInputAction* Sprint,
		UInputAction* Dismount, UInputAction* Attack, UInputAction* Aim, UInputAction* NextWeapon,
		UInputAction* Guard, UInputAction* Parry, UInputAction* TargetLock, UInputAction* Hide,
		UInputAction* InWeaponWheel);

	UFUNCTION(BlueprintPure, Category = "Horse|Movement")
	float GetCurrentHorseSpeed() const;

	// ---------------- Look follow: camera recenter + small forward momentum ----------------
	// Angle = signed yaw from the horse's facing to the controller (camera) yaw. Positive = looking right.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow")
	bool bEnableLookFollow = true;

	/** Smoothed look angle in degrees (old "RotationAngleDamp"). Also drives the horse's bone twist in the anim instance. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Horse|Movement|LookFollow")
	float LookAngleDamp = 0.0f;

	/** Current forward-momentum input, 0..1 (old "Acceleration"). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Horse|Movement|LookFollow")
	float ForwardMomentum = 0.0f;

	/** Interp speed of the look angle (old 12 * 3). Shared by camera recenter, momentum and the bone twist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow", meta = (ClampMin = "0.0"))
	float LookAngleInterpSpeed = 36.0f;

	/** Scales the smoothed angle (old "rotationDampMultiplier"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow")
	float LookAngleMultiplier = 1.0f;

	/** Angle (degrees) at which the camera recentering reaches full strength (old map range 50). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow", meta = (ClampMin = "1.0"))
	float LookAngleRange = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MaxLookAngle = 170.0f;

	// -- Camera recenter (while the horse is moving, the camera is eased toward the horse's heading) --

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Camera")
	bool bEnableCameraRecenter = true;

	/** Degrees per second of pull toward the horse's heading at full deflection. Old BP: 0.5 * 3 per tick @60fps = 90. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Camera", meta = (ClampMin = "0.0"))
	float CameraRecenterMaxSpeed = 90.0f;

	/** Camera is not recentered until the player has stopped giving look input for this long (sec). 0 = always recenter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Camera", meta = (ClampMin = "0.0"))
	float CameraRecenterIdleDelay = 0.25f;

	/** Recentering only happens above this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Camera", meta = (ClampMin = "0.0"))
	float MinSpeedForCameraRecenter = 5.0f;

	// -- Small forward momentum (horse starts walking/turning when you look off-axis without pressing move) --

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum")
	bool bEnableForwardMomentum = true;

	/** |LookAngleDamp| must exceed this (degrees) to start moving; it keeps moving until it drops below half of it (avoids stutter at the edge). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum", meta = (ClampMin = "0.0"))
	float MomentumAngleThreshold = 5.0f;

	/** How fast the momentum ramps up to 1. (The old BP used 1, but there the horse kept its heading; here it turns toward the camera, so it needs to ramp faster to actually step.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum", meta = (ClampMin = "0.0"))
	float MomentumInterpSpeed = 3.0f;

	/** How fast the momentum fades back to 0 when the conditions stop being met. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum", meta = (ClampMin = "0.0"))
	float MomentumReleaseSpeed = 4.0f;

	/** Multiplies the movement input (1 = same as the Blueprint, which passed Acceleration directly). Lower for a gentler walk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MomentumInputScale = 1.0f;

	/** While momentum is active the horse turns toward the camera at TurnRate * this. Lower = wider arc, longer walk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|LookFollow|Momentum", meta = (ClampMin = "0.0"))
	float MomentumTurnRateScale = 0.35f;

	/** Forward movement generated by left/right steering input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|Turning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SideTurnMoveInputScale = 0.65f;

	/** Mouse input steers the horse only while it is already moving. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Movement|Turning", meta = (ClampMin = "0.0"))
	float CameraSteerInputGracePeriod = 0.18f;

	// ---------------- Look input limits (replaces the Blueprint's mouse clamp functions) ----------------

	/** Clamp the horizontal look input per frame (old BP: -2..2). Prevents the camera from whipping around on fast flicks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits")
	bool bClampLookYawInput = true;

	/** Max |yaw input| per frame, measured at 60 fps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (ClampMin = "0.0", EditCondition = "bClampLookYawInput"))
	float MaxLookYawInput = 2.0f;

	/** Make the clamp frame-rate independent (the limit scales with frame time, so it is the same turn speed at 30 or 240 fps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (EditCondition = "bClampLookYawInput"))
	bool bScaleLookClampByFrameTime = true;

	/** Multiplies the (clamped) yaw input. The old BP used its frame-rate multiplier (3) here. 1 = keep the current sensitivity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (ClampMin = "0.0"))
	float LookYawMultiplier = 1.0f;

	/** Multiplies the pitch input (sign is unchanged from the existing look input). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (ClampMin = "0.0"))
	float LookPitchMultiplier = 1.0f;

	/** Limit camera pitch while riding. Restored to the previous limits on dismount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits")
	bool bLimitLookPitch = true;

	/** Lowest pitch (looking down), degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (ClampMin = "-89.0", ClampMax = "0.0", EditCondition = "bLimitLookPitch"))
	float LookPitchMin = -60.0f;

	/** Highest pitch (looking up), degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Camera|LookLimits", meta = (ClampMin = "0.0", ClampMax = "89.0", EditCondition = "bLimitLookPitch"))
	float LookPitchMax = 30.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintEnded(const FInputActionValue& Value);
	void OnDismount(const FInputActionValue& Value);
	void OnAttackStarted(const FInputActionValue& Value);
	void OnAttackReleased(const FInputActionValue& Value);
	void OnNextWeapon(const FInputActionValue& Value);
	void OnGuardStarted(const FInputActionValue& Value);
	void OnGuardEnded(const FInputActionValue& Value);
	void OnParry(const FInputActionValue& Value);
	void OnTargetLock(const FInputActionValue& Value);
	void OnHideStarted(const FInputActionValue& Value);
	void OnHideEnded(const FInputActionValue& Value);
	void OnWeaponWheelStarted(const FInputActionValue& Value);
	void OnWeaponWheelEnded(const FInputActionValue& Value);

private:
	void UpdateLookAngle(float DeltaSeconds);
	void RecenterCameraToHorse(float DeltaSeconds);
	void SteerMovingHorseFromLook(float DeltaSeconds);
	void AddSmallForwardMomentum(float DeltaSeconds);
	bool IsLookFollowSuppressed() const;

	void UpdateSprint(float DeltaSeconds);
	void UpdateMaxSpeed(float DeltaSeconds);
	void UpdateSprintCamera(float DeltaSeconds);
	void StopSprint();
	float GetEffectiveTurnRate() const;

	bool bSprintRequested = false;
	uint64 LastForwardInputFrame = 0;
	float TargetMaxSpeed = 450.0f;
	float SprintCameraAlpha = 0.0f;
	float BaseCameraFOV = 90.0f;
	float BaseArmLength = 420.0f;
	void ApplyLookPitchLimits(bool bApply);

	TWeakObjectPtr<class APlayerCameraManager> LimitedCameraManager;
	float SavedViewPitchMin = -89.9f;
	float SavedViewPitchMax = 89.9f;

	float RawLookAngle = 0.0f;
	uint64 LastMoveInputFrame = 0;
	float LastLookInputTime = -1000.0f;
	bool bMomentumActive = false;

	TWeakObjectPtr<UCombatComponent> RiderCombatComponent;
	void OnAttackCanceled(const FInputActionValue& Value);
	void OnAimStarted(const FInputActionValue& Value);
	void OnAimEnded(const FInputActionValue& Value);
};
