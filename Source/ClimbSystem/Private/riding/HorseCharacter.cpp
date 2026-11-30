// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "riding/HorseCharacter.h"
#include "riding/HorseWeaponStashComponent.h"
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

AHorseCharacter::AHorseCharacter()
{
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	WeaponStashComponent = CreateDefaultSubobject<UHorseWeaponStashComponent>(TEXT("WeaponStashComponent"));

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
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
		Movement->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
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
	return IsValid(this) && !IsValid(CurrentRider) && RidingState == ERidingState::Unmounted;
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
	bIsSprinting = bEnable;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = bEnable ? SprintSpeed : WalkSpeed;
	}
}

float AHorseCharacter::GetCurrentHorseSpeed() const
{
	return GetVelocity().Size2D();
}

void AHorseCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	if (!Controller || RidingState != ERidingState::Mounted) return;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	if (Input.Y < -0.05f)
	{
		if (bAllowReverseMovement)
		{
			if (Movement) Movement->MaxWalkSpeed = ReverseSpeed;
			AddMovementInput(GetActorForwardVector(), Input.Y);
		}
		else if (Movement)
		{
			Movement->MaxWalkSpeed = WalkSpeed;
		}
	}
	else
	{
		if (Movement) Movement->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
		const float CurrentYaw = GetActorRotation().Yaw;
		const float DesiredYaw = Controller->GetControlRotation().Yaw;
		const float NewYaw = FMath::FixedTurn(CurrentYaw, DesiredYaw, TurnRate * DeltaSeconds);
		SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));
		AddMovementInput(GetActorForwardVector(), Input.Y);
	}

	if (bAllowStrafeMovement && !FMath::IsNearlyZero(Input.X))
	{
		AddMovementInput(GetActorRightVector(), Input.X * 0.5f);
	}
	else if (!FMath::IsNearlyZero(Input.X))
	{
		AddActorWorldRotation(FRotator(0.0f, Input.X * TurnRate * DeltaSeconds, 0.0f));
	}
}

void AHorseCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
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
