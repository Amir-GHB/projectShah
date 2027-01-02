// Copyright Epic Games / Modular Combat System. All Rights Reserved.



#include "combat/CombatCharacterBase.h"

#include "combat/CombatComponent.h"

#include "riding/RidingComponent.h"

#include "combat/WeaponInventoryComponent.h"

#include "riding/HorseWeaponAccessComponent.h"

#include "riding/HorseCharacter.h"

#include "combat/CombatTargetingComponent.h"

#include "combat/CombatPositioningComponent.h"

#include "combat/DamageHandlerComponent.h"

#include "combat/SearchingEyeExposureComponent.h"

#include "combat/DamageReactionComponent.h"

#include "combat/ThrowableTreeActor.h"

#include "MotionWarpingComponent.h"

#include "EngineUtils.h"

#include "Camera/CameraComponent.h"

#include "Blueprint/UserWidget.h"

#include "combat/CombatPlayerHUDWidget.h"

#include "combat/WeaponWheelWidget.h"

#include "GameFramework/PlayerController.h"

#include "GameFramework/CharacterMovementComponent.h"

#include "GameFramework/SpringArmComponent.h"

#include "EnhancedInputComponent.h"

#include "EnhancedInputSubsystems.h"

#include "InputActionValue.h"

#include "Engine/DamageEvents.h"

#include "interaction/InteractionComponent.h"
#include "climb/ClimbRuntimeComponent.h"



ACombatCharacterBase::ACombatCharacterBase()

{

	PrimaryActorTick.bCanEverTick = true;

	PrimaryActorTick.bStartWithTickEnabled = false;



	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));

	DamageHandlerComponent = CreateDefaultSubobject<UDamageHandlerComponent>(TEXT("DamageHandlerComponent"));

	SearchingEyeExposureComponent = CreateDefaultSubobject<USearchingEyeExposureComponent>(TEXT("SearchingEyeExposureComponent"));

	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));
	ClimbRuntimeComponent = CreateDefaultSubobject<UClimbRuntimeComponent>(TEXT("ClimbRuntimeComponent"));

	CombatTargetingComponent = CreateDefaultSubobject<UCombatTargetingComponent>(TEXT("CombatTargetingComponent"));

	CombatPositioningComponent = CreateDefaultSubobject<UCombatPositioningComponent>(TEXT("CombatPositioningComponent"));

	DamageReactionComponent = CreateDefaultSubobject<UDamageReactionComponent>(TEXT("DamageReactionComponent"));

	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));

	RidingComponent = CreateDefaultSubobject<URidingComponent>(TEXT("RidingComponent"));

	WeaponInventoryComponent = CreateDefaultSubobject<UWeaponInventoryComponent>(TEXT("WeaponInventoryComponent"));

	HorseWeaponAccessComponent = CreateDefaultSubobject<UHorseWeaponAccessComponent>(TEXT("HorseWeaponAccessComponent"));



	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));

	CameraBoom->SetupAttachment(RootComponent);

	CameraBoom->TargetArmLength = 320.0f;

	CameraBoom->bUsePawnControlRotation = true;

	CameraBoom->bEnableCameraLag = true;

	CameraBoom->CameraLagSpeed = 10.0f;



	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));

	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	FollowCamera->bUsePawnControlRotation = false;



	bUseControllerRotationPitch = false;

	bUseControllerRotationRoll = false;

	bUseControllerRotationYaw = false;



	if (UCharacterMovementComponent* Movement = GetCharacterMovement())

	{

		Movement->bOrientRotationToMovement = true;

		Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);

		Movement->JumpZVelocity = 600.0f;

		Movement->AirControl = 0.25f;

	}

}



void ACombatCharacterBase::BeginPlay()

{

	Super::BeginPlay();



	if (CameraBoom)

	{

		DefaultCameraArmLength = CameraBoom->TargetArmLength;

		DefaultCameraSocketOffset = CameraBoom->SocketOffset;

	}



	if (APlayerController* PC = Cast<APlayerController>(GetController()))

	{

		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())

		{

			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))

			{

				if (DefaultMappingContext)

				{

					Subsystem->AddMappingContext(DefaultMappingContext, 0);

				}

			}

		}

	}



	InitializePlayerHUD();

	if (CombatComponent)
	{
		CombatComponent->OnCombatStateChanged.AddDynamic(this, &ACombatCharacterBase::HandleCombatStateChanged);
	}

}



void ACombatCharacterBase::HandleCombatStateChanged(ECombatState NewState)
{
	if (NewState != ECombatState::Idle && ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
	{
		ClimbRuntimeComponent->StopClimbing(NewState != ECombatState::Dead);
	}
}

void ACombatCharacterBase::PossessedBy(AController* NewController)

{

	Super::PossessedBy(NewController);

	InitializePlayerHUD();

}



void ACombatCharacterBase::OnRep_Controller()

{

	Super::OnRep_Controller();

	InitializePlayerHUD();

}



void ACombatCharacterBase::InitializePlayerHUD()

{

	if (!IsLocallyControlled() || !PlayerHUDWidgetClass) return;



	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	if (!IsValid(PlayerController)) return;



	if (!IsValid(PlayerHUDWidget))

	{

		PlayerHUDWidget = CreateWidget<UCombatPlayerHUDWidget>(PlayerController, PlayerHUDWidgetClass);

	}



	if (IsValid(PlayerHUDWidget))

	{

		PlayerHUDWidget->BindToPlayer(this);

		PlayerHUDWidget->BindInventoryAccess(HorseWeaponAccessComponent);

		if (!PlayerHUDWidget->IsInViewport()) PlayerHUDWidget->AddToPlayerScreen(10);

	}

}



void ACombatCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)

{

	if (IsValid(WeaponWheelWidget))

	{

		WeaponWheelWidget->RemoveFromParent();

		WeaponWheelWidget = nullptr;

	}

	if (IsValid(PlayerHUDWidget))

	{

		PlayerHUDWidget->RemoveFromParent();

		PlayerHUDWidget = nullptr;

	}

	Super::EndPlay(EndPlayReason);

}



void ACombatCharacterBase::Tick(float DeltaSeconds)

{

	Super::Tick(DeltaSeconds);



	USpringArmComponent* AimBoom = ActiveAimCameraBoom.Get();

	if (!bAimCameraTransitionActive || !IsValid(AimBoom))

	{

		return;

	}



	const FVector TargetOffset = bAimCameraModeActive ? AimCameraSocketOffset : DefaultCameraSocketOffset;

	const float TargetArmLength = bAimCameraModeActive ? AimCameraArmLength : DefaultCameraArmLength;

	AimBoom->SocketOffset = FMath::VInterpTo(

		AimBoom->SocketOffset, TargetOffset, DeltaSeconds, FMath::Max(0.1f, AimCameraInterpSpeed));

	AimBoom->TargetArmLength = FMath::FInterpTo(

		AimBoom->TargetArmLength, TargetArmLength, DeltaSeconds, FMath::Max(0.1f, AimCameraInterpSpeed));



	if (AimBoom->SocketOffset.Equals(TargetOffset, 0.1f)

		&& FMath::IsNearlyEqual(AimBoom->TargetArmLength, TargetArmLength, 0.1f))

	{

		AimBoom->SocketOffset = TargetOffset;

		AimBoom->TargetArmLength = TargetArmLength;

		bAimCameraTransitionActive = false;

		SetActorTickEnabled(false);

		if (!bAimCameraModeActive) ActiveAimCameraBoom.Reset();

	}

}



void ACombatCharacterBase::BeginAimCameraMode()

{

	if (bAimCameraModeActive)

	{

		return;

	}



	bAimCameraModeActive = true;

	USpringArmComponent* AimBoom = CameraBoom;

	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	if (RidingComponent && RidingComponent->IsMounted())

	{

		if (AHorseCharacter* Horse = RidingComponent->GetCurrentHorse())

		{

			if (Horse->CameraBoom) AimBoom = Horse->CameraBoom;

			if (!PlayerController) PlayerController = Cast<APlayerController>(Horse->GetController());

		}

	}

	if (IsValid(AimBoom))

	{

		ActiveAimCameraBoom = AimBoom;

		DefaultCameraArmLength = AimBoom->TargetArmLength;

		DefaultCameraSocketOffset = AimBoom->SocketOffset;

	}

	bAimCameraTransitionActive = IsValid(AimBoom);

	if (bAimCameraTransitionActive) SetActorTickEnabled(true);



	if (!AimCrosshairWidget && AimCrosshairWidgetClass && PlayerController)

	{

		AimCrosshairWidget = CreateWidget<UUserWidget>(PlayerController, AimCrosshairWidgetClass);

	}

	if (AimCrosshairWidget && !AimCrosshairWidget->IsInViewport())

	{

		AimCrosshairWidget->AddToViewport(100);

	}

}



void ACombatCharacterBase::ConfigureHorseInput(AHorseCharacter* Horse) const

{

	if (!IsValid(Horse)) return;

	Horse->SetRiderInputActions(MoveAction, LookAction, SprintAction, MountAction,

		AttackAction, AimAction, NextWeaponAction, GuardAction, ParryAction, TargetLockAction, HideOnHorseAction,

		WeaponWheelAction);

}



void ACombatCharacterBase::SetPendingThrowable(AThrowableTreeActor* Throwable)

{

	PendingThrowableActor = IsValid(Throwable) ? Throwable : nullptr;

}



void ACombatCharacterBase::AttachPendingThrowableToHand()

{

	if (IsValid(PendingThrowableActor)) PendingThrowableActor->AttachToThrowerHand(this);

}



void ACombatCharacterBase::ReleasePendingThrowable()

{

	AThrowableTreeActor* Throwable = PendingThrowableActor;

	PendingThrowableActor = nullptr;

	if (IsValid(Throwable)) Throwable->ReleaseFromThrowerHand(this);

}



void ACombatCharacterBase::CancelPendingThrowable()

{

	PendingThrowableActor = nullptr;

}



void ACombatCharacterBase::HideAimCrosshair()

{

	if (AimCrosshairWidget)

	{

		AimCrosshairWidget->RemoveFromParent();

		AimCrosshairWidget = nullptr;

	}

}



void ACombatCharacterBase::EndAimCameraMode()

{

	if (!bAimCameraModeActive && !AimCrosshairWidget)

	{

		return;

	}



	bAimCameraModeActive = false;

	bAimCameraTransitionActive = ActiveAimCameraBoom.IsValid();

	if (bAimCameraTransitionActive)

	{

		SetActorTickEnabled(true);

	}

	HideAimCrosshair();

}



void ACombatCharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)

{

	Super::SetupPlayerInputComponent(PlayerInputComponent);



	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))

	{

		if (MoveAction)

		{

			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACombatCharacterBase::OnMove);
			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnMoveCompleted);
			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnMoveCompleted);

		}

		if (ClimbAction)
		{
			EnhancedInput->BindAction(ClimbAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnClimbTriggered);
		}

		if (LookAction)

		{

			EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ACombatCharacterBase::OnLook);

		}

		if (JumpAction)

		{

			EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnJumpStarted);

			EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnJumpEnded);

			EnhancedInput->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnJumpEnded);

		}

		if (AttackAction)

		{

			EnhancedInput->BindAction(AttackAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnAttackTriggered);

			EnhancedInput->BindAction(AttackAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnAttackReleased);

			EnhancedInput->BindAction(AttackAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnAttackCanceled);

		}

		if (AimAction)

		{

			EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnAimStarted);

			EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnAimEnded);

			EnhancedInput->BindAction(AimAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnAimEnded);

		}

		if (GuardAction)

		{

			EnhancedInput->BindAction(GuardAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnGuardStarted);

			EnhancedInput->BindAction(GuardAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnGuardEnded);

			EnhancedInput->BindAction(GuardAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnGuardEnded);

		}

		if (ParryAction)

		{

			EnhancedInput->BindAction(ParryAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnParryTriggered);

		}

		if (NextWeaponAction)

		{

			EnhancedInput->BindAction(NextWeaponAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnNextWeaponTriggered);

		}

		if (InteractAction)

		{

			EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnInteractTriggered);

		}

		if (SecondaryInteractAction)

		{

			EnhancedInput->BindAction(SecondaryInteractAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnSecondaryInteractTriggered);

		}

		if (HorseStashInteractAction)

		{

			EnhancedInput->BindAction(HorseStashInteractAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnHorseStashInteract);

		}

		if (PlayerInventoryAction)

		{

			EnhancedInput->BindAction(PlayerInventoryAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnPlayerInventoryTriggered);

		}

		if (WeaponWheelAction)

		{

			EnhancedInput->BindAction(WeaponWheelAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnWeaponWheelStarted);

			EnhancedInput->BindAction(WeaponWheelAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnWeaponWheelEnded);

			EnhancedInput->BindAction(WeaponWheelAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnWeaponWheelEnded);

		}

		if (TargetLockAction)

		{

			EnhancedInput->BindAction(TargetLockAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnTargetLockTriggered);

		}

		if (ThrowNearbyActorAction)

		{

			EnhancedInput->BindAction(ThrowNearbyActorAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnThrowNearbyActorTriggered);

		}

		if (MountAction)

		{

			EnhancedInput->BindAction(MountAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnMountTriggered);

		}

		if (HideOnHorseAction)

		{

			EnhancedInput->BindAction(HideOnHorseAction, ETriggerEvent::Started, this, &ACombatCharacterBase::OnHideOnHorseTriggered);

			EnhancedInput->BindAction(HideOnHorseAction, ETriggerEvent::Completed, this, &ACombatCharacterBase::OnHideOnHorseReleased);

			EnhancedInput->BindAction(HideOnHorseAction, ETriggerEvent::Canceled, this, &ACombatCharacterBase::OnHideOnHorseReleased);

		}

	}

}



void ACombatCharacterBase::OnMove(const FInputActionValue& Value)

{

	const FVector2D Input = Value.Get<FVector2D>();

	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
	{
		ClimbRuntimeComponent->SetClimbInput(Input);
		return;
	}

	if (!Controller || Input.IsNearlyZero()) return;



	const FRotator ControlRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);

	AddMovementInput(FRotationMatrix(ControlRotation).GetUnitAxis(EAxis::X), Input.Y);

	AddMovementInput(FRotationMatrix(ControlRotation).GetUnitAxis(EAxis::Y), Input.X);

}



void ACombatCharacterBase::OnMoveCompleted(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
	{
		ClimbRuntimeComponent->SetClimbInput(FVector2D::ZeroVector);
	}
}

void ACombatCharacterBase::OnClimbTriggered(const FInputActionValue& Value)
{
	if (!ClimbRuntimeComponent) return;
	if (ClimbRuntimeComponent->IsClimbing())
	{
		ClimbRuntimeComponent->StopClimbing();
		return;
	}

	if ((RidingComponent && RidingComponent->IsMounted())
		|| (CombatComponent && (CombatComponent->IsIncapacitated()
			|| CombatComponent->IsGuarding()
			|| CombatComponent->GetRopeActionState() != ERopeActionState::None
			|| CombatComponent->CurrentCombatState != ECombatState::Idle)))
	{
		return;
	}

	ClimbRuntimeComponent->StartClimbing();
}

void ACombatCharacterBase::OnLook(const FInputActionValue& Value)

{

	const FVector2D Input = Value.Get<FVector2D>();

	AddControllerYawInput(Input.X);

	AddControllerPitchInput(Input.Y);

}



void ACombatCharacterBase::OnJumpStarted(const FInputActionValue& Value)

{

	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
	{
		ClimbRuntimeComponent->StopClimbing();
		return;
	}

	if (CombatComponent && (CombatComponent->CurrentCombatState == ECombatState::Finishing

		|| CombatComponent->CurrentCombatState == ECombatState::Dead)) return;

	Jump();

}



void ACombatCharacterBase::OnJumpEnded(const FInputActionValue& Value)

{

	StopJumping();

}



void ACombatCharacterBase::OnAttackTriggered(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (CombatComponent) CombatComponent->HandleAttackInput();

}



void ACombatCharacterBase::OnAttackReleased(const FInputActionValue& Value)

{

	if (CombatComponent) CombatComponent->HandleAttackReleased();

}



void ACombatCharacterBase::OnAttackCanceled(const FInputActionValue& Value)

{

	if (CombatComponent) CombatComponent->CancelAttackInput();

}



void ACombatCharacterBase::OnAimStarted(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (!CombatComponent || CombatComponent->CurrentWeaponType != EWeaponType::Rope) return;

	if (CombatComponent->BeginRopeAim()) BeginAimCameraMode();

}



void ACombatCharacterBase::OnAimEnded(const FInputActionValue& Value)

{

	if (CombatComponent) CombatComponent->EndRopeAim();

}



void ACombatCharacterBase::OnGuardStarted(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (CombatComponent)

	{

		CombatComponent->SetGuardMode(true);

	}

}



void ACombatCharacterBase::OnGuardEnded(const FInputActionValue& Value)

{

	if (CombatComponent)

	{

		CombatComponent->SetGuardMode(false);

	}

}



void ACombatCharacterBase::OnParryTriggered(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (CombatComponent)

	{

		CombatComponent->BeginParryAttempt();

	}

}



void ACombatCharacterBase::OnNextWeaponTriggered(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (CombatComponent)

	{

		CombatComponent->SwitchToNextWeapon();

	}

}



void ACombatCharacterBase::OnInteractTriggered(const FInputActionValue& Value)
{
	if ((ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
		|| (CombatComponent && CombatComponent->IsIncapacitated())) return;


	if (InteractionComponent)

	{

		InteractionComponent->TryInteract();

	}

}



void ACombatCharacterBase::OnSecondaryInteractTriggered(const FInputActionValue& Value)
{
	if ((ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing())
		|| (CombatComponent && CombatComponent->IsIncapacitated())) return;


	if (InteractionComponent)

	{

		InteractionComponent->TrySecondaryInteract();

	}

}



void ACombatCharacterBase::SetWeaponWheelVisible(bool bVisible)

{

	if (bVisible)

	{

		const FInputActionValue EmptyValue;

		OnWeaponWheelStarted(EmptyValue);

	}

	else if (WeaponWheelWidget)

	{

		WeaponWheelWidget->HideWheel();

	}

}



void ACombatCharacterBase::OnWeaponWheelStarted(const FInputActionValue& Value)

{

	if (!WeaponWheelWidgetClass || !CombatComponent) return;



	APlayerController* PC = Cast<APlayerController>(GetController());

	if (!PC && RidingComponent && RidingComponent->IsMounted())

	{

		if (AHorseCharacter* Horse = RidingComponent->GetCurrentHorse())

		{

			PC = Cast<APlayerController>(Horse->GetController());

		}

	}

	if (!PC || !PC->IsLocalController()) return;



	if (!WeaponWheelWidget)

	{

		WeaponWheelWidget = CreateWidget<UWeaponWheelWidget>(PC, WeaponWheelWidgetClass);

	}

	if (WeaponWheelWidget)

	{

		WeaponWheelWidget->BindCombatComponent(CombatComponent);

		WeaponWheelWidget->BindHorseWeaponAccess(HorseWeaponAccessComponent);

		if (!WeaponWheelWidget->IsInViewport()) WeaponWheelWidget->AddToPlayerScreen(50);

		WeaponWheelWidget->ShowWheel();

	}

}



void ACombatCharacterBase::OnWeaponWheelEnded(const FInputActionValue& Value)

{

	if (WeaponWheelWidget) WeaponWheelWidget->HideWheel();

}



void ACombatCharacterBase::OnHorseStashInteract(const FInputActionValue& Value)

{

	if (!IsLocallyControlled() || !HorseWeaponAccessComponent || !PlayerHUDWidget || (RidingComponent && RidingComponent->IsMounted())) return;

	if (bHorseStashOverlayOpen)

	{

		PlayerHUDWidget->CloseInventoryOverlay();

		bHorseStashOverlayOpen = false;

		bInventoryOverlayOpen = false;

		return;

	}

	if (!HorseWeaponAccessComponent->RefreshNearbyHorse()) return;

	PlayerHUDWidget->BindInventoryAccess(HorseWeaponAccessComponent);

	PlayerHUDWidget->OpenHorseStash();

	bHorseStashOverlayOpen = true;

	bInventoryOverlayOpen = true;

}



void ACombatCharacterBase::OnPlayerInventoryTriggered(const FInputActionValue& Value)

{

	if (!IsLocallyControlled() || !HorseWeaponAccessComponent || !PlayerHUDWidget) return;

	if (bInventoryOverlayOpen)

	{

		PlayerHUDWidget->CloseInventoryOverlay();

		bInventoryOverlayOpen = false;

		bHorseStashOverlayOpen = false;

		return;

	}

	PlayerHUDWidget->BindInventoryAccess(HorseWeaponAccessComponent);

	PlayerHUDWidget->OpenPlayerInventory();

	bInventoryOverlayOpen = true;

	bHorseStashOverlayOpen = false;

}



void ACombatCharacterBase::OnTargetLockTriggered(const FInputActionValue& Value)

{

	if (CombatTargetingComponent)

	{

		CombatTargetingComponent->ToggleManualLock();

	}

}



void ACombatCharacterBase::OnHideOnHorseTriggered(const FInputActionValue& Value)

{

	if (RidingComponent) RidingComponent->StartHorseHiding();

}



void ACombatCharacterBase::OnHideOnHorseReleased(const FInputActionValue& Value)

{

	if (RidingComponent) RidingComponent->StopHorseHiding();

}



void ACombatCharacterBase::OnMountTriggered(const FInputActionValue& Value)
{
	if (ClimbRuntimeComponent && ClimbRuntimeComponent->IsClimbing()) return;
	if (RidingComponent && (!CombatComponent || (CombatComponent->CurrentCombatState != ECombatState::Dead

		&& CombatComponent->CurrentCombatState != ECombatState::Finishing)))

	{

		RidingComponent->TryMountNearbyHorse();

	}

}



void ACombatCharacterBase::OnThrowNearbyActorTriggered(const FInputActionValue& Value)

{
	if (CombatComponent && CombatComponent->IsIncapacitated()) return;


	if (!GetWorld() || IsValid(PendingThrowableActor) || (CombatComponent && (CombatComponent->CurrentCombatState == ECombatState::Dead

		|| CombatComponent->CurrentCombatState == ECombatState::Finishing)))

	{

		return;

	}



	AThrowableTreeActor* NearbyTree = nullptr;

	float BestDistanceSquared = TNumericLimits<float>::Max();

	for (TActorIterator<AThrowableTreeActor> It(GetWorld()); It; ++It)

	{

		AThrowableTreeActor* Candidate = *It;

		if (!IsValid(Candidate) || !Candidate->CanBeThrown())

		{

			continue;

		}



		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());

		if (DistanceSquared <= FMath::Square(Candidate->InteractionRange) && DistanceSquared < BestDistanceSquared)

		{

			BestDistanceSquared = DistanceSquared;

			NearbyTree = Candidate;

		}

	}



	if (IsValid(NearbyTree))

	{

		NearbyTree->BeginThrowSequence(this);

	}

}



float ACombatCharacterBase::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser)

{

	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);



	if (DamageHandlerComponent)

	{

		FDamageInfo DamageInfo;

		DamageInfo.BaseDamage = ActualDamage;

		DamageInfo.DamageMultiplier = 1.0f;

		DamageInfo.DamageCauser = DamageCauser;

		if (IsValid(DamageCauser))

		{

			DamageInfo.DamageDirection = (GetActorLocation()

				- DamageCauser->GetActorLocation()).GetSafeNormal();

		}

		DamageInfo.Normalize();



		FHitResult HitResult;

		if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))

		{

			HitResult = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo;

		}

		DamageHandlerComponent->ApplyDamage(DamageCauser, this, DamageInfo, HitResult);

	}



	return ActualDamage;

}

