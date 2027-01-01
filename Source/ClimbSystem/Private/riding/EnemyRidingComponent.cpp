// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "riding/EnemyRidingComponent.h"

#include "riding/HorseCharacter.h"
#include "combat/EnemyCharacter.h"
#include "combat/CombatComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/CombatAnimInstance.h"
#include "AI/EnemyAIController.h"
#include "BrainComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"

UEnemyRidingComponent::UEnemyRidingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UEnemyRidingComponent::BeginPlay()
{
	Super::BeginPlay();
	Enemy = Cast<AEnemyCharacter>(GetOwner());
	if (AEnemyCharacter* Character = Enemy.Get(); IsValid(Character) && Character->bCanRide)
	{
		SetComponentTickEnabled(true);
	}
}

void UEnemyRidingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseHorse(true);
	Super::EndPlay(EndPlayReason);
}

void UEnemyRidingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AEnemyCharacter* Character = Enemy.Get();
	if (!IsValid(Character)) return;
	if (!Character->bCanRide)
	{
		if (IsValid(CurrentHorse) || bPausedBrainForMount) ReleaseHorse(IsMounted() || bTransitioning);
		SetComponentTickEnabled(false);
		return;
	}

	if (Character->DamageHandlerComponent && Character->DamageHandlerComponent->bIsDead)
	{
		ReleaseHorse(true, false);
		SetComponentTickEnabled(false);
		return;
	}
	if (Character->bIsBeingRopePulled || (Character->CombatComponent && Character->CombatComponent->IsIncapacitated()))
	{
		if (IsMounted()) StopHorse();
		else if (IsValid(CurrentHorse)) ReleaseHorse(bTransitioning);
		return;
	}

	if (bTransitioning)
	{
		TransitionElapsed += DeltaTime;
		const float Alpha = FMath::Clamp(TransitionElapsed / FMath::Max(0.05f, MountTransitionDuration), 0.0f, 1.0f);
		const float Smooth = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
		Character->SetActorLocationAndRotation(
			FMath::Lerp(TransitionStart.GetLocation(), TransitionTarget.GetLocation(), Smooth),
			FQuat::Slerp(TransitionStart.GetRotation(), TransitionTarget.GetRotation(), Smooth),
			false, nullptr, ETeleportType::TeleportPhysics);
		if (Alpha >= 1.0f) FinishMount();
		return;
	}

	if (RidingState == ERidingState::Mounted)
	{
		if (!IsValid(CurrentHorse) || CurrentHorse->CurrentRider != Character)
		{
			ReleaseHorse(true);
			return;
		}
		const AEnemyAIController* AI = Cast<AEnemyAIController>(Character->GetController());
		if (!AI || !IsValid(AI->GetCurrentTarget())) StopHorse();
		return;
	}

	if (RidingState == ERidingState::Unmounted && !IsValid(CurrentHorse))
	{
		// The reserved horse may have been destroyed while the AI was pathing to it.
		// Clear the stale reservation state and resume the Behavior Tree before retrying.
		if (bPausedBrainForMount) ReleaseHorse(false);
		const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		if (Now - LastSearchTime >= 1.0f) SearchAndApproachHorse();
		return;
	}

	if (RidingState == ERidingState::Unmounted && IsValid(CurrentHorse))
	{
		AEnemyAIController* AI = Cast<AEnemyAIController>(Character->GetController());
		if (!AI || !CurrentHorse->CanAcceptRiderFor(Character))
		{
			ReleaseHorse(false);
			return;
		}

		const float Now = GetWorld()->GetTimeSeconds();
		if (Now - ReservationStartTime > HorseReservationTimeout)
		{
			AI->StopMovement();
			ReleaseHorse(false);
			return;
		}

		const FVector Approach = GetMountApproachLocation(CurrentHorse, MountDirection);
		const float Distance = FVector::Dist2D(Character->GetActorLocation(), Approach);
		if (Distance <= MountStartDistance)
		{
			AI->StopMovement();
			BeginMount(CurrentHorse, MountDirection);
			return;
		}

		if (Now - LastMoveRequestTime > 0.35f
			|| FVector::DistSquared2D(Approach, LastMoveGoal) > FMath::Square(100.0f)
			|| AI->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			const EPathFollowingRequestResult::Type MoveResult =
				AI->MoveToLocation(Approach, FMath::Max(50.0f, MountStartDistance * 0.65f), true, true, true);
			if (MoveResult == EPathFollowingRequestResult::Failed)
			{
				ReleaseHorse(false);
				return;
			}
			LastMoveGoal = Approach;
			LastMoveRequestTime = Now;
		}
	}
}

void UEnemyRidingComponent::SearchAndApproachHorse()
{
	AEnemyCharacter* Character = Enemy.Get();
	UWorld* World = GetWorld();
	if (!IsValid(Character) || !World || RidingState != ERidingState::Unmounted) return;
	LastSearchTime = World->GetTimeSeconds();

	AHorseCharacter* BestHorse = nullptr;
	float BestDistanceSq = FMath::Square(HorseSearchRadius);
	for (TActorIterator<AHorseCharacter> It(World); It; ++It)
	{
		AHorseCharacter* Horse = *It;
		if (!IsValid(Horse) || !Horse->CanAcceptRider()) continue;
		const float DistanceSq = FVector::DistSquared2D(Character->GetActorLocation(), Horse->GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			BestHorse = Horse;
		}
	}
	if (!IsValid(BestHorse) || !BestHorse->TryReserveForRider(Character)) return;

	const FVector ToEnemy = Character->GetActorLocation() - BestHorse->GetActorLocation();
	const float Side = FVector::DotProduct(ToEnemy, BestHorse->GetActorRightVector());
	const bool bBehind = FVector::DotProduct(ToEnemy, BestHorse->GetActorForwardVector()) < -0.35f;
	MountDirection = bBehind ? EHorseMountDirection::Center
		: (Side < 0.0f ? EHorseMountDirection::Left : EHorseMountDirection::Right);
	CurrentHorse = BestHorse;
	ReservationStartTime = World->GetTimeSeconds();
	if (Character->CombatComponent
		&& Character->CombatComponent->GetAnimationState().DefenseState != ECombatDefenseState::None)
	{
		Character->CombatComponent->SetGuardMode(false);
	}
	if (AEnemyAIController* AI = Cast<AEnemyAIController>(Character->GetController()))
	{
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			Brain->PauseLogic(TEXT("Approaching reserved horse"));
			bPausedBrainForMount = true;
		}
	}
	LastMoveGoal = FVector::ZeroVector;
	LastMoveRequestTime = -1000.0f;
}

FVector UEnemyRidingComponent::GetMountApproachLocation(const AHorseCharacter* Horse, EHorseMountDirection Direction) const
{
	if (!IsValid(Horse)) return FVector::ZeroVector;
	if (Direction == EHorseMountDirection::Center)
		return Horse->GetActorLocation() - Horse->GetActorForwardVector() * 175.0f;
	const FVector Side = Horse->GetActorRightVector() * (Direction == EHorseMountDirection::Left ? -1.0f : 1.0f);
	return Horse->GetActorLocation() + Side * 135.0f - Horse->GetActorForwardVector() * 15.0f;
}

void UEnemyRidingComponent::BeginMount(AHorseCharacter* Horse, EHorseMountDirection Direction)
{
	AEnemyCharacter* Character = Enemy.Get();
	if (!IsValid(Character) || !IsValid(Horse) || !Horse->CanAcceptRiderFor(Character)) return;
	if (Character->CombatComponent && Character->CombatComponent->CurrentCombatState != ECombatState::Idle
		&& Character->CombatComponent->CurrentCombatState != ECombatState::Recovering)
	{
		return;
	}
	if (Character->CombatComponent
		&& Character->CombatComponent->GetAnimationState().DefenseState != ECombatDefenseState::None)
	{
		return;
	}

	bPreviousUseControllerRotationYaw = Character->bUseControllerRotationYaw;
	bHasCapturedRiderRotationSetting = true;
	Character->bUseControllerRotationYaw = false;
	TransitionStart = Character->GetActorTransform();
	TransitionTarget = Horse->GetMountWorldTransform(Direction);
	TransitionElapsed = 0.0f;
	bTransitioning = true;
	RidingState = ERidingState::Mounting;
	MountDirection = Direction;
	Horse->SetCurrentRider(Character);
	Horse->SetRidingState(ERidingState::Mounting);
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
	{
		PreviousCapsuleCollision = Capsule->GetCollisionEnabled();
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UAnimMontage* Montage = Direction == EHorseMountDirection::Center ? MountRearMontage
		: (Direction == EHorseMountDirection::Left ? MountLeftMontage : MountRightMontage);
	if (IsValid(Montage) && Character->GetMesh())
	{
		if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance()) Anim->Montage_Play(Montage);
	}
}

void UEnemyRidingComponent::FinishMount()
{
	AEnemyCharacter* Character = Enemy.Get();
	if (!IsValid(Character) || !IsValid(CurrentHorse)) { ReleaseHorse(true); return; }
	AHorseCharacter* Horse = CurrentHorse;
	if (USkeletalMeshComponent* HorseMesh = Horse->GetMesh(); HorseMesh && HorseMesh->DoesSocketExist(Horse->RiderAttachSocketName))
	{
		Character->AttachToComponent(HorseMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Horse->RiderAttachSocketName);
	}
	else
	{
		Character->AttachToActor(Horse, FAttachmentTransformRules::KeepWorldTransform);
	}
	bTransitioning = false;
	RidingState = ERidingState::Mounted;
	Horse->SetRidingState(ERidingState::Mounted);
	if (AEnemyAIController* AI = Cast<AEnemyAIController>(Character->GetController()))
	{
		AI->StopMovement();
		if (bPausedBrainForMount)
		{
			if (UBrainComponent* Brain = AI->GetBrainComponent()) Brain->ResumeLogic(TEXT("Mounted"));
			bPausedBrainForMount = false;
		}
	}
	if (UCombatAnimInstance* Anim = Cast<UCombatAnimInstance>(Character->GetMesh()->GetAnimInstance()))
	{
		Anim->RidingState = RidingState;
		Anim->MountDirection = MountDirection;
	}
}

bool UEnemyRidingComponent::DriveHorseTowardLocation(const FVector& Location, float StopDistance, float DeltaTime)
{
	if (!IsMounted() || !IsValid(CurrentHorse)) return false;
	const FVector HorseLocation = CurrentHorse->GetActorLocation();
	FVector ToGoal = Location - HorseLocation;
	ToGoal.Z = 0.0f;
	const float Distance = ToGoal.Size();
	const float NewYaw = FMath::FixedTurn(CurrentHorse->GetActorRotation().Yaw,
		ToGoal.Rotation().Yaw, MountedTurnRate * DeltaTime);
	CurrentHorse->SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));
	if (Distance <= FMath::Max(0.0f, StopDistance))
	{
		StopHorse();
		return true;
	}
	CurrentHorse->SetAIMovementSpeed(MountedWalkSpeed);
	// The horse is deliberately not possessed by the AI controller, so force the
	// movement input through CharacterMovement instead of relying on possession.
	CurrentHorse->AddMovementInput(CurrentHorse->GetActorForwardVector(),
		FMath::Clamp(Distance / 500.0f, 0.25f, 1.0f), true);
	return false;
}

void UEnemyRidingComponent::StopHorse()
{
	if (IsValid(CurrentHorse))
	{
		if (UCharacterMovementComponent* Movement = CurrentHorse->GetCharacterMovement())
			Movement->StopMovementImmediately();
	}
}

void UEnemyRidingComponent::ReleaseHorse(bool bDetachRider, bool bRestoreMovement)
{
	AEnemyCharacter* Character = Enemy.Get();
	AHorseCharacter* Horse = CurrentHorse;
	if (IsValid(Horse))
	{
		if (!IsValid(Character) || Horse->CurrentRider == Character)
		{
			StopHorse();
			Horse->SetAIMovementSpeed(Horse->WalkSpeed);
		}
		Horse->ReleaseRiderReservation(Character);
		if (!IsValid(Character) || Horse->CurrentRider == Character)
		{
			Horse->SetCurrentRider(nullptr);
			Horse->SetRidingState(ERidingState::Unmounted);
		}
	}
	if (IsValid(Character) && bDetachRider)
	{
		Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (bHasCapturedRiderRotationSetting)
		{
			Character->bUseControllerRotationYaw = bPreviousUseControllerRotationYaw;
			bHasCapturedRiderRotationSetting = false;
		}
		if (bRestoreMovement)
		{
			if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
				Capsule->SetCollisionEnabled(PreviousCapsuleCollision);
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
				Movement->StopMovementImmediately();
			}
		}
	}
	if (bPausedBrainForMount)
	{
		if (AEnemyAIController* AI = IsValid(Character) ? Cast<AEnemyAIController>(Character->GetController()) : nullptr)
		{
			if (UBrainComponent* Brain = AI->GetBrainComponent()) Brain->ResumeLogic(TEXT("Horse reservation released"));
		}
		bPausedBrainForMount = false;
	}
	CurrentHorse = nullptr;
	ReservationStartTime = -1000.0f;
	RidingState = ERidingState::Unmounted;
	MountDirection = EHorseMountDirection::None;
	bTransitioning = false;
}
