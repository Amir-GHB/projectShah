// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#include "AI/BTTask_EnemyEngageTarget.h"
#include "AI/EnemyAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "combat/EnemyCharacter.h"
#include "combat/CombatComponent.h"
#include "combat/CombatPositioningComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/WeaponBase.h"
#include "riding/RidingComponent.h"
#include "riding/EnemyRidingComponent.h"
#include "riding/HorseCharacter.h"
#include "Components/CapsuleComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

uint16 UBTTask_EnemyEngageTarget::GetInstanceMemorySize() const { return sizeof(FEngageMemory); }

UBTTask_EnemyEngageTarget::UBTTask_EnemyEngageTarget()
{
	NodeName = TEXT("Engage Target");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_EnemyEngageTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	*reinterpret_cast<FEngageMemory*>(NodeMemory) = FEngageMemory();
	return EBTNodeResult::InProgress;
}

void UBTTask_EnemyEngageTarget::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FEngageMemory& Memory = *reinterpret_cast<FEngageMemory*>(NodeMemory);
	AEnemyAIController* Controller = Cast<AEnemyAIController>(OwnerComp.GetAIOwner());
	AEnemyCharacter* Enemy = Controller ? Cast<AEnemyCharacter>(Controller->GetPawn()) : nullptr;
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey)) : nullptr;
	// When the player mounts, AI perception correctly sees the possessed horse pawn.
	// Combat must address the rider, while movement/approach logic can still find the horse.
	AHorseCharacter* PerceivedTargetHorse = Cast<AHorseCharacter>(Target);
	if (IsValid(PerceivedTargetHorse) && PerceivedTargetHorse->RidingState == ERidingState::Mounted
		&& IsValid(PerceivedTargetHorse->CurrentRider))
	{
		Target = PerceivedTargetHorse->CurrentRider;
	}

	const UDamageHandlerComponent* TargetDamageHandler = IsValid(Target)
		? Target->FindComponentByClass<UDamageHandlerComponent>() : nullptr;
	const bool bTargetDead = TargetDamageHandler && TargetDamageHandler->bIsDead;

	if (Controller && Enemy && (Enemy->bIsInDamageReaction ||
		(Enemy->CombatComponent &&
			(Enemy->CombatComponent->CurrentCombatState == ECombatState::Staggered ||
			 Enemy->CombatComponent->GetAnimationState().DefenseState == ECombatDefenseState::GuardBroken ||
			 Enemy->CombatComponent->IsParryAttemptActive()))))
	{
		Controller->StopMovement();
		if (Enemy && Enemy->EnemyRidingComponent) Enemy->EnemyRidingComponent->StopHorse();
		return;
	}

	if (!Controller || !Enemy || !IsValid(Target) || bTargetDead ||
		(Enemy->DamageHandlerComponent && Enemy->DamageHandlerComponent->bIsDead))
	{
		if (Controller)
		{
			if (bTargetDead) Controller->ClearCurrentTarget();
			Controller->StopMovement();
		}
		if (Enemy && Enemy->CombatComponent)
		{
			Enemy->ReleaseAICombatSlot();
			Enemy->CombatComponent->CancelAttackInput();
			Enemy->CombatComponent->StopActiveAttack(true, true, 0.1f);
		}
		if (Enemy)
		{
			Enemy->CancelPendingAICombatAction();
			if (Enemy->EnemyRidingComponent) Enemy->EnemyRidingComponent->StopHorse();
		}
		if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(Enemy))
		{
			Mage->CancelPendingMagicAttack();
		}
		if (ABowEnemyCharacter* Archer = Cast<ABowEnemyCharacter>(Enemy))
		{
			Archer->CancelPendingBowAttack();
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (AGuardEnemyCharacter* GuardEnemy = Cast<AGuardEnemyCharacter>(Enemy))
	{
		GuardEnemy->UpdateDefensiveCombat(Target);
	}

	// Mounted AI keeps the enemy controller and behavior tree. Its riding component
	// forwards the approach movement to the horse, so normal target selection and
	// combat-slot coordination remain unchanged.
	UEnemyRidingComponent* EnemyRiding = Enemy->EnemyRidingComponent;
	if (EnemyRiding && EnemyRiding->IsMounted())
	{
		AHorseCharacter* OwnHorse = EnemyRiding->GetCurrentHorse();
		if (!IsValid(OwnHorse))
		{
			EnemyRiding->ReleaseHorse(true);
			return;
		}

		Controller->SetFocus(Target);
		AHorseCharacter* TargetHorse = nullptr;
		if (const URidingComponent* PlayerRiding = Target->FindComponentByClass<URidingComponent>())
		{
			if (PlayerRiding->IsMounted()) TargetHorse = PlayerRiding->GetCurrentHorse();
		}
		if (const UEnemyRidingComponent* OtherEnemyRiding = Target->FindComponentByClass<UEnemyRidingComponent>())
		{
			if (OtherEnemyRiding->IsMounted()) TargetHorse = OtherEnemyRiding->GetCurrentHorse();
		}

		FVector AttackLocation = Target->GetActorLocation();
		float StopDistance = FMath::Max(Enemy->AttackRange, EnemyRiding->MountedStopDistance);
		if (IsValid(TargetHorse))
		{
			const FVector TargetRight = TargetHorse->GetActorRightVector();
			const float Side = FVector::DotProduct(OwnHorse->GetActorLocation() - TargetHorse->GetActorLocation(), TargetRight);
			AttackLocation = TargetHorse->GetActorLocation() + TargetRight * (Side >= 0.0f ? 1.0f : -1.0f) * 230.0f;
			StopDistance = 20.0f;
		}

		if (!EnemyRiding->DriveHorseTowardLocation(AttackLocation, StopDistance, DeltaSeconds))
			return;

		Memory.bHasMoveGoal = false;
		Memory.bMountedApproachActive = true;
		Memory.AttackCooldown = FMath::Max(0.0f, Memory.AttackCooldown - DeltaSeconds);
		if (Memory.AttackCooldown <= 0.0f && !Enemy->HasPendingAICombatAction()
			&& Enemy->CombatComponent && Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
		{
			const bool bGuardCanAttack = !Cast<AGuardEnemyCharacter>(Enemy)
				|| Enemy->CombatComponent->IsRiposteWindowActive();
			if (bGuardCanAttack && Enemy->TryAcquireAttackSlot(Target))
			{
				UAnimMontage* RiderAttackMontage = IsValid(TargetHorse) && IsValid(Enemy->CombatComponent->CurrentWeapon)
					? Enemy->CombatComponent->CurrentWeapon->GetConfig().MountedTargetAttackMontage : nullptr;
				if (IsValid(RiderAttackMontage))
				{
					Enemy->CombatComponent->HandleAICombatAttack(false, RiderAttackMontage);
					if (Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
						Enemy->ReleaseAICombatSlot();
				}
				else if (Cast<AGuardEnemyCharacter>(Enemy))
				{
					Enemy->CombatComponent->HandleAICombatAttack(false);
					if (Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
						Enemy->ReleaseAICombatSlot();
				}
				else
				{
					const bool bHeavy = FMath::FRand() <= FMath::Clamp(Enemy->HeavyAttackChance, 0.0f, 1.0f);
					Enemy->QueueAICombatAction(Target, bHeavy);
					if (!Enemy->HasPendingAICombatAction()
						&& Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
						Enemy->ReleaseAICombatSlot();
				}
			}
			Memory.AttackCooldown = FMath::Max(0.05f, Enemy->AttackRetryInterval);
		}
		return;
	}

	// Melee enemies use a dedicated approach point beside the horse when the player is mounted.
	// Archers and mages deliberately retain their existing ranged-combat behavior.
	const bool bIsRangedArchetype = Cast<ABowEnemyCharacter>(Enemy) || Cast<AMagicEnemyCharacter>(Enemy);
	const URidingComponent* TargetRiding = Target->FindComponentByClass<URidingComponent>();
	const UEnemyRidingComponent* TargetEnemyRiding = Target->FindComponentByClass<UEnemyRidingComponent>();
	AHorseCharacter* TargetHorse = TargetRiding && TargetRiding->IsMounted()
		? TargetRiding->GetCurrentHorse()
		: (TargetEnemyRiding && TargetEnemyRiding->IsMounted() ? TargetEnemyRiding->GetCurrentHorse() : nullptr);
	UAnimMontage* MountedTargetMontage = nullptr;
	if (!bIsRangedArchetype && Enemy->CombatComponent
		&& Enemy->CombatComponent->CurrentWeaponType != EWeaponType::Bow
		&& IsValid(Enemy->CombatComponent->CurrentWeapon))
	{
		MountedTargetMontage = Enemy->CombatComponent->CurrentWeapon->GetConfig().MountedTargetAttackMontage;
	}

	if (IsValid(TargetHorse) && IsValid(MountedTargetMontage))
	{
		Controller->SetFocus(Target);
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
			Movement->MaxWalkSpeed = Enemy->PursuitWalkSpeed;

		const FVector HorseRight = TargetHorse->GetActorRightVector();
		const FVector HorseLocation = TargetHorse->GetActorLocation();
		const FVector LeftPoint = HorseLocation - HorseRight * MountedTargetSideOffset;
		const FVector RightPoint = HorseLocation + HorseRight * MountedTargetSideOffset;
		const FVector EnemyLocation = Enemy->GetActorLocation();
		const FVector MountedAttackPoint = FVector::DistSquared2D(EnemyLocation, LeftPoint)
			<= FVector::DistSquared2D(EnemyLocation, RightPoint) ? LeftPoint : RightPoint;
		const float SideDistance = FVector::Dist2D(EnemyLocation, MountedAttackPoint);
		const FVector ToRider = Target->GetActorLocation() - EnemyLocation;
		if (!ToRider.IsNearlyZero())
		{
			const FRotator DesiredRotation(0.0f, ToRider.Rotation().Yaw, 0.0f);
			Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), DesiredRotation, DeltaSeconds, 8.0f));
		}

		Memory.bMountedApproachActive = true;
		if (SideDistance > MountedTargetAttackRange)
		{
			if (FVector::DistSquared2D(Memory.MountedMoveGoal, MountedAttackPoint) > FMath::Square(MoveUpdateDistance)
				|| Controller->GetMoveStatus() == EPathFollowingStatus::Idle)
			{
				Controller->MoveToLocation(MountedAttackPoint, FMath::Max(35.0f, MountedTargetAttackRange * 0.35f),
					true, true, true);
				Memory.MountedMoveGoal = MountedAttackPoint;
			}
			return;
		}

		Controller->StopMovement();
		Memory.bHasMoveGoal = false;
		Memory.AttackCooldown = FMath::Max(0.0f, Memory.AttackCooldown - DeltaSeconds);
		if (Memory.AttackCooldown <= 0.0f && !Enemy->HasPendingAICombatAction()
			&& Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
		{
			const bool bGuardCanAttack = !Cast<AGuardEnemyCharacter>(Enemy)
				|| Enemy->CombatComponent->IsRiposteWindowActive();
			if (bGuardCanAttack && Enemy->TryAcquireAttackSlot(Target))
			{
				Enemy->CombatComponent->HandleAICombatAttack(false, MountedTargetMontage);
				if (Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
					Enemy->ReleaseAICombatSlot();
			}
			Memory.AttackCooldown = FMath::Max(0.05f, Enemy->AttackRetryInterval);
		}
		return;
	}
	if (Memory.bMountedApproachActive)
	{
		Controller->StopMovement();
		Memory.bHasMoveGoal = false;
		Memory.MountedMoveGoal = FVector::ZeroVector;
		Memory.bMountedApproachActive = false;
	}

	float DesiredRange = Enemy->AttackRange;

	if (const ABowEnemyCharacter* Archer = Cast<ABowEnemyCharacter>(Enemy))
	{
		DesiredRange *= FMath::Max(1.0f, Archer->PreferredCombatDistanceMultiplier);
	}

	const FVector EnemyLocation = Enemy->GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();
	const float Distance = FVector::Dist2D(EnemyLocation, TargetLocation);
	Controller->SetFocus(Target);
	if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		Movement->MaxWalkSpeed = Enemy->PursuitWalkSpeed;
	const FVector ToTarget = TargetLocation - EnemyLocation;
	const UCombatPositioningComponent* Positioning =
		Enemy->FindComponentByClass<UCombatPositioningComponent>();
	if (!ToTarget.IsNearlyZero() && (!Positioning || !Positioning->IsAttackPositioningActive()))
	{
		const FRotator DesiredRotation(0.0f, ToTarget.Rotation().Yaw, 0.0f);
		Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(), DesiredRotation, DeltaSeconds, 8.0f));
	}

	if (Distance > DesiredRange)
	{
		if (!Memory.bHasMoveGoal ||
			FVector::DistSquared2D(Memory.LastMoveGoal, TargetLocation) > FMath::Square(MoveUpdateDistance) ||
			Controller->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			Controller->MoveToActor(Target, FMath::Max(60.0f, DesiredRange * 0.85f), true, true, true);
			Memory.LastMoveGoal = TargetLocation;
			Memory.bHasMoveGoal = true;
		}
		return;
	}

	Controller->StopMovement();
	Memory.bHasMoveGoal = false;

	Memory.AttackCooldown = FMath::Max(0.0f, Memory.AttackCooldown - DeltaSeconds);
	if (Memory.AttackCooldown <= 0.0f && !Enemy->HasPendingAICombatAction()
		&& Enemy->CombatComponent && Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
	{
		if (Enemy->TryAcquireAttackSlot(Target))
		{
			if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(Enemy))
			{
				UE_LOG(LogTemp, Log, TEXT("Task Engage: its mage!!"));
				Mage->PerformAICombatAction(Target);
				if (!Mage->HasPendingMagicAttack()) Enemy->ReleaseAICombatSlot();
			}
			else if (ABowEnemyCharacter* Archer = Cast<ABowEnemyCharacter>(Enemy))
			{
				Archer->PerformAICombatAction(Target);
				if (!Archer->HasPendingBowAttack()) Enemy->ReleaseAICombatSlot();
			}
			else if (!Cast<AGuardEnemyCharacter>(Enemy))
			{
				const bool bRequestHeavy = FMath::FRand() <= FMath::Clamp(Enemy->HeavyAttackChance, 0.0f, 1.0f);
				Enemy->QueueAICombatAction(Target, bRequestHeavy);
				if (!Enemy->HasPendingAICombatAction()
					&& Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
				{
					Enemy->ReleaseAICombatSlot();
				}
			}
			else
			{
				if (Enemy->CombatComponent->IsRiposteWindowActive())
				{
					Enemy->QueueAICombatAction(Target, false);
					if (Enemy->CombatComponent->CurrentCombatState == ECombatState::Idle)
					{
						Enemy->ReleaseAICombatSlot();
					}
				}
				else
				{
					Enemy->ReleaseAICombatSlot();
				}
			}
		}
		Memory.AttackCooldown = FMath::Max(0.05f, Enemy->AttackRetryInterval);
	}
}

EBTNodeResult::Type UBTTask_EnemyEngageTarget::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AEnemyAIController* Controller = Cast<AEnemyAIController>(OwnerComp.GetAIOwner()))
	{
		Controller->StopMovement();
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Controller->GetPawn()))
		{
			if (Enemy->CombatComponent)
			{
				Enemy->CombatComponent->CancelAttackInput();
				Enemy->CombatComponent->SetGuardMode(false);
			}
			Enemy->CancelPendingAICombatAction();
			Enemy->ReleaseAICombatSlot();
			if (Enemy->EnemyRidingComponent) Enemy->EnemyRidingComponent->StopHorse();
			if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(Enemy))
				Mage->CancelPendingMagicAttack();
			if (ABowEnemyCharacter* Archer = Cast<ABowEnemyCharacter>(Enemy))
				Archer->CancelPendingBowAttack();
		}
	}
	return Super::AbortTask(OwnerComp, NodeMemory);
}
