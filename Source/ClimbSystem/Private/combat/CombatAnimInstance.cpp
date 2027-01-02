// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/CombatAnimInstance.h"
#include "combat/CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "riding/RidingComponent.h"
#include "riding/EnemyRidingComponent.h"
#include "riding/HorseCharacter.h"
#include "climb/ClimbRuntimeComponent.h"

void UCombatAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	RefreshCachedReferences();
}

void UCombatAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	APawn* PawnOwner = TryGetPawnOwner();
	ACharacter* Character = Cast<ACharacter>(PawnOwner);
	// The rider is unpossessed while mounted, but its attached mesh AnimBP must
	// continue reading riding/hiding state from the owning rider actor.
	if (!Character) Character = Cast<ACharacter>(GetOwningActor());
	if (CachedCharacter.Get() != Character || !CachedCombatComponent.IsValid())
	{
		RefreshCachedReferences();
	}

	AHorseCharacter* MountedHorse = nullptr;
	if (URidingComponent* Riding = IsValid(Character) ? Character->FindComponentByClass<URidingComponent>() : nullptr)
	{
		RidingState = Riding->RidingState;
		if (Riding->IsMounted()) MountedHorse = Riding->GetCurrentHorse();
		MountDirection = Riding->MountDirection;
		bIsHorseHiding = Riding->bIsHorseHiding && Riding->IsMounted();
		HorseHidingState = Riding->IsMounted() ? Riding->HorseHidingState : EHorseHidingState::NotHiding;
		HorseHideSide = bIsHorseHiding ? Riding->HorseHideSide : EHorseHideSide::None;
	}
	else if (UEnemyRidingComponent* EnemyRiding = IsValid(Character)
		? Character->FindComponentByClass<UEnemyRidingComponent>() : nullptr)
	{
		RidingState = EnemyRiding->RidingState;
		MountDirection = EnemyRiding->MountDirection;
		if (EnemyRiding->IsMounted()) MountedHorse = EnemyRiding->GetCurrentHorse();
		bIsHorseHiding = false;
		HorseHidingState = EHorseHidingState::NotHiding;
		HorseHideSide = EHorseHideSide::None;
	}
	else
	{
		RidingState = ERidingState::Unmounted;
		MountDirection = EHorseMountDirection::None;
		bIsHorseHiding = false;
		HorseHidingState = EHorseHidingState::NotHiding;
		HorseHideSide = EHorseHideSide::None;
	}

	if (UClimbRuntimeComponent* Climb = IsValid(Character)
		? Character->FindComponentByClass<UClimbRuntimeComponent>() : nullptr)
	{
		bIsClimbing = Climb->IsClimbing();
		ClimbRuntimeState = Climb->GetRuntimeState();
		const FClimbAnimationState State = Climb->GetAnimationState();
		ClimbMovementType = State.MovementType;
		ClimbHandSide = State.HandSide;
		ClimbDirection = State.Direction;
	}
	else
	{
		bIsClimbing = false;
		ClimbRuntimeState = EClimbRuntimeState::Inactive;
		ClimbMovementType = EClimbMovementType::None;
		ClimbHandSide = EClimbHandSide::Right;
		ClimbDirection = FVector2D::ZeroVector;
	}

	if (UCombatComponent* Combat = CachedCombatComponent.Get())
	{
		RopeActionState = Combat->GetRopeActionState();
		const FCombatAnimationState PreviousState = CombatAnimationState;
		const FCombatAnimationState NewState = Combat->GetAnimationState();
		CombatAnimationState = NewState;

		if (LastAnimationStateRevision != NewState.Revision)
		{
			OnCombatAnimationStateChanged(PreviousState, NewState);
			LastAnimationStateRevision = NewState.Revision;
		}
	}
	else
	{
		RopeActionState = ERopeActionState::None;
		CombatAnimationState = FCombatAnimationState();
	}

	Character = CachedCharacter.Get();
	if (!IsValid(Character))
	{
		GroundSpeed = 0.0f;
		bIsMoving = false;
		bIsFalling = false;
		bIsAccelerating = false;
		return;
	}

	// Attached riders may have near-zero actor velocity. Use the mount's velocity
	// so rider locomotion/pose graphs receive the actual mounted movement speed.
	const FVector Velocity = IsValid(MountedHorse) ? MountedHorse->GetVelocity() : Character->GetVelocity();
	GroundSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Size();
	bIsMoving = GroundSpeed > 3.0f;

	const UCharacterMovementComponent* Movement = IsValid(MountedHorse)
		? MountedHorse->GetCharacterMovement() : Character->GetCharacterMovement();
	if (IsValid(Movement))
	{
		bIsFalling = Movement->IsFalling();
		bIsAccelerating = !Movement->GetCurrentAcceleration().IsNearlyZero();
	}
	else
	{
		bIsFalling = false;
		bIsAccelerating = false;
	}
}

UCombatComponent* UCombatAnimInstance::GetCombatComponent() const
{
	return CachedCombatComponent.Get();
}

void UCombatAnimInstance::RefreshCachedReferences()
{
	LastAnimationStateRevision = INDEX_NONE;
	ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character) Character = Cast<ACharacter>(GetOwningActor());
	CachedCharacter = Character;
	CachedCombatComponent = IsValid(Character) ? Character->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!CachedCombatComponent.IsValid())
	{
		LastAnimationStateRevision = INDEX_NONE;
	}
}
