// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "riding/HorseCharacter.h"
#include "riding/HorseWeaponStashComponent.h"
#include "riding/HorseThreatAwarenessComponent.h"
#include "riding/RidingComponent.h"
#include "combat/CombatComponent.h"
#include "combat/CombatCharacterBase.h"
#include "combat/CombatTypes.h"
#include "combat/CombatTargetingComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SphereComponent.h"

AHorseCharacter::AHorseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	WeaponStashComponent = CreateDefaultSubobject<UHorseWeaponStashComponent>(TEXT("WeaponStashComponent"));
	ThreatAwarenessComponent = CreateDefaultSubobject<UHorseThreatAwarenessComponent>(TEXT("ThreatAwarenessComponent"));
	ThreatAwarenessComponent->DetectionSphere->SetupAttachment(RootComponent);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("HorseCameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 420.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 8.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("HorseFollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
		Movement->MaxAcceleration = 900.0f;
		Movement->BrakingDecelerationWalking = 500.0f;
		Movement->bOrientRotationToMovement = false;
		Movement->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
		Movement->MaxWalkSpeedCrouched = 0.0f;
	}
}

void AHorseCharacter::BeginPlay()
{
	Super::BeginPlay();
	TargetMaxSpeed = WalkSpeed;
	if (FollowCamera) BaseCameraFOV = FollowCamera->FieldOfView;
	if (CameraBoom) BaseArmLength = CameraBoom->TargetArmLength;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
		Movement->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
	}
}

void AHorseCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ApplyLookPitchLimits(false);
	Super::EndPlay(EndPlayReason);
}

void AHorseCharacter::UnPossessed()
{
	// Hand the camera limits back before the controller goes to the rider.
	ApplyLookPitchLimits(false);
	Super::UnPossessed();
}

void AHorseCharacter::ApplyLookPitchLimits(bool bApply)
{
	if (bApply)
	{
		if (!bLimitLookPitch)
		{
			ApplyLookPitchLimits(false);
			return;
		}
		const APlayerController* PC = Cast<APlayerController>(Controller);
		APlayerCameraManager* Manager = PC ? PC->PlayerCameraManager.Get() : nullptr;
		if (!Manager) return;

		if (LimitedCameraManager.Get() != Manager)
		{
			ApplyLookPitchLimits(false); // restore any previous manager first
			SavedViewPitchMin = Manager->ViewPitchMin;
			SavedViewPitchMax = Manager->ViewPitchMax;
			LimitedCameraManager = Manager;
		}
		// Kept in sync every frame so edits to LookPitchMin/Max in the editor/BP take effect live.
		Manager->ViewPitchMin = LookPitchMin;
		Manager->ViewPitchMax = LookPitchMax;
	}
	else if (APlayerCameraManager* Manager = LimitedCameraManager.Get())
	{
		Manager->ViewPitchMin = SavedViewPitchMin;
		Manager->ViewPitchMax = SavedViewPitchMax;
		LimitedCameraManager.Reset();
	}
}

void AHorseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Enhanced) return;

	if (MoveAction) Enhanced->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHorseCharacter::OnMove);
	if (LookAction) Enhanced->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHorseCharacter::OnLook);
	if (SprintAction)
	{
		Enhanced->BindAction(SprintAction, ETriggerEvent::Started, this, &AHorseCharacter::OnSprintStarted);
		Enhanced->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnSprintEnded);
		Enhanced->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnSprintEnded);
	}
	if (DismountAction) Enhanced->BindAction(DismountAction, ETriggerEvent::Started, this, &AHorseCharacter::OnDismount);
	if (AttackAction)
	{
		Enhanced->BindAction(AttackAction, ETriggerEvent::Started, this, &AHorseCharacter::OnAttackStarted);
		Enhanced->BindAction(AttackAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnAttackReleased);
		Enhanced->BindAction(AttackAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnAttackCanceled);
	}
	if (AimAction)
	{
		Enhanced->BindAction(AimAction, ETriggerEvent::Started, this, &AHorseCharacter::OnAimStarted);
		Enhanced->BindAction(AimAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnAimEnded);
		Enhanced->BindAction(AimAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnAimEnded);
	}
	if (NextWeaponAction) Enhanced->BindAction(NextWeaponAction, ETriggerEvent::Started, this, &AHorseCharacter::OnNextWeapon);
	if (ParryAction) Enhanced->BindAction(ParryAction, ETriggerEvent::Started, this, &AHorseCharacter::OnParry);
	if (TargetLockAction) Enhanced->BindAction(TargetLockAction, ETriggerEvent::Started, this, &AHorseCharacter::OnTargetLock);
	if (HideAction)
	{
		Enhanced->BindAction(HideAction, ETriggerEvent::Started, this, &AHorseCharacter::OnHideStarted);
		Enhanced->BindAction(HideAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnHideEnded);
		Enhanced->BindAction(HideAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnHideEnded);
	}
	if (GuardAction)
	{
		Enhanced->BindAction(GuardAction, ETriggerEvent::Started, this, &AHorseCharacter::OnGuardStarted);
		Enhanced->BindAction(GuardAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnGuardEnded);
		Enhanced->BindAction(GuardAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnGuardEnded);
	}
	if (WeaponWheelAction)
	{
		Enhanced->BindAction(WeaponWheelAction, ETriggerEvent::Started, this, &AHorseCharacter::OnWeaponWheelStarted);
		Enhanced->BindAction(WeaponWheelAction, ETriggerEvent::Completed, this, &AHorseCharacter::OnWeaponWheelEnded);
		Enhanced->BindAction(WeaponWheelAction, ETriggerEvent::Canceled, this, &AHorseCharacter::OnWeaponWheelEnded);
	}
}

bool AHorseCharacter::CanAcceptRider() const
{
	return CanAcceptRiderFor(nullptr);
}

bool AHorseCharacter::CanAcceptRiderFor(const AActor* Rider) const
{
	const AActor* ReservedBy = MountReservationOwner.Get();
	return IsValid(this) && !IsValid(CurrentRider) && RidingState == ERidingState::Unmounted
		&& (!IsValid(ReservedBy) || ReservedBy == Rider);
}

bool AHorseCharacter::TryReserveForRider(AActor* Rider)
{
	if (!IsValid(Rider) || !CanAcceptRiderFor(Rider)) return false;
	MountReservationOwner = Rider;
	return true;
}

void AHorseCharacter::ReleaseRiderReservation(AActor* Rider)
{
	if (!IsValid(Rider) || !MountReservationOwner.IsValid() || MountReservationOwner.Get() == Rider)
	{
		MountReservationOwner.Reset();
	}
}

FTransform AHorseCharacter::GetMountWorldTransform(EHorseMountDirection Direction) const
{
	if (USkeletalMeshComponent* HorseMesh = GetMesh())
	{
		if (HorseMesh->DoesSocketExist(RiderAttachSocketName))
		{
			return HorseMesh->GetSocketTransform(RiderAttachSocketName, RTS_World);
		}
	}

	const FTransform Offset = Direction == EHorseMountDirection::Left ? LeftMountOffset
		: Direction == EHorseMountDirection::Right ? RightMountOffset : RearMountOffset;
	return Offset * GetActorTransform();
}

FTransform AHorseCharacter::GetDismountWorldTransform(EHorseMountDirection Direction) const
{
	const FVector Offset = Direction == EHorseMountDirection::Left ? LeftDismountOffset
		: Direction == EHorseMountDirection::Center ? RearDismountOffset : RightDismountOffset;
	const FVector WorldLocation = GetActorLocation()
		+ GetActorRightVector() * Offset.Y
		+ GetActorForwardVector() * Offset.X
		+ FVector::UpVector * Offset.Z;
	return FTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), WorldLocation);
}

void AHorseCharacter::SetCurrentRider(ACharacter* Rider)
{
	CurrentRider = Rider;
	// Assigning or clearing the rider also consumes/releases any outstanding claim.
	ReleaseRiderReservation(Rider);
	RiderCombatComponent = IsValid(Rider) ? Rider->FindComponentByClass<UCombatComponent>() : nullptr;
}

void AHorseCharacter::SetRidingState(ERidingState NewState)
{
	RidingState = NewState;
}

void AHorseCharacter::SetRiderInputActions(UInputAction* Move, UInputAction* Look, UInputAction* Sprint,
	UInputAction* Dismount, UInputAction* Attack, UInputAction* Aim, UInputAction* NextWeapon,
	UInputAction* Guard, UInputAction* Parry, UInputAction* TargetLock, UInputAction* Hide,
	UInputAction* InWeaponWheel)
{
	MoveAction = Move;
	LookAction = Look;
	SprintAction = Sprint;
	DismountAction = Dismount;
	AttackAction = Attack;
	AimAction = Aim;
	NextWeaponAction = NextWeapon;
	GuardAction = Guard;
	ParryAction = Parry;
	TargetLockAction = TargetLock;
	HideAction = Hide;
	WeaponWheelAction = InWeaponWheel;
}

void AHorseCharacter::SetSprinting(bool bEnable)
{
	bSprintRequested = bEnable;
	if (!bEnable) StopSprint();
	// Starting is decided in UpdateSprint (needs forward input).
}

void AHorseCharacter::SetAIMovementSpeed(float Speed)
{
	TargetMaxSpeed = FMath::Max(0.0f, Speed);
}

bool AHorseCharacter::CanStartSprint() const
{
	return RidingState == ERidingState::Mounted;
}

void AHorseCharacter::StopSprint()
{
	if (!bIsSprinting) return;
	bIsSprinting = false;
	TargetMaxSpeed = WalkSpeed;
	OnSprintStateChanged.Broadcast(false);
}

void AHorseCharacter::UpdateSprint(float DeltaSeconds)
{
	const bool bForwardInput = (GFrameCounter - LastForwardInputFrame) <= 1;
	// Sprinting is allowed while aiming (rope / bow) too.
	const bool bWantsSprint = bSprintRequested && bForwardInput;

	if (bIsSprinting)
	{
		if (!bWantsSprint) StopSprint();
	}
	else if (bWantsSprint && CanStartSprint())
	{
		bIsSprinting = true;
		TargetMaxSpeed = SprintSpeed;
		OnSprintStateChanged.Broadcast(true);
	}
}

void AHorseCharacter::UpdateMaxSpeed(float DeltaSeconds)
{
	// Gallop builds up / eases off instead of snapping between walk and sprint speeds.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = FMath::FInterpConstantTo(Movement->MaxWalkSpeed, TargetMaxSpeed, DeltaSeconds, SpeedChangeRate);
	}
}

void AHorseCharacter::UpdateSprintCamera(float DeltaSeconds)
{
	// Driven by actual speed (walk -> sprint), so it follows the build-up and the slow-down naturally.
	const float Target = FMath::GetMappedRangeValueClamped(
		FVector2D(WalkSpeed, FMath::Max(SprintSpeed, WalkSpeed + 1.0f)), FVector2D(0.0f, 1.0f), GetCurrentHorseSpeed());
	const bool bWasActive = SprintCameraAlpha > KINDA_SMALL_NUMBER;
	SprintCameraAlpha = FMath::FInterpTo(SprintCameraAlpha, Target, DeltaSeconds, SprintCameraInterpSpeed);
	if (SprintCameraAlpha < 0.001f && Target <= 0.0f) SprintCameraAlpha = 0.0f;

	if (!bWasActive && SprintCameraAlpha <= KINDA_SMALL_NUMBER) return; // untouched while idle
	if (FollowCamera) FollowCamera->SetFieldOfView(BaseCameraFOV + SprintFOVBoost * SprintCameraAlpha);
	if (CameraBoom) CameraBoom->TargetArmLength = BaseArmLength + SprintArmLengthBoost * SprintCameraAlpha;
}

float AHorseCharacter::GetEffectiveTurnRate() const
{
	const float SpeedAlpha = FMath::GetMappedRangeValueClamped(
		FVector2D(WalkSpeed, FMath::Max(SprintSpeed, WalkSpeed + 1.0f)), FVector2D(0.0f, 1.0f), GetCurrentHorseSpeed());
	return TurnRate * FMath::Lerp(1.0f, SprintTurnRateScale, SpeedAlpha);
}

float AHorseCharacter::GetCurrentHorseSpeed() const
{
	return GetVelocity().Size2D();
}

void AHorseCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	if (!Controller || RidingState != ERidingState::Mounted) return;

	if (!Input.IsNearlyZero(0.05f)) LastMoveInputFrame = GFrameCounter;
	if (Input.Y > 0.1f) LastForwardInputFrame = GFrameCounter;

	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	if (Input.Y < -0.05f)
	{
		if (bAllowReverseMovement)
		{
			TargetMaxSpeed = ReverseSpeed;
			AddMovementInput(GetActorForwardVector(), Input.Y);
		}
		else
		{
			TargetMaxSpeed = WalkSpeed;
		}
	}
	else
	{
		TargetMaxSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
		if (Input.Y > 0.05f)
		{
			// Forward input lets the moving horse follow the camera's heading.
			const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw,
				Controller->GetControlRotation().Yaw, GetEffectiveTurnRate() * DeltaSeconds);
			SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));
			AddMovementInput(GetActorForwardVector(), Input.Y);
		}
	}

	if (!FMath::IsNearlyZero(Input.X, 0.05f))
	{
		// A/D initiates a curved forward turn. The horse turns first, while the
		// camera is allowed to ease toward the new heading in Tick().
		if (!bAllowStrafeMovement)
		{
			AddActorWorldRotation(FRotator(0.0f,
				Input.X * GetEffectiveTurnRate() * DeltaSeconds, 0.0f));
			if (Input.Y >= -0.05f)
			{
				AddMovementInput(GetActorForwardVector(),
					FMath::Abs(Input.X) * SideTurnMoveInputScale);
			}
		}
		else
		{
			AddMovementInput(GetActorRightVector(), Input.X * 0.5f);
		}
	}
}

void AHorseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateMaxSpeed(DeltaSeconds);
	UpdateSprintCamera(DeltaSeconds);

	// Only the locally controlled, mounted horse runs this (input/camera are local; movement input is predicted by CMC).
	const bool bActive = RidingState == ERidingState::Mounted && Controller && IsLocallyControlled();
	if (!bActive)
	{
		// Ease out instead of snapping, so the bone twist relaxes smoothly on dismount.
		RawLookAngle = 0.0f;
		LookAngleDamp = FMath::FInterpTo(LookAngleDamp, 0.0f, DeltaSeconds, LookAngleInterpSpeed);
		ForwardMomentum = 0.0f;
		bMomentumActive = false;
		StopSprint();
		ApplyLookPitchLimits(false);
		return;
	}

	ApplyLookPitchLimits(true);
	UpdateSprint(DeltaSeconds);

	// The angle is always maintained (the anim instance uses it for the bone twist);
	// bEnableLookFollow only gates the camera recenter and the forward momentum.
	UpdateLookAngle(DeltaSeconds);

	if (!bEnableLookFollow || IsLookFollowSuppressed())
	{
		ForwardMomentum = FMath::FInterpTo(ForwardMomentum, 0.0f, DeltaSeconds, MomentumReleaseSpeed);
		bMomentumActive = false;
		return;
	}

	// Mouse input may steer an already-moving horse, but never starts movement.
	SteerMovingHorseFromLook(DeltaSeconds);
	RecenterCameraToHorse(DeltaSeconds);
}

bool AHorseCharacter::IsLookFollowSuppressed() const
{
	// Don't touch the camera / drive the horse while the rider is aiming the rope.
	if (const ACombatCharacterBase* Rider = Cast<ACombatCharacterBase>(CurrentRider.Get()))
	{
		return Rider->IsAimCameraModeActive();
	}
	return false;
}

void AHorseCharacter::UpdateLookAngle(float DeltaSeconds)
{
	// "Find rotation angle": yaw delta (camera vs horse), clamped, then interpolated.
	const float Delta = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Controller->GetControlRotation().Yaw);
	RawLookAngle = FMath::Clamp(Delta, -MaxLookAngle, MaxLookAngle);
	LookAngleDamp = FMath::FInterpTo(LookAngleDamp, RawLookAngle, DeltaSeconds, LookAngleInterpSpeed);
}

void AHorseCharacter::SteerMovingHorseFromLook(float DeltaSeconds)
{
	if (GetCurrentHorseSpeed() <= MinSpeedForCameraRecenter || !Controller || !GetWorld()) return;

	// Only recent mouse activity steers the moving horse. When idle, the camera
	// is free to look around and the horse remains on its current heading.
	if (GetWorld()->GetTimeSeconds() - LastLookInputTime > CameraSteerInputGracePeriod) return;

	const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw,
		Controller->GetControlRotation().Yaw, GetEffectiveTurnRate() * DeltaSeconds);
	SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));
}

void AHorseCharacter::RecenterCameraToHorse(float DeltaSeconds)
{
	if (!bEnableCameraRecenter || GetCurrentHorseSpeed() <= MinSpeedForCameraRecenter) return;

	// Don't fight the player: wait until they stop actively looking around.
	const UWorld* World = GetWorld();
	if (World && (World->GetTimeSeconds() - LastLookInputTime) < CameraRecenterIdleDelay) return;

	// Old map range (-50..50 -> -0.5..0.5), normalised here to -1..1.
	const float Strength = 2.0f * FMath::GetMappedRangeValueClamped(
		FVector2D(-LookAngleRange, LookAngleRange), FVector2D(-0.5f, 0.5f), LookAngleDamp * LookAngleMultiplier);

	// Pull the control yaw toward the horse's heading (frame-rate independent), never past it.
	const float Step = Strength * CameraRecenterMaxSpeed * DeltaSeconds;
	const float Limited = FMath::Sign(Step) * FMath::Min(FMath::Abs(Step), FMath::Abs(RawLookAngle));

	FRotator ControlRot = Controller->GetControlRotation();
	ControlRot.Yaw -= Limited;
	Controller->SetControlRotation(ControlRot);
}

void AHorseCharacter::AddSmallForwardMomentum(float DeltaSeconds)
{
	const bool bExplicitInput = (GFrameCounter - LastMoveInputFrame) <= 1;
	const bool bReversing = FVector::DotProduct(GetVelocity(), GetActorForwardVector()) < -10.0f;
	// Hysteresis: start above the threshold, keep going until below half of it.
	const float Threshold = bMomentumActive ? MomentumAngleThreshold * 0.5f : MomentumAngleThreshold;
	const bool bWantsMomentum = bEnableForwardMomentum && !bExplicitInput && !bReversing
		&& FMath::Abs(LookAngleDamp) > Threshold;
	bMomentumActive = bWantsMomentum;

	if (!bWantsMomentum)
	{
		ForwardMomentum = FMath::FInterpTo(ForwardMomentum, 0.0f, DeltaSeconds, MomentumReleaseSpeed);
		return;
	}

	// Momentum is always a walk (never sprint), and the target may still be ReverseSpeed from earlier input.
	TargetMaxSpeed = WalkSpeed;

	ForwardMomentum = FMath::FInterpTo(ForwardMomentum, 1.0f, DeltaSeconds, MomentumInterpSpeed);

	// Turn toward the camera so the horse walks an arc instead of straight ahead.
	const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, Controller->GetControlRotation().Yaw,
		GetEffectiveTurnRate() * MomentumTurnRateScale * DeltaSeconds);
	SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));

	AddMovementInput(GetActorForwardVector(), ForwardMomentum * MomentumInputScale);
}

void AHorseCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	if (!Input.IsNearlyZero(0.02f) && GetWorld()) LastLookInputTime = GetWorld()->GetTimeSeconds();

	float Yaw = Input.X;
	if (bClampLookYawInput)
	{
		// Limit how far a single frame of mouse movement can turn the camera. Scaled by frame time so the
		// limit is a turn *speed* (same at any fps), not a per-frame count.
		const float FrameScale = (bScaleLookClampByFrameTime && GetWorld()) ? GetWorld()->GetDeltaSeconds() * 60.0f : 1.0f;
		const float Limit = MaxLookYawInput * FrameScale;
		Yaw = FMath::Clamp(Yaw, -Limit, Limit);
	}

	AddControllerYawInput(Yaw * LookYawMultiplier);
	AddControllerPitchInput(Input.Y * LookPitchMultiplier);
}

void AHorseCharacter::OnSprintStarted(const FInputActionValue& Value) { SetSprinting(true); }
void AHorseCharacter::OnSprintEnded(const FInputActionValue& Value) { SetSprinting(false); }

void AHorseCharacter::OnDismount(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->CancelRopeAction(true);
	if (ACombatCharacterBase* Rider = Cast<ACombatCharacterBase>(CurrentRider.Get())) Rider->EndAimCameraMode();
	if (ACharacter* Rider = CurrentRider.Get())
	{
		if (URidingComponent* Riding = Rider->FindComponentByClass<URidingComponent>())
		{
			Riding->RequestDismount();
		}
	}
}

void AHorseCharacter::OnAttackStarted(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->HandleAttackInput();
}

void AHorseCharacter::OnAttackReleased(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->HandleAttackReleased();
}

void AHorseCharacter::OnAttackCanceled(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->CancelAttackInput();
}

void AHorseCharacter::OnAimStarted(const FInputActionValue& Value)
{
	UCombatComponent* Combat = RiderCombatComponent.Get();
	ACombatCharacterBase* Rider = Cast<ACombatCharacterBase>(CurrentRider.Get());
	if (!Combat || !Rider || Combat->CurrentWeaponType != EWeaponType::Rope) return;
	if (Combat->BeginRopeAim()) Rider->BeginAimCameraMode();
}

void AHorseCharacter::OnAimEnded(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->EndRopeAim();
}

void AHorseCharacter::OnNextWeapon(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->SwitchToNextWeapon();
}

void AHorseCharacter::OnGuardStarted(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->SetGuardMode(true);
}

void AHorseCharacter::OnGuardEnded(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->SetGuardMode(false);
}

void AHorseCharacter::OnParry(const FInputActionValue& Value)
{
	if (UCombatComponent* Combat = RiderCombatComponent.Get()) Combat->BeginParryAttempt();
}

void AHorseCharacter::OnHideStarted(const FInputActionValue& Value)
{
	if (ACharacter* Rider = CurrentRider.Get())
	{
		if (URidingComponent* Riding = Rider->FindComponentByClass<URidingComponent>())
			Riding->StartHorseHiding();
	}
}

void AHorseCharacter::OnHideEnded(const FInputActionValue& Value)
{
	if (ACharacter* Rider = CurrentRider.Get())
	{
		if (URidingComponent* Riding = Rider->FindComponentByClass<URidingComponent>())
			Riding->StopHorseHiding();
	}
}

void AHorseCharacter::OnTargetLock(const FInputActionValue& Value)
{
	if (ACharacter* Rider = CurrentRider.Get())
	{
		if (UCombatTargetingComponent* Targeting = Rider->FindComponentByClass<UCombatTargetingComponent>())
			Targeting->ToggleManualLock();
	}
}

void AHorseCharacter::OnWeaponWheelStarted(const FInputActionValue& Value)
{
	if (ACombatCharacterBase* Rider = Cast<ACombatCharacterBase>(CurrentRider.Get()))
	{
		Rider->SetWeaponWheelVisible(true);
	}
}

void AHorseCharacter::OnWeaponWheelEnded(const FInputActionValue& Value)
{
	if (ACombatCharacterBase* Rider = Cast<ACombatCharacterBase>(CurrentRider.Get()))
	{
		Rider->SetWeaponWheelVisible(false);
	}
}
