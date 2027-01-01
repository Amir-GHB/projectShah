// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "riding/HorseAnimInstance.h"
#include "riding/HorseCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UHorseAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	CachedHorse = Cast<AHorseCharacter>(TryGetPawnOwner());
}

void UHorseAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	AHorseCharacter* Horse = CachedHorse.Get();
	if (!IsValid(Horse))
	{
		CachedHorse = Cast<AHorseCharacter>(TryGetPawnOwner());
		Horse = CachedHorse.Get();
	}
	if (!IsValid(Horse) || !Horse->GetMesh())
	{
		GroundSpeed = ForwardSpeed = TurnAlpha = 0.0f;
		bIsMoving = bIsSprinting = bSideStack = bIsAccelerating = false;
		Acceleration = 0.0f;
		FrontLegIKAlpha = BackLegIKAlpha = 0.0f;
		UpdateLookRotation(nullptr, DeltaSeconds);
		return;
	}

	const FVector Velocity = Horse->GetVelocity();
	GroundSpeed = Velocity.Size2D();
	ForwardSpeed = FVector::DotProduct(Velocity, Horse->GetActorForwardVector());
	bIsMoving = GroundSpeed > 5.0f;
	bIsSprinting = Horse->bIsSprinting;
	if (const UCharacterMovementComponent* Movement = Horse->GetCharacterMovement())
	{
		Acceleration = Movement->GetCurrentAcceleration().Size2D();
		bIsAccelerating = Acceleration > 5.0f;
	}

	float YawError = 0.0f;
	if (AController* Controller = Horse->GetController())
	{
		YawError = FMath::FindDeltaAngleDegrees(Horse->GetActorRotation().Yaw, Controller->GetControlRotation().Yaw);
	}
	TurnAlpha = FMath::Clamp(YawError / 75.0f, -1.0f, 1.0f);
	bSideStack = GroundSpeed < 15.0f && FMath::Abs(YawError) > 12.0f;

	const float Turn = TurnAlpha;
	UpdateLookRotation(Horse, DeltaSeconds);
	LeftLegRotation = FRotator(0.0f, -FMath::Max(0.0f, Turn) * 7.0f, 0.0f);
	RightLegRotation = FRotator(0.0f, FMath::Max(0.0f, -Turn) * 7.0f, 0.0f);
	TiltRotation = FRotator(0.0f, 0.0f, -Turn * 9.0f);

	const bool bGrounded = Horse->GetCharacterMovement() && !Horse->GetCharacterMovement()->IsFalling();
	const USkeletalMeshComponent* HorseMesh = Horse->GetMesh();
	const bool bFrontBonesValid = HorseMesh->GetBoneIndex(FrontLeftFootBone) != INDEX_NONE
		&& HorseMesh->GetBoneIndex(FrontRightFootBone) != INDEX_NONE;
	const bool bBackBonesValid = HorseMesh->GetBoneIndex(BackLeftFootBone) != INDEX_NONE
		&& HorseMesh->GetBoneIndex(BackRightFootBone) != INDEX_NONE;

	if (bGrounded && bFrontBonesValid)
	{
		UpdateFootIK(DeltaSeconds, FrontLeftFootBone, FrontLeftIK, FrontLeftIKTarget);
		UpdateFootIK(DeltaSeconds, FrontRightFootBone, FrontRightIK, FrontRightIKTarget);
	}
	if (bGrounded && bBackBonesValid)
	{
		UpdateFootIK(DeltaSeconds, BackLeftFootBone, BackLeftIK, BackLeftIKTarget);
		UpdateFootIK(DeltaSeconds, BackRightFootBone, BackRightIK, BackRightIKTarget);
	}
	FrontLegIKAlpha = FMath::FInterpTo(FrontLegIKAlpha,
		(bGrounded && bFrontBonesValid) ? 1.0f : 0.0f, DeltaSeconds, IKInterpSpeed);
	BackLegIKAlpha = FMath::FInterpTo(BackLegIKAlpha,
		(bGrounded && bBackBonesValid) ? 1.0f : 0.0f, DeltaSeconds, IKInterpSpeed);
}

float UHorseAnimInstance::FindRotationAngle(const AHorseCharacter* Horse, bool& bHasLookDirection) const
{
	bHasLookDirection = false;
	float LookYaw = 0.0f;

	if (IsValid(HorseTarget) && Horse->GetMesh())
	{
		// Same as BP: look-at from horse mesh to target.
		const FVector ToTarget = HorseTarget->GetActorLocation() - Horse->GetMesh()->GetComponentLocation();
		if (!ToTarget.IsNearlyZero())
		{
			LookYaw = ToTarget.Rotation().Yaw;
			bHasLookDirection = true;
		}
	}
	else if (const AController* Controller = Horse->GetController())
	{
		// The camera/control yaw is where the old "horsetarget" effectively pointed.
		LookYaw = Controller->GetControlRotation().Yaw;
		bHasLookDirection = true;
	}

	if (!bHasLookDirection) return 0.0f;

	// Delta(Rotator).Z, normalized to [-180,180], then clamped.
	const float Delta = FMath::FindDeltaAngleDegrees(Horse->GetActorRotation().Yaw, LookYaw);
	return FMath::Clamp(Delta, -MaxLookAngle, MaxLookAngle);
}

void UHorseAnimInstance::UpdateLookRotation(const AHorseCharacter* Horse, float DeltaSeconds)
{
	if (bEnableLookRotation && IsValid(Horse) && IsValid(HorseTarget))
	{
		// Explicit target actor: smooth here (old BP behaviour).
		bool bHasLook = false;
		const float TargetAngle = FindRotationAngle(Horse, bHasLook);
		RotationAngleDamp = FMath::FInterpTo(RotationAngleDamp, TargetAngle, DeltaSeconds,
			RotationInterpSpeed * FrameRateMultiplier);
	}
	else if (bEnableLookRotation && IsValid(Horse))
	{
		// Single source of truth: the character's smoothed camera-vs-horse angle (shared with camera/momentum).
		RotationAngleDamp = Horse->LookAngleDamp;
	}
	else
	{
		RotationAngleDamp = FMath::FInterpTo(RotationAngleDamp, 0.0f, DeltaSeconds,
			RotationInterpSpeed * FrameRateMultiplier);
	}
	RotationAngle = RotationAngleDamp * RotationDampMultiplier;

	// Map Range: +Range -> 0, -Range -> 1 (clamped). Kept for debugging / Blueprint use.
	RotationAlpha = FMath::GetMappedRangeValueClamped(
		FVector2D(AngleRange, -AngleRange), FVector2D(0.0f, 1.0f), RotationAngle);

	// Each bone chases the angle with its own spring (lazy, staggered follow), then does the same
	// Lerp(+Max, -Max, Alpha) as the Blueprint, using its own lagged angle.
	auto MakeTwist = [this](float MaxYaw, float BoneAngle)
	{
		const float Alpha = FMath::GetMappedRangeValueClamped(
			FVector2D(AngleRange, -AngleRange), FVector2D(0.0f, 1.0f), BoneAngle);
		const float Angle = FMath::Lerp(MaxYaw, -MaxYaw, Alpha);
		switch (TwistAxis)
		{
		case EHorseTwistAxis::Pitch: return FRotator(Angle, 0.0f, 0.0f);
		case EHorseTwistAxis::Roll:  return FRotator(0.0f, 0.0f, Angle);
		default:                     return FRotator(0.0f, Angle, 0.0f);
		}
	};
	NeckRotation  = MakeTwist(NeckMaxYaw,  StepLazy(NeckLazy,  RotationAngle, DeltaSeconds, NeckFollowScale));
	HeadRotation  = MakeTwist(HeadMaxYaw,  StepLazy(HeadLazy,  RotationAngle, DeltaSeconds, HeadFollowScale));
	ChestRotation = MakeTwist(ChestMaxYaw, StepLazy(ChestLazy, RotationAngle, DeltaSeconds, ChestFollowScale));
	SpineRotation = MakeTwist(SpineMaxYaw, StepLazy(SpineLazy, RotationAngle, DeltaSeconds, SpineFollowScale));
	HipRotation   = MakeTwist(HipMaxYaw,   StepLazy(HipLazy,   RotationAngle, DeltaSeconds, HipFollowScale));
}

float UHorseAnimInstance::StepLazy(FLazyAngle& State, float Target, float DeltaSeconds, float FrequencyScale) const
{
	if (!bEnableLazyFollow)
	{
		State.Value = Target;
		State.Velocity = 0.0f;
		return State.Value;
	}
	if (DeltaSeconds <= KINDA_SMALL_NUMBER) return State.Value;

	// Damped spring (semi-implicit Euler, sub-stepped so hitches can't blow it up).
	const float Omega = 2.0f * PI * FMath::Max(0.05f, FollowFrequency * FrequencyScale);
	const float Zeta = FollowDampingRatio;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds * 120.0f), 1, 8);
	const float H = FMath::Min(DeltaSeconds, 0.1f) / Steps;
	for (int32 i = 0; i < Steps; ++i)
	{
		const float Accel = Omega * Omega * (Target - State.Value) - 2.0f * Zeta * Omega * State.Velocity;
		State.Velocity += Accel * H;
		State.Value += State.Velocity * H;
	}
	return State.Value;
}

void UHorseAnimInstance::UpdateFootIK(float DeltaSeconds, FName BoneName, FVector& CurrentOffset, FVector& TargetOffset)
{
	AHorseCharacter* Horse = CachedHorse.Get();
	if (!IsValid(Horse) || !Horse->GetMesh() || BoneName.IsNone()) return;

	USkeletalMeshComponent* Mesh = Horse->GetMesh();
	if (Mesh->GetBoneIndex(BoneName) == INDEX_NONE) return;

	const FVector FootLocation = Mesh->GetBoneLocation(BoneName);
	FVector TargetWorldLocation = FootLocation;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorseFootIK), false, Horse);
	const FVector Start = FootLocation + FVector::UpVector * IKTraceUp;
	const FVector End = FootLocation - FVector::UpVector * IKTraceDown;
	if (Horse->GetWorld() && Horse->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.bBlockingHit)
	{
		TargetWorldLocation.Z = Hit.ImpactPoint.Z;
	}

	// The Two Bone IK nodes should consume these values in Component Space.
	TargetOffset = Mesh->GetComponentTransform().InverseTransformPosition(TargetWorldLocation);
	CurrentOffset = FMath::VInterpTo(CurrentOffset, TargetOffset, DeltaSeconds, IKInterpSpeed);
}
