// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/EnemyCharacter.h"

#include "AI/EnemyAIController.h"
#include "BrainComponent.h"
#include "combat/CombatComponent.h"
#include "riding/EnemyRidingComponent.h"
#include "combat/CombatPositioningComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/DamageReactionComponent.h"
#include "MotionWarpingComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "combat/CombatProjectile.h"
#include "combat/WeaponBase.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<AEnemyCharacter>>> ActiveAttackersByTarget;
}

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));
	CombatPositioningComponent = CreateDefaultSubobject<UCombatPositioningComponent>(TEXT("CombatPositioningComponent"));
	DamageHandlerComponent = CreateDefaultSubobject<UDamageHandlerComponent>(TEXT("DamageHandlerComponent"));
	DamageReactionComponent = CreateDefaultSubobject<UDamageReactionComponent>(TEXT("DamageReactionComponent"));
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));
	EnemyRidingComponent = CreateDefaultSubobject<UEnemyRidingComponent>(TEXT("EnemyRidingComponent"));
	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = true;
		Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
		Movement->MaxWalkSpeed = 250.0f;
		Movement->NavAgentProps.bCanCrouch = true;
	}
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (USkeletalMeshComponent* CharMesh = GetMesh())
	{
		DefaultMeshCollisionProfile = CharMesh->GetCollisionProfileName();
		DefaultMeshRelativeLocation = CharMesh->GetRelativeLocation();
		DefaultMeshRelativeRotation = CharMesh->GetRelativeRotation();
	}
	if (CombatComponent)
	{
		CombatComponent->OnAttackEnded.AddDynamic(this, &AEnemyCharacter::HandleAICombatAttackEnded);
	}
	if (DamageHandlerComponent)
	{
		DamageHandlerComponent->OnDamageTaken.AddDynamic(this, &AEnemyCharacter::HandleAICombatDamageTaken);
	}
	if (ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		if (UCombatComponent* PlayerCombat = PlayerCharacter->FindComponentByClass<UCombatComponent>())
		{
			PlayerCombat->RegisterEncounterEnemy(this);
		}
	}
}

void AEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (RopeRagdollPhase == ERopeRagdollPhase::Recovering)
	{
		UpdateRopeRecovery();
		return;
	}

	if (!bIsBeingRopePulled)
	{
		SetActorTickEnabled(false);
		return;
	}

	AActor* Puller = RopePuller.Get();
	if (!IsValid(Puller) || (DamageHandlerComponent && DamageHandlerComponent->bIsDead))
	{
		EndRopePull();
		return;
	}

	const bool bRagdoll = RopeRagdollPhase == ERopeRagdollPhase::Ragdolling;
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (bRagdoll)
	{
		UpdateRopeRagdollDrive(DeltaSeconds);
		if (Now - RopeRagdollStartTime >= RopeRagdollMaxDuration)
		{
			EndRopePull();
			return;
		}
	}

	// The capsule is always swept toward the puller. For a ragdoll it is only
	// the tow point that the limp body is steered toward.
	const FVector ToPuller = Puller->GetActorLocation() - GetActorLocation();
	const FVector Direction = ToPuller.GetSafeNormal2D();
	const float Distance = ToPuller.Size2D();

	bool bTowFinished = false;
	if (Distance <= RopePullStopDistance || Direction.IsNearlyZero())
	{
		bTowFinished = true;
	}
	else
	{
		const float MoveDistance = FMath::Min(
			FMath::Max(0.0f, RopePullSpeed) * DeltaSeconds,
			Distance - RopePullStopDistance);
		const FRotator FacingRotation(0.0f, Direction.Rotation().Yaw, 0.0f);
		SetActorRotation(FacingRotation);

		FHitResult MoveHit;
		AddActorWorldOffset(Direction * MoveDistance, true, &MoveHit, ETeleportType::None);

		const float RemainingDistance = FVector::Dist2D(GetActorLocation(), Puller->GetActorLocation());
		if (RemainingDistance <= RopePullStopDistance + 2.0f
			|| (MoveHit.IsValidBlockingHit() && RemainingDistance > RopePullStopDistance + 10.0f))
		{
			bTowFinished = true;
		}
	}

	if (!bTowFinished)
	{
		return;
	}

	if (!bRagdoll)
	{
		EndRopePull();
		return;
	}

	// The tow point has stopped. Keep pulling until the body itself has
	// arrived, or give up if it is stuck behind geometry.
	if (!bRopeTowArrived)
	{
		bRopeTowArrived = true;
		RopeTowArrivedTime = Now;
	}
	const float BodyDistance = FVector::Dist2D(GetRopeAttachLocation(), Puller->GetActorLocation());
	if (BodyDistance <= RopePullStopDistance + RopeRagdollArriveTolerance
		|| Now - RopeTowArrivedTime >= RopeRagdollSettleTimeout)
	{
		EndRopePull();
	}
}

bool AEnemyCharacter::BeginRopePull(AActor* Puller, float PullSpeed, float StopDistance)
{
	if (!IsValid(Puller) || Puller == this || bIsBeingRopePulled
		|| RopeRagdollPhase != ERopeRagdollPhase::None
		|| bIsInDamageReaction || (DamageHandlerComponent && DamageHandlerComponent->bIsDead))
	{
		return false;
	}
	if (CombatComponent &&
		(CombatComponent->CurrentCombatState == ECombatState::Dead ||
		 CombatComponent->CurrentCombatState == ECombatState::Finishing ||
		 CombatComponent->CurrentCombatState == ECombatState::Staggered))
	{
		return false;
	}

	RopePuller = Puller;
	RopePullSpeed = FMath::Max(0.0f, PullSpeed);
	RopePullStopDistance = FMath::Max(50.0f, StopDistance);

	if (CombatComponent)
	{
		CombatComponent->StopActiveAttack(true, true, 0.0f);
		CombatComponent->SetGuardMode(false);
	}
	CancelPendingAICombatAction();
	if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(this))
	{
		Mage->CancelPendingMagicAttack();
	}
	if (ABowEnemyCharacter* Archer = Cast<ABowEnemyCharacter>(this))
	{
		Archer->CancelPendingBowAttack();
	}
	ReleaseAICombatSlot();

	if (AEnemyAIController* AIController = Cast<AEnemyAIController>(GetController()))
	{
		AIController->StopMovement();
		AIController->ClearFocus(EAIFocusPriority::Gameplay);
		if (UBrainComponent* Brain = AIController->GetBrainComponent())
		{
			bWasRopePullBrainPaused = Brain->IsPaused();
			Brain->PauseLogic(TEXT("Enemy pulled by rope"));
		}
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		PreviousRopePullMovementMode = Movement->MovementMode;
		PreviousRopePullCustomMovementMode = Movement->CustomMovementMode;
		PreviousRopePullWalkSpeed = Movement->MaxWalkSpeed;
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	if (GetMesh())
	{
		bPreviousRopePullPauseAnims = GetMesh()->bPauseAnims;
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->Montage_Stop(0.0f);
		}
		GetMesh()->bPauseAnims = true;
	}

	bRopeTowArrived = false;
	if (bUseRopeRagdoll && BeginRopeRagdoll(Puller))
	{
		RopePullSpeed *= FMath::Max(0.1f, RopeRagdollPullSpeedScale);
	}

	bIsBeingRopePulled = true;
	SetActorTickEnabled(true);
	return true;
}

void AEnemyCharacter::EndRopePull()
{
	if (!bIsBeingRopePulled)
	{
		return;
	}

	bIsBeingRopePulled = false;
	RopePuller.Reset();
	const bool bDiedDuringPull = DamageHandlerComponent && DamageHandlerComponent->bIsDead;

	if (RopeRagdollPhase == ERopeRagdollPhase::Ragdolling)
	{
		if (!bDiedDuringPull)
		{
			// Hand over to the recovery: it restores movement, then the
			// get-up montage finishes and the AI resumes. Nothing below runs.
			BeginRopeRecovery();
			return;
		}

		// Died while limp: simply stay a ragdoll.
		RopeRagdollPhase = ERopeRagdollPhase::None;
	}

	if (GetMesh())
	{
		// Do not leave a dead character's skeletal mesh paused when ragdoll/death takes over.
		GetMesh()->bPauseAnims = bDiedDuringPull ? false : bPreviousRopePullPauseAnims;
	}
	if (!bDiedDuringPull)
	{
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->SetMovementMode(PreviousRopePullMovementMode, PreviousRopePullCustomMovementMode);
			Movement->MaxWalkSpeed = PreviousRopePullWalkSpeed;
		}

		if (AEnemyAIController* AIController = Cast<AEnemyAIController>(GetController()))
		{
			if (!bWasRopePullBrainPaused)
			{
				if (UBrainComponent* Brain = AIController->GetBrainComponent())
				{
					Brain->ResumeLogic(TEXT("Rope pull finished"));
				}
			}
		}
	}
	bWasRopePullBrainPaused = false;

	SetActorTickEnabled(false);
}

void AEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Being destroyed mid-pull: do not start a get-up on the way out.
	RopeRagdollPhase = ERopeRagdollPhase::None;
	EndRopePull();
	CancelPendingAICombatAction();
	ReleaseAICombatSlot();
	if (CombatComponent)
	{
		CombatComponent->OnAttackEnded.RemoveDynamic(this, &AEnemyCharacter::HandleAICombatAttackEnded);
	}
	if (DamageHandlerComponent)
	{
		DamageHandlerComponent->OnDamageTaken.RemoveDynamic(this, &AEnemyCharacter::HandleAICombatDamageTaken);
	}
	if (ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		if (UCombatComponent* PlayerCombat = PlayerCharacter->FindComponentByClass<UCombatComponent>())
		{
			PlayerCombat->UnregisterEncounterEnemy(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool AEnemyCharacter::TryAcquireAttackSlot(AActor* Target)
{
	if (!IsValid(Target)) return false;
	if (AttackSlotTarget.Get() == Target) return true;
	ReleaseAICombatSlot();

	const TWeakObjectPtr<AActor> TargetKey(Target);
	TArray<TWeakObjectPtr<AEnemyCharacter>>& Slots = ActiveAttackersByTarget.FindOrAdd(TargetKey);
	Slots.RemoveAll([](const TWeakObjectPtr<AEnemyCharacter>& Entry)
	{
		return !Entry.IsValid();
	});
	int32 EffectiveCapacity = FMath::Clamp(MaxAttackersPerTarget, 1, 2);
	for (const TWeakObjectPtr<AEnemyCharacter>& Existing : Slots)
	{
		if (AEnemyCharacter* ExistingEnemy = Existing.Get())
		{
			EffectiveCapacity = FMath::Min(EffectiveCapacity,
				FMath::Clamp(ExistingEnemy->MaxAttackersPerTarget, 1, 2));
		}
	}
	if (Slots.Num() >= EffectiveCapacity)
	{
		return false;
	}

	Slots.AddUnique(TWeakObjectPtr<AEnemyCharacter>(this));
	AttackSlotTarget = Target;
	return true;
}

void AEnemyCharacter::ReleaseAICombatSlot()
{
	AttackSlotTarget.Reset();
	for (auto It = ActiveAttackersByTarget.CreateIterator(); It; ++It)
	{
		It.Value().RemoveAll([this](const TWeakObjectPtr<AEnemyCharacter>& Entry)
		{
			return !Entry.IsValid() || Entry.Get() == this;
		});
		if (It.Value().IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
}

void AEnemyCharacter::QueueAICombatAction(AActor* Target, bool bHeavyAttack)
{
	if (!IsValid(Target) || !CombatComponent || !IsValid(CombatComponent->CurrentWeapon))
	{
		ReleaseAICombatSlot();
		return;
	}
	CancelPendingAICombatAction();

	if (bHeavyAttack)
	{
		const FWeaponConfig& WeaponConfig = CombatComponent->CurrentWeapon->GetConfig();
		bool bHasHeavyAttack = WeaponConfig.bIsHeavyAttack || !WeaponConfig.bIsLightAttack;
		for (const FAttackDamageConfig& AttackConfig : WeaponConfig.AttackDamageConfigs)
		{
			bHasHeavyAttack = bHasHeavyAttack
				|| (AttackConfig.bOverrideAttackType && AttackConfig.bIsHeavyAttack);
		}
		bHeavyAttack = bHasHeavyAttack;
	}

	if (bHeavyAttack)
	{
		if (!IsValid(HeavyAttackTelegraphMontage) || !DamageReactionComponent
			|| !DamageReactionComponent->PlayHitReactionOverride(HeavyAttackTelegraphMontage))
		{
			// Never issue an untelegraphed guard-bypassing heavy attack.
			bHeavyAttack = false;
		}
		else
		{
			PendingAICombatTarget = Target;
			bPendingAIHeavyAttack = true;
			const float TelegraphDuration = HeavyAttackTelegraphDuration > 0.0f
				? HeavyAttackTelegraphDuration : HeavyAttackTelegraphMontage->GetPlayLength();
			GetWorldTimerManager().SetTimer(HeavyAttackTelegraphTimer, this,
				&AEnemyCharacter::ReleaseQueuedAICombatAction,
				FMath::Max(0.05f, TelegraphDuration), false);
			return;
		}
	}

	CombatComponent->HandleAICombatAttack(bHeavyAttack);
	if (CombatComponent->CurrentCombatState == ECombatState::Idle)
	{
		ReleaseAICombatSlot();
	}
}

void AEnemyCharacter::ReleaseQueuedAICombatAction()
{
	AActor* Target = PendingAICombatTarget.Get();
	const bool bHeavyAttack = bPendingAIHeavyAttack;
	PendingAICombatTarget.Reset();
	bPendingAIHeavyAttack = false;

	const UDamageHandlerComponent* TargetDamage = IsValid(Target)
		? Target->FindComponentByClass<UDamageHandlerComponent>() : nullptr;
	if (!IsValid(Target) || (TargetDamage && TargetDamage->bIsDead)
		|| !CombatComponent || (DamageHandlerComponent && DamageHandlerComponent->bIsDead))
	{
		ReleaseAICombatSlot();
		return;
	}

	CombatComponent->HandleAICombatAttack(bHeavyAttack);
	if (CombatComponent->CurrentCombatState == ECombatState::Idle)
	{
		ReleaseAICombatSlot();
	}
}

void AEnemyCharacter::CancelPendingAICombatAction()
{
	GetWorldTimerManager().ClearTimer(HeavyAttackTelegraphTimer);
	PendingAICombatTarget.Reset();
	bPendingAIHeavyAttack = false;
}

void AEnemyCharacter::HandleAICombatAttackEnded()
{
	ReleaseAICombatSlot();
}

void AEnemyCharacter::HandleAICombatDamageTaken(float ActualDamage, AActor* InstigatorActor,
	const FDamageInfo& DamageInfo, const FHitResult& HitResult)
{
	(void)ActualDamage;
	(void)InstigatorActor;
	(void)DamageInfo;
	(void)HitResult;
	CancelPendingAICombatAction();
	ReleaseAICombatSlot();
}

void AEnemyCharacter::PerformAICombatAction(AActor* Target)
{
	if (CombatComponent) CombatComponent->HandleAttackInput();
}

void AGuardEnemyCharacter::UpdateDefensiveCombat(AActor* Target)
{
	if (!CombatComponent || !IsValid(Target) || !GetWorld()) return;

	const float Distance = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Distance > GuardEngageRange)
	{
		if (CombatComponent->GetAnimationState().DefenseState == ECombatDefenseState::Guarding ||
			CombatComponent->GetAnimationState().DefenseState == ECombatDefenseState::Parrying)
		{
			CombatComponent->SetGuardMode(false);
		}
		return;
	}

	if (CombatComponent->CurrentCombatState == ECombatState::Dead ||
		CombatComponent->CurrentCombatState == ECombatState::Finishing ||
		CombatComponent->CurrentCombatState == ECombatState::Staggered)
	{
		return;
	}

	if (CombatComponent->IsRiposteWindowActive())
	{
		return;
	}
	if (CombatComponent->GetAnimationState().DefenseState == ECombatDefenseState::None)
	{
		CombatComponent->SetGuardMode(true);
	}

	UCombatComponent* TargetCombat = Target->FindComponentByClass<UCombatComponent>();
	if (TargetCombat && TargetCombat->CanBeParried()
		&& GetWorld()->GetTimeSeconds() >= NextParryAttemptTime
		&& FMath::FRand() <= FMath::Clamp(ParryAttemptChance, 0.0f, 1.0f))
	{
		CombatComponent->BeginParryAttempt();
		NextParryAttemptTime = GetWorld()->GetTimeSeconds()
			+ FMath::Max(0.05f, ParryAttemptInterval);
	}
}

void AMagicEnemyCharacter::PerformAICombatAction(AActor* Target)
{
	UE_LOG(LogTemp, Log, TEXT("mage enemy: PerformAICombatAction"));
	if (!IsValid(Target) || !IsValid(MagicProjectileClass) || !GetWorld()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextMagicAttackTime || PendingMagicTarget.IsValid()) return;
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (IsValid(MagicAttackMontage) && Anim && Anim->Montage_IsPlaying(MagicAttackMontage)) return;
	PendingMagicTarget = Target;
	//bNeedsRelocationAfterAttack = false;
	UE_LOG(LogTemp, Log, TEXT("mage enemy: Right before if"));
	if (IsValid(MagicAttackMontage) && Anim && Anim->Montage_Play(MagicAttackMontage) > 0.0f)
	{
		UE_LOG(LogTemp, Log, TEXT("mage enemy: inside if"));
		const float FallbackDelay = MagicProjectileFallbackDelay > 0.0f
			? MagicProjectileFallbackDelay : MagicAttackMontage->GetPlayLength();
		GetWorldTimerManager().SetTimer(MagicProjectileFallbackTimer, this,
			&AMagicEnemyCharacter::ReleaseMagicProjectile, FMath::Max(0.05f, FallbackDelay), false);
		return;
	}
	ReleaseMagicProjectile();
}

void AMagicEnemyCharacter::CancelPendingMagicAttack()
{
	GetWorldTimerManager().ClearTimer(MagicProjectileFallbackTimer);
	PendingMagicTarget.Reset();
	ReleaseAICombatSlot();
	if (IsValid(MagicAttackMontage) && GetMesh())
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			if (Anim->Montage_IsPlaying(MagicAttackMontage))
			{
				Anim->Montage_Stop(0.1f, MagicAttackMontage);
			}
		}
	}
}

void AMagicEnemyCharacter::ReleaseMagicProjectile()
{
	GetWorldTimerManager().ClearTimer(MagicProjectileFallbackTimer);
	AActor* Target = PendingMagicTarget.Get();
	PendingMagicTarget.Reset();
	if (!IsValid(Target) || !IsValid(MagicProjectileClass) || !GetWorld())
	{
		ReleaseAICombatSlot();
		return;
	}
	const FVector SpawnLocation = GetMesh() && GetMesh()->DoesSocketExist(ProjectileSpawnSocket)
		? GetMesh()->GetSocketLocation(ProjectileSpawnSocket)
		: GetActorLocation() + GetActorTransform().TransformVectorNoScale(ProjectileSpawnOffset);
	const FVector AimLocation = Target->GetActorLocation() + FVector(0.0f, 0.0f, 55.0f);
	const FRotator AimRotation = (AimLocation - SpawnLocation).Rotation();
	const FTransform SpawnTransform(AimRotation, SpawnLocation);
	ACombatProjectile* Projectile = GetWorld()->SpawnActorDeferred<ACombatProjectile>(
		MagicProjectileClass, SpawnTransform, this, this,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Projectile)
	{
		FProjectileConfig Config = MagicProjectileConfig;
		Config.GravityScale = 0.0f;
		Projectile->InitializeProjectile(Config, (AimLocation - SpawnLocation).GetSafeNormal(), this, nullptr, Target);
		Projectile->FinishSpawning(SpawnTransform);
	}
	NextMagicAttackTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, MagicAttackCooldown);
	//bNeedsRelocationAfterAttack = true;
	ReleaseAICombatSlot();
}

void ABowEnemyCharacter::PerformAICombatAction(AActor* Target)
{
	if (!IsValid(Target) || !CombatComponent || !GetWorld()
		|| CombatComponent->CurrentWeaponType != EWeaponType::Bow
		|| CombatComponent->CurrentCombatState != ECombatState::Idle
		|| GetWorld()->GetTimeSeconds() < NextBowAttackTime)
	{
		return;
	}

	if (AEnemyAIController* AIController = Cast<AEnemyAIController>(GetController()))
	{
		AIController->SetFocus(Target);
	}
	PendingBowTarget = Target;
	CombatComponent->HandleAttackInput();
	if (CombatComponent->CurrentCombatState != ECombatState::DrawingBow)
	{
		PendingBowTarget.Reset();
		return;
	}

	NextBowAttackTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, BowAttackCooldown);
	GetWorldTimerManager().SetTimer(BowReleaseTimer, this, &ABowEnemyCharacter::ReleaseBowShot,
		FMath::Max(0.05f, BowDrawDuration), false);
}

void ABowEnemyCharacter::CancelPendingBowAttack()
{
	GetWorldTimerManager().ClearTimer(BowReleaseTimer);
	ReleaseAICombatSlot();
	PendingBowTarget.Reset();
	if (CombatComponent) CombatComponent->CancelAttackInput();
}

void ABowEnemyCharacter::ReleaseBowShot()
{
	AActor* Target = PendingBowTarget.Get();
	PendingBowTarget.Reset();
	if (!IsValid(Target) || !CombatComponent || CombatComponent->CurrentCombatState != ECombatState::DrawingBow)
	{
		if (CombatComponent) CombatComponent->CancelAttackInput();
		ReleaseAICombatSlot();
		return;
	}
	CombatComponent->HandleAttackReleased();
	ReleaseAICombatSlot();
}

void ABowEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelPendingBowAttack();
	Super::EndPlay(EndPlayReason);
}

float AEnemyCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!DamageHandlerComponent || DamageHandlerComponent->bIsDead || ActualDamage <= 0.0f) return ActualDamage;
	FDamageInfo DamageInfo;
	DamageInfo.BaseDamage = ActualDamage;
	DamageInfo.DamageMultiplier = 1.0f;
	DamageInfo.DamageCauser = DamageCauser;
	if (IsValid(DamageCauser))
	{
		DamageInfo.DamageDirection = (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal();
	}
	DamageInfo.Normalize();
	FHitResult HitResult;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		HitResult = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo;
	}
	DamageHandlerComponent->ApplyDamage(DamageCauser, this, DamageInfo, HitResult);
	return ActualDamage;
}


// =====================================================================
// Rope ragdoll
// =====================================================================

FVector AEnemyCharacter::GetRopeBoneLocation(FName BoneName, const FVector& Fallback) const
{
	const USkeletalMeshComponent* CharMesh = GetMesh();
	if (IsValid(CharMesh) && !BoneName.IsNone() && CharMesh->DoesSocketExist(BoneName))
	{
		return CharMesh->GetSocketLocation(BoneName);
	}
	return Fallback;
}

FVector AEnemyCharacter::GetRopeAttachLocation() const
{
	if (RopeRagdollPhase == ERopeRagdollPhase::Ragdolling)
	{
		const USkeletalMeshComponent* CharMesh = GetMesh();
		if (IsValid(CharMesh) && CharMesh->DoesSocketExist(RopeRagdollAttachBone))
		{
			return CharMesh->GetSocketLocation(RopeRagdollAttachBone);
		}
	}

	const float HalfHeight = GetCapsuleComponent()
		? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	return GetActorLocation() + FVector(0.0f, 0.0f, HalfHeight * 0.35f);
}

bool AEnemyCharacter::BeginRopeRagdoll(AActor* Puller)
{
	USkeletalMeshComponent* CharMesh = GetMesh();
	if (!IsValid(CharMesh) || !CharMesh->GetPhysicsAsset())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Enemy] %s has no physics asset; rope pull falls back to the animation-free pull."), *GetName());
		return false;
	}
	if (!CharMesh->DoesSocketExist(RopeRagdollAttachBone))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Enemy] %s has no bone '%s'; rope pull falls back to the animation-free pull."),
			*GetName(), *RopeRagdollAttachBone.ToString());
		return false;
	}

	// Anims were paused by BeginRopePull, so the ragdoll starts from exactly
	// the pose the enemy was caught in.
	CharMesh->SetCollisionProfileName(RopeRagdollCollisionProfile);
	CharMesh->SetAllBodiesSimulatePhysics(true);
	CharMesh->SetSimulatePhysics(true);
	CharMesh->WakeAllRigidBodies();

	const FVector ToPuller = IsValid(Puller)
		? (Puller->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	CharMesh->SetAllPhysicsLinearVelocity(ToPuller * (RopePullSpeed * RopeRagdollInitialYank), false);

	RopeRagdollPhase = ERopeRagdollPhase::Ragdolling;
	RopeRagdollStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	RopeTowLastLocation = GetActorLocation();
	return true;
}

void AEnemyCharacter::UpdateRopeRagdollDrive(float DeltaSeconds)
{
	USkeletalMeshComponent* CharMesh = GetMesh();
	if (!IsValid(CharMesh) || DeltaSeconds <= SMALL_NUMBER)
	{
		return;
	}

	// The capsule is the tow point. Steer the rope bone to it; the other bodies
	// are dragged along by their joints, so the limbs trail naturally.
	const FVector TowLocation = GetActorLocation();
	const FVector TowVelocity = (TowLocation - RopeTowLastLocation) / DeltaSeconds;
	RopeTowLastLocation = TowLocation;

	const FVector BoneLocation = CharMesh->GetSocketLocation(RopeRagdollAttachBone);
	const FVector BoneVelocity = CharMesh->GetPhysicsLinearVelocity(RopeRagdollAttachBone);

	FVector Desired = TowVelocity + (TowLocation - BoneLocation) * RopeRagdollPullGain;
	Desired = Desired.GetClampedToMaxSize2D(RopeRagdollMaxSpeed);
	Desired.Z = BoneVelocity.Z; // gravity and ground contact decide the height
	CharMesh->SetPhysicsLinearVelocity(Desired, false, RopeRagdollAttachBone);
}

void AEnemyCharacter::BeginRopeRecovery()
{
	USkeletalMeshComponent* CharMesh = GetMesh();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!IsValid(CharMesh) || !IsValid(Capsule))
	{
		RopeRagdollPhase = ERopeRagdollPhase::None;
		SetActorTickEnabled(false);
		return;
	}

	// ---- Which way is the body lying? ----
	const FVector PelvisLocation = GetRopeBoneLocation(RopeRagdollPelvisBone, CharMesh->GetComponentLocation());
	const FVector HeadLocation = GetRopeBoneLocation(RopeRagdollHeadBone, PelvisLocation + FVector::UpVector * 60.0f);
	const FVector LeftArmLocation = GetRopeBoneLocation(RopeRagdollLeftArmBone, PelvisLocation - FVector::RightVector * 20.0f);
	const FVector RightArmLocation = GetRopeBoneLocation(RopeRagdollRightArmBone, PelvisLocation + FVector::RightVector * 20.0f);

	const FVector SpineUp = (HeadLocation - PelvisLocation).GetSafeNormal();
	const FVector BodyRight = (RightArmLocation - LeftArmLocation).GetSafeNormal();
	// Upright: right (Y) x up (Z) = forward (X), so this is the direction the belly faces.
	const FVector BellyDirection = FVector::CrossProduct(BodyRight, SpineUp).GetSafeNormal();
	const bool bFaceUp = BellyDirection.Z > 0.0f;

	// Face down: stand up facing the way the head points.
	// Face up: sit up facing the way the feet point.
	FVector FacingDirection = (HeadLocation - PelvisLocation).GetSafeNormal2D();
	if (FacingDirection.IsNearlyZero())
	{
		FacingDirection = BellyDirection.GetSafeNormal2D();
	}
	else if (bFaceUp)
	{
		FacingDirection = -FacingDirection;
	}
	const float GetUpYaw = (FacingDirection.IsNearlyZero() ? GetActorRotation().Yaw : FacingDirection.Rotation().Yaw)
		+ RopeGetUpYawOffset;

	UE_LOG(LogTemp, Log, TEXT("[Enemy] %s rope ragdoll ended: %s (belly.z=%.2f)."),
		*GetName(), bFaceUp ? TEXT("face up") : TEXT("face down"), BellyDirection.Z);

	// ---- Where does the capsule go? Under the pelvis, on the floor. ----
	FVector NewLocation = PelvisLocation;
	{
		FHitResult Floor;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RopeRagdollGround), false, this);
		if (GetWorld() && GetWorld()->LineTraceSingleByChannel(
			Floor, PelvisLocation + FVector::UpVector * 80.0f, PelvisLocation - FVector::UpVector * 300.0f,
			ECC_Visibility, Params))
		{
			NewLocation = Floor.ImpactPoint + FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() + 2.0f);
		}
	}

	// ---- Save the ragdoll pose, then hand the mesh back to the capsule. ----
	if (UAnimInstance* Anim = CharMesh->GetAnimInstance())
	{
		Anim->SavePoseSnapshot(RopeRagdollSnapshotName);
	}

	CharMesh->SetAllBodiesSimulatePhysics(false);
	CharMesh->SetSimulatePhysics(false);
	CharMesh->SetCollisionProfileName(DefaultMeshCollisionProfile);
	CharMesh->AttachToComponent(Capsule, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	CharMesh->SetRelativeLocationAndRotation(DefaultMeshRelativeLocation, DefaultMeshRelativeRotation);
	SetActorLocationAndRotation(NewLocation, FRotator(0.0f, GetUpYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);

	CharMesh->bPauseAnims = bPreviousRopePullPauseAnims;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(PreviousRopePullMovementMode, PreviousRopePullCustomMovementMode);
		Movement->MaxWalkSpeed = PreviousRopePullWalkSpeed;
	}

	// ---- Get up. The AI stays paused until the montage is over. ----
	RopeRagdollPhase = ERopeRagdollPhase::Recovering;
	RopeRecoveryStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	RopeRagdollSnapshotBlend = 1.0f;
	ActiveRopeGetUpMontage.Reset();

	UAnimMontage* GetUpMontage = bFaceUp ? RopeGetUpFromBackMontage.Get() : RopeGetUpFromFrontMontage.Get();
	if (!IsValid(GetUpMontage))
	{
		GetUpMontage = bFaceUp ? RopeGetUpFromFrontMontage.Get() : RopeGetUpFromBackMontage.Get();
	}
	if (UAnimInstance* Anim = CharMesh->GetAnimInstance())
	{
		if (IsValid(GetUpMontage) && Anim->Montage_Play(GetUpMontage) > 0.0f)
		{
			ActiveRopeGetUpMontage = GetUpMontage;
			FOnMontageEnded EndDelegate;
			EndDelegate.BindUObject(this, &AEnemyCharacter::OnRopeGetUpMontageEnded);
			Anim->Montage_SetEndDelegate(EndDelegate, GetUpMontage);
		}
	}
	if (!ActiveRopeGetUpMontage.IsValid())
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Enemy] %s has no get-up montage; recovering without one."), *GetName());
	}

	SetActorTickEnabled(true);
}

void AEnemyCharacter::UpdateRopeRecovery()
{
	if (DamageHandlerComponent && DamageHandlerComponent->bIsDead)
	{
		FinishRopeRecovery(false);
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float Elapsed = Now - RopeRecoveryStartTime;
	RopeRagdollSnapshotBlend = 1.0f - FMath::Clamp(
		Elapsed / FMath::Max(0.01f, RopeGetUpSnapshotBlendTime), 0.0f, 1.0f);

	// Without a montage there is nothing to wait for once the blend is done.
	if (!ActiveRopeGetUpMontage.IsValid() && Elapsed >= RopeGetUpSnapshotBlendTime)
	{
		FinishRopeRecovery(true);
	}
}

void AEnemyCharacter::OnRopeGetUpMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	(void)bInterrupted;
	if (RopeRagdollPhase == ERopeRagdollPhase::Recovering && Montage == ActiveRopeGetUpMontage.Get())
	{
		// Also reached when a hit reaction interrupts the get-up. The AI then resumes
		// and the reaction plays on top of it.
		FinishRopeRecovery(true);
	}
}

void AEnemyCharacter::FinishRopeRecovery(bool bResumeAI)
{
	if (RopeRagdollPhase != ERopeRagdollPhase::Recovering)
	{
		return;
	}

	RopeRagdollPhase = ERopeRagdollPhase::None;
	RopeRagdollSnapshotBlend = 0.0f;
	ActiveRopeGetUpMontage.Reset();

	const bool bDead = DamageHandlerComponent && DamageHandlerComponent->bIsDead;
	if (bResumeAI && !bDead && !bWasRopePullBrainPaused)
	{
		if (AEnemyAIController* AIController = Cast<AEnemyAIController>(GetController()))
		{
			if (UBrainComponent* Brain = AIController->GetBrainComponent())
			{
				Brain->ResumeLogic(TEXT("Rope get-up finished"));
			}
		}
	}
	bWasRopePullBrainPaused = false;

	if (!bIsBeingRopePulled)
	{
		SetActorTickEnabled(false);
	}
}
