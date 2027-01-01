// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "HorseAnimInstance.generated.h"

class AHorseCharacter;

UENUM(BlueprintType)
enum class EHorseTwistAxis : uint8
{
	Yaw   UMETA(DisplayName = "Yaw (Z) - use with Component Space"),
	Pitch UMETA(DisplayName = "Pitch (Y)"),
	Roll  UMETA(DisplayName = "Roll (X)")
};

UCLASS(Transient, Blueprintable, BlueprintType)
class CLIMBSYSTEM_API UHorseAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	float GroundSpeed = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	float ForwardSpeed = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	float TurnAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	bool bIsAccelerating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	float Acceleration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	bool bIsSprinting = false;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
	bool bSideStack = false;

	// ---- Look-driven body twist (feeds Transform (Modify) Bone nodes) ----
	// Neck:   Transform (Modify) Bone on "neck"            -> Rotation = NeckRotation
	// Head:   Transform (Modify) Bone on the head bone     -> Rotation = HeadRotation
	// Chest:  Transform (Modify) Bone on "Spine1_M"        -> Rotation = ChestRotation
	// Spine:  Transform (Modify) Bone on "Spine_M"         -> Rotation = SpineRotation
	// Hips:   Transform (Modify) Bone on "Hip_R" and "Hip_L" -> Rotation = HipRotation
	// Rotation Mode: Add to Existing, Space: COMPONENT SPACE (yaw then turns around the horse's vertical axis,
	// independent of bone orientation). If you must use Bone Space, set TwistAxis to the bone's local axis that
	// points up/down along the horse (try Pitch, then Roll) - it can differ per rig.
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator NeckRotation = FRotator::ZeroRotator;

	/** Head follow rotation. Apply to the head bone after the neck in the AnimBP. */
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator HeadRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator ChestRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator SpineRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator HipRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator LeftLegRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator RightLegRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	FRotator TiltRotation = FRotator::ZeroRotator;

	/** Smoothed (interpolated) yaw difference between horse and look direction, degrees. */
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	float RotationAngleDamp = 0.0f;

	/** RotationAngleDamp * RotationDampMultiplier. */
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	float RotationAngle = 0.0f;

	/** 0..1 lerp alpha shared by neck/chest/spine/hips. 0.5 = neutral. */
	UPROPERTY(BlueprintReadOnly, Category = "Horse|Body")
	float RotationAlpha = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	bool bEnableLookRotation = true;

	/** Optional. If set, look direction = from horse mesh towards this actor (old "HorseTarget"). If null, the controller's control yaw is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	TObjectPtr<AActor> HorseTarget = nullptr;

	/** Which rotator component carries the twist. Leave on Yaw for Component Space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	EHorseTwistAxis TwistAxis = EHorseTwistAxis::Yaw;

	/** Max yaw twist (degrees) at full deflection. Negate a value to flip that bone's direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float HipMaxYaw = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float SpineMaxYaw = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float ChestMaxYaw = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float NeckMaxYaw = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float HeadMaxYaw = 35.0f;

	/** Angle (degrees) at which the twist reaches its max (the old Map Range 50 -> -50). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look", meta = (ClampMin = "1.0"))
	float AngleRange = 50.0f;

	/** Scales the smoothed angle before mapping (old "rotationDampMultiplier"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look")
	float RotationDampMultiplier = 1.0f;

	/** Only used when HorseTarget is set. Otherwise the angle comes from AHorseCharacter::LookAngleDamp (LookAngleInterpSpeed). Effective speed = RotationInterpSpeed * FrameRateMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look", meta = (ClampMin = "0.0"))
	float RotationInterpSpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look", meta = (ClampMin = "0.0"))
	float FrameRateMultiplier = 3.0f;

	/** Lazy follow: each bone chases the look angle through its own spring, so the body trails the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy")
	bool bEnableLazyFollow = true;

	/** Base follow speed in Hz of the NECK (the quickest bone). Lower = lazier. ~1.0 very lazy, ~2.5 lively. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float FollowFrequency = 1.6f;

	/** 1 = smooth, no overshoot. 0.6-0.8 = a little soft overshoot/settle (more organic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float FollowDampingRatio = 0.8f;

	/** Per-bone multipliers on FollowFrequency. Smaller = that bone lags more, so motion ripples neck -> chest -> spine -> hips. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float NeckFollowScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float HeadFollowScale = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float ChestFollowScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float SpineFollowScale = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look|Lazy", meta = (ClampMin = "0.05"))
	float HipFollowScale = 0.5f;

	/** Raw angle is clamped to +/- this before interpolation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Body|Look", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MaxLookAngle = 170.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	FVector FrontLeftIK = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	FVector FrontRightIK = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	FVector BackLeftIK = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	FVector BackRightIK = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	float FrontLegIKAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Horse|IK")
	float BackLegIKAlpha = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK")
	FName FrontLeftFootBone = TEXT("ik_foot_front_l");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK")
	FName FrontRightFootBone = TEXT("ik_foot_front_r");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK")
	FName BackLeftFootBone = TEXT("ik_foot_back_l");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK")
	FName BackRightFootBone = TEXT("ik_foot_back_r");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK", meta = (ClampMin = "0.0"))
	float IKTraceUp = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK", meta = (ClampMin = "0.0"))
	float IKTraceDown = 90.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|IK", meta = (ClampMin = "0.0"))
	float IKInterpSpeed = 12.0f;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	struct FLazyAngle { float Value = 0.0f; float Velocity = 0.0f; };
	FLazyAngle NeckLazy, HeadLazy, ChestLazy, SpineLazy, HipLazy;
	float StepLazy(FLazyAngle& State, float Target, float DeltaSeconds, float FrequencyScale) const;

	TWeakObjectPtr<AHorseCharacter> CachedHorse;
	FVector FrontLeftIKTarget = FVector::ZeroVector;
	FVector FrontRightIKTarget = FVector::ZeroVector;
	FVector BackLeftIKTarget = FVector::ZeroVector;
	FVector BackRightIKTarget = FVector::ZeroVector;

	/** Signed yaw (deg) from the horse's facing to the look direction, clamped to +/-MaxLookAngle. */
	float FindRotationAngle(const AHorseCharacter* Horse, bool& bHasLookDirection) const;
	void UpdateLookRotation(const AHorseCharacter* Horse, float DeltaSeconds);

	void UpdateFootIK(float DeltaSeconds, FName BoneName, FVector& CurrentOffset, FVector& TargetOffset);
};
