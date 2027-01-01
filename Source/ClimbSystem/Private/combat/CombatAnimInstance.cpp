// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/CombatAnimInstance.h"
#include "combat/CombatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "riding/RidingComponent.h"
#include "riding/EnemyRidingComponent.h"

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

	if (URidingComponent* Riding = IsValid(Character) ? Character->FindComponentByClass<URidingComponent>() : nullptr)
	{
		RidingState = Riding->RidingState;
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

	const FVector Velocity = Character->GetVelocity();
	GroundSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Size();
	bIsMoving = GroundSpeed > 3.0f;

	if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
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
