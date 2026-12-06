// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/DamageReactionComponent.h"
#include "riding/RidingComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "MotionWarpingComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "combat/CombatComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/WeaponBase.h"
#include "combat/EnemyCharacter.h"
#include "AI/EnemyAIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DamageEvents.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "GameFramework/ForceFeedbackParameters.h"
#include "GameFramework/PlayerController.h"

UDamageReactionComponent::UDamageReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDamageReactionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		BoundDamageHandler = Owner->FindComponentByClass<UDamageHandlerComponent>();
	}

	if (BoundDamageHandler)
	{
		BoundDamageHandler->OnDamageTaken.AddDynamic(
			this, &UDamageReactionComponent::HandleDamageTaken);
		BoundDamageHandler->OnDeath.AddDynamic(
			this, &UDamageReactionComponent::HandleDeath);
	}
}

void UDamageReactionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bFinisherActive && IsValid(FinisherCameraActor) && ActiveFinisherCameraShot.bFollowCharacters)
	{
		UpdateFinisherCamera();
	}
}

void UDamageReactionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BoundDamageHandler)
	{
		BoundDamageHandler->OnDamageTaken.RemoveDynamic(
			this, &UDamageReactionComponent::HandleDamageTaken);
		BoundDamageHandler->OnDeath.RemoveDynamic(
			this, &UDamageReactionComponent::HandleDeath);
	}
	EndFinisher(true);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FinisherCameraDestroyTimer);
		World->GetTimerManager().ClearTimer(DefenseTimeDilationTimer);
	}
	RestoreDefenseTimeDilation();
	DestroyFinisherCamera();
	Super::EndPlay(EndPlayReason);
}

UAnimMontage* UDamageReactionComponent::FindBestHitReaction(
	const FDamageInfo& DamageInfo) const
{
	return FindBestReaction(HitReactions, DamageInfo);
}

UAnimMontage* UDamageReactionComponent::FindBestReaction(
	const TArray<FDamageReactionMontage>& ReactionSet,
	const FDamageInfo& DamageInfo) const
{
	const FDamageReactionMontage* BestMatch = nullptr;
	int32 BestSpecificity = INDEX_NONE;

	for (const FDamageReactionMontage& Candidate : ReactionSet)
	{
		if (!IsValid(Candidate.Montage))
		{
			continue;
		}

		if (Candidate.bMatchWeaponType && Candidate.WeaponType != DamageInfo.WeaponType)
		{
			continue;
		}
		if (Candidate.bMatchHitLocation && Candidate.HitLocation != DamageInfo.HitLocation)
		{
			continue;
		}
		if (Candidate.bMatchHitDirection && Candidate.HitDirection != DamageInfo.HitDirection)
		{
			continue;
		}

		const int32 Specificity = static_cast<int32>(Candidate.bMatchWeaponType)
			+ static_cast<int32>(Candidate.bMatchHitLocation)
			+ static_cast<int32>(Candidate.bMatchHitDirection);

		if (Specificity > BestSpecificity)
		{
			BestSpecificity = Specificity;
			BestMatch = &Candidate;
		}
	}

	return BestMatch ? BestMatch->Montage.Get() : nullptr;
}

bool UDamageReactionComponent::PlayReaction(UAnimMontage* Montage, float PreviousMontageBlendOutTime)
{
	if (!IsValid(Montage))
	{
		return false;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!IsValid(Character) || !Character->GetMesh())
	{
		return false;
	}

	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		return false;
	}

	// Any hit reaction interrupts the rope's pre-throw stance. If the rope has
	// already been released, CancelRopeAction preserves its active simulation.
	if (UCombatComponent* Combat = Character->FindComponentByClass<UCombatComponent>())
	{
		Combat->CancelRopeAction(true);
	}

	if (IsValid(ActiveReactionMontage) && AnimInstance->Montage_IsPlaying(ActiveReactionMontage))
	{
		AnimInstance->Montage_Stop(FMath::Max(0.0f, PreviousMontageBlendOutTime), ActiveReactionMontage);
	}

	const float PlayedDuration = AnimInstance->Montage_Play(Montage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);
	if (PlayedDuration > 0.0f)
	{
		ActiveReactionMontage = Montage;
		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Character))
		{
			Enemy->bIsInDamageReaction = true;
			if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
				Movement->StopMovementImmediately();
			if (AEnemyAIController* AIController = Cast<AEnemyAIController>(Enemy->GetController()))
			{
				AIController->StopMovement();
				if (UBrainComponent* Brain = AIController->GetBrainComponent())
					Brain->PauseLogic(TEXT("Enemy hit reaction montage"));
			}
		}
		FOnMontageEnded EndDelegate;
		EndDelegate.BindUObject(this, &UDamageReactionComponent::HandleReactionMontageEnded);
		AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
		return true;
	}
	return false;
}

void UDamageReactionComponent::HandleReactionMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage != ActiveReactionMontage) return;
	ActiveReactionMontage = nullptr;
	if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(GetOwner()))
	{
		Enemy->bIsInDamageReaction = false;
		if (UCombatComponent* Combat = Enemy->FindComponentByClass<UCombatComponent>())
		{
			Combat->ResumeHeldGuard();
		}
		const bool bEnemyDead = Enemy->DamageHandlerComponent && Enemy->DamageHandlerComponent->bIsDead;
		if (!bEnemyDead && !Enemy->bIsInDamageReaction)
		{
			if (AEnemyAIController* AIController = Cast<AEnemyAIController>(Enemy->GetController()))
				if (UBrainComponent* Brain = AIController->GetBrainComponent())
					Brain->ResumeLogic(TEXT("Enemy hit reaction montage ended"));
		}
	}
	else if (AActor* OwnerActor = GetOwner())
	{
		if (UCombatComponent* Combat = OwnerActor->FindComponentByClass<UCombatComponent>())
		{
			Combat->ResumeHeldGuard();
		}
	}
}

bool UDamageReactionComponent::PlayHitReactionOverride(UAnimMontage* Montage)
{
	return !bDeathHandled && IsValid(Montage)
		&& PlayReaction(Montage, HitReactionBlendOutTime);
}

void UDamageReactionComponent::PlayDefenseFeedback(AWeaponBase* Weapon,
	const FVector& ImpactLocation, bool bParry, bool bPerfectParry)
{
	if (!IsValid(Weapon) || !GetWorld()) return;
	const FWeaponConfig& Config = Weapon->GetConfig();
	UNiagaraSystem* Effect = bParry ? Config.ParryNiagara.Get() : Config.GuardBlockNiagara.Get();
	USoundBase* Sound = bParry ? Config.ParrySound.Get() : Config.GuardBlockSound.Get();
	if (IsValid(Effect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, ImpactLocation);
	}
	if (IsValid(Sound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, ImpactLocation);
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (!IsValid(PlayerController)) continue;
		if (DefenseCameraShakeClass)
		{
			PlayerController->ClientStartCameraShake(DefenseCameraShakeClass, DefenseCameraShakeScale);
		}
		if (IsValid(DefenseForceFeedbackEffect))
		{
			FForceFeedbackParameters FeedbackParameters;
			FeedbackParameters.bLooping = false;
			FeedbackParameters.bIgnoreTimeDilation = false;
			FeedbackParameters.bPlayWhilePaused = false;
			FeedbackParameters.Tag = TEXT("CombatDefense");
			PlayerController->ClientPlayForceFeedback(DefenseForceFeedbackEffect, FeedbackParameters);
		}
	}

	if (bPerfectParry)
	{
		ApplyDefenseTimeDilation(PerfectParrySlowMotionDuration, PerfectParryTimeDilation);
	}
	else
	{
		ApplyDefenseTimeDilation(bParry ? ParryHitStopDuration : BlockHitStopDuration, DefenseHitStopTimeDilation);
	}
}

void UDamageReactionComponent::PlayGuardBreakFeedback(AWeaponBase* Weapon, const FVector& ImpactLocation)
{
	if (!IsValid(Weapon) || !GetWorld()) return;
	const FWeaponConfig& Config = Weapon->GetConfig();
	if (IsValid(Config.GuardBreakNiagara))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Config.GuardBreakNiagara, ImpactLocation);
	}
	if (IsValid(Config.GuardBreakSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Config.GuardBreakSound, ImpactLocation);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (!IsValid(PlayerController)) continue;
		if (DefenseCameraShakeClass)
		{
			PlayerController->ClientStartCameraShake(DefenseCameraShakeClass, DefenseCameraShakeScale);
		}
		if (IsValid(DefenseForceFeedbackEffect))
		{
			FForceFeedbackParameters FeedbackParameters;
			FeedbackParameters.bLooping = false;
			FeedbackParameters.bIgnoreTimeDilation = false;
			FeedbackParameters.bPlayWhilePaused = false;
			FeedbackParameters.Tag = TEXT("CombatDefense");
			PlayerController->ClientPlayForceFeedback(DefenseForceFeedbackEffect, FeedbackParameters);
		}
	}
	ApplyDefenseTimeDilation(GuardBreakHitStopDuration, DefenseHitStopTimeDilation);
}

void UDamageReactionComponent::ApplyDefenseTimeDilation(float Duration, float TimeDilation)
{
	if (!GetWorld() || Duration <= 0.0f) return;
	const float SafeDilation = FMath::Clamp(TimeDilation, 0.01f, 1.0f);
	if (!bDefenseTimeDilationActive)
	{
		PreviousGlobalTimeDilation = UGameplayStatics::GetGlobalTimeDilation(this);
		bDefenseTimeDilationActive = true;
	}
	UGameplayStatics::SetGlobalTimeDilation(this, SafeDilation);
	GetWorld()->GetTimerManager().ClearTimer(DefenseTimeDilationTimer);
	GetWorld()->GetTimerManager().SetTimer(DefenseTimeDilationTimer, this,
		&UDamageReactionComponent::RestoreDefenseTimeDilation,
		Duration / SafeDilation, false);
}

void UDamageReactionComponent::RestoreDefenseTimeDilation()
{
	if (!bDefenseTimeDilationActive) return;
	UGameplayStatics::SetGlobalTimeDilation(this, PreviousGlobalTimeDilation);
	bDefenseTimeDilationActive = false;
}

void UDamageReactionComponent::HandleDamageTaken(
	float ActualDamage, AActor* InstigatorActor,
	const FDamageInfo& DamageInfo, const FHitResult& HitResult)
{
	if (bDeathHandled || ActualDamage <= 0.0f || DamageInfo.bIsDamageOverTime || DamageInfo.bSuppressHitReaction)
	{
		return;
	}

	if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(GetOwner()))
	{
		Mage->CancelPendingMagicAttack();
	}

	// Guard-break montage owns the reaction pose, but damage still cancels pending enemy actions.
	if (UCombatComponent* Combat = GetOwner()
		? GetOwner()->FindComponentByClass<UCombatComponent>() : nullptr)
	{
		if (Combat->GetAnimationState().DefenseState == ECombatDefenseState::GuardBroken)
		{
			return;
		}
	}

	UAnimMontage* HitMontage = FindBestHitReaction(DamageInfo);
	if (AActor* OwnerActor = GetOwner())
	{
		if (URidingComponent* Riding = OwnerActor->FindComponentByClass<URidingComponent>())
		{
			if (Riding->IsMounted())
			{
				UAnimMontage* RiderMontage = FindBestReaction(RiderHitReactions, DamageInfo);
				if (IsValid(RiderMontage))
				{
					HitMontage = RiderMontage;
				}
				else if (IsValid(MountedHitReactionMontage))
				{
					HitMontage = MountedHitReactionMontage;
				}
			}
		}
	}
	PlayReaction(HitMontage, HitReactionBlendOutTime);
}

bool UDamageReactionComponent::TryParry(AActor* Attacker, AWeaponBase* AttackingWeapon, const FHitResult& HitResult)
{
	if (bDeathHandled || !IsValid(Attacker) || !IsValid(AttackingWeapon) || !GetOwner())
	{
		return false;
	}

	UCombatComponent* DefenderCombat = GetOwner()->FindComponentByClass<UCombatComponent>();
	UCombatComponent* AttackerCombat = Attacker->FindComponentByClass<UCombatComponent>();
	if (!DefenderCombat || !DefenderCombat->IsParryAttemptActive()
		|| !AttackerCombat || !AttackerCombat->CanBeParried()
		|| !DefenderCombat->IsWithinParryArc(Attacker->GetActorLocation() - GetOwner()->GetActorLocation()))
	{
		return false;
	}

	AWeaponBase* DefenderWeapon = DefenderCombat->CurrentWeapon;
	if (!IsValid(DefenderWeapon)) return false;

	// Cancel the attack transaction first. This invalidates montage callbacks and closes
	// the trace before any damage delegate can trigger another reaction or hit presentation.
	AttackerCombat->StopActiveAttack(true, true, ParryAttackStopBlendOutDuration);
	if (AEnemyCharacter* EnemyAttacker = Cast<AEnemyCharacter>(Attacker))
	{
		EnemyAttacker->ReleaseAICombatSlot();
	}
	if (AMagicEnemyCharacter* Mage = Cast<AMagicEnemyCharacter>(Attacker))
	{
		Mage->CancelPendingMagicAttack();
	}

	const bool bPerfectParry = DefenderCombat->NotifyParrySucceeded();
	PlayDefenseFeedback(DefenderWeapon,
		HitResult.ImpactPoint.IsNearlyZero() ? HitResult.Location : HitResult.ImpactPoint,
		true, bPerfectParry);

	const FWeaponConfig& DefenderConfig = DefenderWeapon->GetConfig();
	const FWeaponConfig& AttackerConfig = AttackingWeapon->GetConfig();

	FDamageInfo ParryDamage;
	ParryDamage.BaseDamage = DefenderConfig.ParryDamage;
	ParryDamage.PoiseDamage = DefenderConfig.ParryPoiseDamage;
	ParryDamage.bSuppressHitReaction = true;
	ParryDamage.DamageCategory = EDamageCategory::Physical;
	ParryDamage.DamageCauser = GetOwner();
	ParryDamage.InstigatorWeapon = DefenderWeapon;
	ParryDamage.WeaponType = DefenderWeapon->GetWeaponType();
	ParryDamage.DamageDirection = (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal();
	ParryDamage.bCriticalRollResolved = true;
	ParryDamage.Normalize();

	FHitResult ParryHit;
	ParryHit.Location = Attacker->GetActorLocation();
	ParryHit.ImpactPoint = Attacker->GetActorLocation();

	// Start the dedicated attacker reaction before applying parry damage. Damage application
	// can trigger poise-break/death delegates and alter combat state in the same call stack.
	// The ordinary damage reaction is suppressed on ParryDamage, so this remains the
	// single presentation path for a successful parry.
	UDamageHandlerComponent* AttackerDamageState =
		Attacker->FindComponentByClass<UDamageHandlerComponent>();
	if ((!AttackerDamageState || !AttackerDamageState->bIsDead)
		&& IsValid(AttackerConfig.AttackerParriedMontage.Get()))
	{
		if (UDamageReactionComponent* AttackerReaction =
			Attacker->FindComponentByClass<UDamageReactionComponent>())
		{
			if (!AttackerReaction->PlayHitReactionOverride(AttackerConfig.AttackerParriedMontage.Get()))
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[DamageReaction] Failed to play AttackerParriedMontage '%s' on '%s'. Check the montage slot/skeleton and the attacker's AnimInstance."),
					*GetNameSafe(AttackerConfig.AttackerParriedMontage.Get()), *GetNameSafe(Attacker));
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[DamageReaction] '%s' has no DamageReactionComponent; cannot play AttackerParriedMontage."),
				*GetNameSafe(Attacker));
		}
	}
	else if (!IsValid(AttackerConfig.AttackerParriedMontage.Get()))
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("[DamageReaction] No AttackerParriedMontage configured on weapon '%s'."),
			*GetNameSafe(AttackingWeapon));
	}

	if (AttackerDamageState)
	{
		AttackerDamageState->ApplyDamage(GetOwner(), Attacker, ParryDamage, ParryHit);
	}
	else
	{
		FPointDamageEvent Event(ParryDamage.GetCalculatedRawDamage(), ParryHit, FVector::UpVector, nullptr);
		Attacker->TakeDamage(ParryDamage.GetCalculatedRawDamage(), Event,
			GetOwner()->GetInstigatorController(), GetOwner());
	}

	return true;
}

bool UDamageReactionComponent::ResolveIncomingHit(AActor* Attacker,
	AWeaponBase* AttackingWeapon, FDamageInfo& DamageInfo, const FHitResult& HitResult, bool bAllowParry)
{
	if (!IsValid(Attacker) || !GetOwner() || Attacker == GetOwner()) return false;

	// All damage sources resolve critical chance before defense, exactly once.
	DamageInfo.Normalize();
	if (!DamageInfo.bCriticalRollResolved)
	{
		DamageInfo.bIsCriticalHit = DamageInfo.CriticalChance > 0.0f
			&& FMath::FRand() < DamageInfo.CriticalChance;
		DamageInfo.bCriticalRollResolved = true;
	}

	if (bAllowParry && IsValid(AttackingWeapon)
		&& TryParry(Attacker, AttackingWeapon, HitResult))
	{
		return true;
	}

	UCombatComponent* DefenderCombat = GetOwner()->FindComponentByClass<UCombatComponent>();
	if (!DefenderCombat) return false;

	// Ranged impacts can block, but cannot extend or preserve a melee parry attempt.
	if (!bAllowParry && DefenderCombat->IsParryAttemptActive())
	{
		DefenderCombat->EndParryAttempt(false);
	}
	if (!DefenderCombat->IsGuarding()) return false;

	// DamageDirection is the direction of travel toward the defender.
	FVector ToAttacker = -DamageInfo.DamageDirection.GetSafeNormal2D();
	if (ToAttacker.IsNearlyZero())
	{
		ToAttacker = (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
	}
	const bool bHitFromFront = DefenderCombat->IsWithinGuardArc(ToAttacker);
	const bool bBypassesGuard =
		(DamageInfo.bIsHeavyAttack && DefenderCombat->bHeavyHitsBypassGuard) ||
		(DamageInfo.bIsCriticalHit && DefenderCombat->bCriticalHitsBypassGuard);

	if (bBypassesGuard || !bHitFromFront)
	{
		DefenderCombat->TriggerGuardBreak(HitResult.ImpactPoint.IsNearlyZero()
			? HitResult.Location : HitResult.ImpactPoint);
		return false;
	}

	// A successful block has its own defender-side impact reaction. Keep it weapon-specific
	// so sword, hammer, spear, and unarmed guards can use different recoil animations.
	if (UDamageReactionComponent* DefenderReactions = GetOwner()->FindComponentByClass<UDamageReactionComponent>())
	{
		DefenderReactions->PlayDefenseFeedback(DefenderCombat->CurrentWeapon,
			HitResult.ImpactPoint.IsNearlyZero() ? HitResult.Location : HitResult.ImpactPoint, false, false);

		if (IsValid(DefenderCombat->CurrentWeapon))
		{
			UAnimMontage* GuardBlockMontage =
				DefenderCombat->CurrentWeapon->GetConfig().GuardBlockMontage.Get();
			if (IsValid(GuardBlockMontage))
			{
				DefenderReactions->PlayHitReactionOverride(GuardBlockMontage);
			}
		}
	}

	// Guard stamina is represented by poise. A block consumes poise but no health.
	if (UDamageHandlerComponent* DamageHandler = GetOwner()->FindComponentByClass<UDamageHandlerComponent>())
	{
		DamageHandler->ApplyPoiseDamage(DamageInfo.PoiseDamage, Attacker);
	}
	return true;
}

void UDamageReactionComponent::HandleDeath(AActor* KillerActor)
{
	if (bDeathHandled)
	{
		return;
	}

	FDamageInfo DeathDamageInfo;
	if (BoundDamageHandler)
	{
		DeathDamageInfo = BoundDamageHandler->LastDamageInfo;
	}

	// The attacker owns the simple encounter list and coordinates the paired animation.
	if (IsValid(KillerActor))
	{
		UCombatComponent* KillerCombat = KillerActor->FindComponentByClass<UCombatComponent>();
		if (KillerCombat && KillerCombat->IsLastLivingEncounterEnemy(GetOwner()))
		{
			UDamageReactionComponent* KillerReactions =
				KillerActor->FindComponentByClass<UDamageReactionComponent>();
			if (KillerReactions && KillerReactions->TryPlayFinisher(GetOwner(), DeathDamageInfo))
			{
				bDeathHandled = true;
				KillerCombat->UnregisterEncounterEnemy(GetOwner());
				return;
			}
		}

		if (KillerCombat)
		{
			KillerCombat->UnregisterEncounterEnemy(GetOwner());
		}
	}

	if (bFinisherActive)
	{
		EndFinisher(true);
	}
	bDeathHandled = true;

	// Capture the mounted state before HandleRiderDeath detaches the rider and
	// changes RidingState to Falling. Death reaction selection must use the state
	// at the moment the killing blow was handled, not the post-transition state.
	bool bDiedWhileMounted = false;
	if (AActor* OwnerActor = GetOwner())
	{
		if (URidingComponent* Riding = OwnerActor->FindComponentByClass<URidingComponent>())
		{
			bDiedWhileMounted = Riding->IsMounted();
			if (bDiedWhileMounted)
			{
				Riding->HandleRiderDeath();
			}
		}
	}

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCombatComponent* Combat = Character->FindComponentByClass<UCombatComponent>())
		{
			Combat->EnterDeadState();
		}

		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->DisableMovement();
		}
	}

	UAnimMontage* SelectedDeathMontage = FindBestReaction(DeathReactions, DeathDamageInfo);
	if (bDiedWhileMounted)
	{
		UAnimMontage* RiderDeathMontage = FindBestReaction(RiderDeathReactions, DeathDamageInfo);
		if (IsValid(RiderDeathMontage))
		{
			SelectedDeathMontage = RiderDeathMontage;
		}
		else if (IsValid(MountedDeathMontage))
		{
			SelectedDeathMontage = MountedDeathMontage;
		}
	}
	UAnimMontage* FinalDeathMontage;
	if (IsValid(SelectedDeathMontage))
	{
		FinalDeathMontage = SelectedDeathMontage;
	}
	else
	{
		FinalDeathMontage = DeathMontage.Get();
	}
	PlayReaction(FinalDeathMontage, DeathBlendOutTime);
	if (bRagdollOnDeath)
	{
		ACharacter* Character = Cast<ACharacter>(GetOwner());
		UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
				if (IsValid(FinalDeathMontage) && Anim && Anim->Montage_IsPlaying(FinalDeathMontage))
		{
			// Hand off at the start of the final blend-out, before the AnimBP restores locomotion.
			FOnMontageBlendingOutStarted BlendOutDelegate;
			BlendOutDelegate.BindLambda([this](UAnimMontage*, bool) { ActivateRagdoll(); });
			Anim->Montage_SetBlendingOutDelegate(BlendOutDelegate, FinalDeathMontage);
		}
		else
		{
			ActivateRagdoll();
		}
	}
}

bool UDamageReactionComponent::TryPlayFinisher(AActor* Victim, const FDamageInfo& KillingBlow)
{
	ACharacter* AttackerCharacter = Cast<ACharacter>(GetOwner());
	ACharacter* VictimCharacter = Cast<ACharacter>(Victim);
	if (bFinisherActive || !IsValid(AttackerCharacter) || !IsValid(VictimCharacter)
		|| KillingBlow.bIsDamageOverTime || KillingBlow.WeaponType == EWeaponType::Bow
		|| !KillingBlow.InstigatorWeapon.IsValid())
	{
		return false;
	}

	// Finisher eligibility is based on combat state and encounter registration, not controller type.
	APlayerController* PlayerController = Cast<APlayerController>(AttackerCharacter->GetController());
	UCombatComponent* AttackerCombat = AttackerCharacter->FindComponentByClass<UCombatComponent>();
	UDamageReactionComponent* VictimReactions = VictimCharacter->FindComponentByClass<UDamageReactionComponent>();
	UDamageHandlerComponent* VictimDamage = VictimCharacter->FindComponentByClass<UDamageHandlerComponent>();
	if (!AttackerCombat || !VictimReactions || !VictimDamage
		|| !VictimDamage->bIsDead || !AttackerCombat->IsLastLivingEncounterEnemy(Victim))
	{
		return false;
	}

	EFinisherDirection IncomingDirection = EFinisherDirection::All;
	switch (KillingBlow.HitDirection)
	{
	case EDamageHitDirection::Front: IncomingDirection = EFinisherDirection::Front; break;
	case EDamageHitDirection::Back: IncomingDirection = EFinisherDirection::Back; break;
	case EDamageHitDirection::Left: IncomingDirection = EFinisherDirection::Left; break;
	case EDamageHitDirection::Right: IncomingDirection = EFinisherDirection::Right; break;
	default: break;
	}

	TArray<const FFinisherMontagePair*> ExactDirectionPairs;
	TArray<const FFinisherMontagePair*> UniversalPairs;
	for (const FFinisherMontagePair& Pair : FinisherMontages)
	{
		if (Pair.WeaponType != KillingBlow.WeaponType
			|| !IsValid(Pair.AttackerMontage) || !IsValid(Pair.VictimMontage))
		{
			continue;
		}
		if (Pair.Direction == IncomingDirection && IncomingDirection != EFinisherDirection::All)
		{
			ExactDirectionPairs.Add(&Pair);
		}
		else if (Pair.Direction == EFinisherDirection::All)
		{
			UniversalPairs.Add(&Pair);
		}
	}

	const TArray<const FFinisherMontagePair*>& MatchingPairs =
		ExactDirectionPairs.IsEmpty() ? UniversalPairs : ExactDirectionPairs;
	if (MatchingPairs.IsEmpty())
	{
		return false;
	}

	const FFinisherMontagePair* SelectedPair = MatchingPairs[FMath::RandRange(0, MatchingPairs.Num() - 1)];
	UAnimInstance* AttackerAnim = AttackerCharacter->GetMesh()
		? AttackerCharacter->GetMesh()->GetAnimInstance() : nullptr;
	UAnimInstance* VictimAnim = VictimCharacter->GetMesh()
		? VictimCharacter->GetMesh()->GetAnimInstance() : nullptr;
	if (!AttackerAnim || !VictimAnim)
	{
		return false;
	}

	AttackerCombat->EnterFinisherState();
	bFinisherActive = true;
	FinisherVictim = VictimCharacter;
	FinisherController = PlayerController;
	if (PlayerController)
	{
		PreviousViewTarget = PlayerController->GetViewTarget();
		PlayerController->SetIgnoreMoveInput(true);
		PlayerController->SetIgnoreLookInput(true);
	}
	ActiveFinisherAttackerMontage = SelectedPair->AttackerMontage;
	ActiveFinisherVictimMontage = SelectedPair->VictimMontage;
	bAttackerFinisherEnded = false;
	bVictimFinisherEnded = false;

	// Set both participant targets before either montage starts. The anchored participant's
	// target is its current transform, allowing its own notify window to cancel root-motion drift.
	if (SelectedPair->bUseMotionWarping)
	{
		UMotionWarpingComponent* AttackerWarping = AttackerCharacter->FindComponentByClass<UMotionWarpingComponent>();
		UMotionWarpingComponent* VictimWarping = VictimCharacter->FindComponentByClass<UMotionWarpingComponent>();
		if (!IsValid(AttackerWarping) || !IsValid(VictimWarping)
			|| SelectedPair->AttackerWarpTargetName.IsNone() || SelectedPair->VictimWarpTargetName.IsNone())
		{
			EndFinisher(true);
			return false;
		}

		const FTransform AttackerWorld = AttackerCharacter->GetActorTransform();
		const FTransform VictimWorld = VictimCharacter->GetActorTransform();
		FTransform AttackerTarget = AttackerWorld;
		FTransform VictimTarget = VictimWorld;

		if (SelectedPair->WarpSubject == EFinisherWarpSubject::Attacker)
		{
			// Authored transform is VictimRelativeToAttacker. Invert it to position the attacker
			// relative to the anchored victim.
			const FTransform AttackerRelativeToVictim = SelectedPair->VictimRelativeToAttacker.Inverse();
			AttackerTarget = AttackerRelativeToVictim * VictimWorld;
		}
		else
		{
			// Keep the attacker anchored and move the victim to the authored relative transform.
			VictimTarget = SelectedPair->VictimRelativeToAttacker * AttackerWorld;
		}

		AttackerWarping->AddOrUpdateWarpTargetFromTransform(SelectedPair->AttackerWarpTargetName, AttackerTarget);
		VictimWarping->AddOrUpdateWarpTargetFromTransform(SelectedPair->VictimWarpTargetName, VictimTarget);
		ActiveFinisherAttackerWarpingComponent = AttackerWarping;
		ActiveFinisherVictimWarpingComponent = VictimWarping;
		ActiveFinisherAttackerWarpTargetName = SelectedPair->AttackerWarpTargetName;
		ActiveFinisherVictimWarpTargetName = SelectedPair->VictimWarpTargetName;
	}
	const float AttackerDuration = AttackerAnim->Montage_Play(ActiveFinisherAttackerMontage);
	if (AttackerDuration <= 0.0f)
	{
		EndFinisher(true);
		return false;
	}

	const float VictimDuration = VictimAnim->Montage_Play(ActiveFinisherVictimMontage);
	if (VictimDuration <= 0.0f)
	{
		EndFinisher(true);
		return false;
	}

	FOnMontageEnded AttackerEndDelegate;
	AttackerEndDelegate.BindUObject(this, &UDamageReactionComponent::HandleFinisherMontageEnded);
	AttackerAnim->Montage_SetEndDelegate(AttackerEndDelegate, ActiveFinisherAttackerMontage);

	FOnMontageEnded VictimEndDelegate;
	VictimEndDelegate.BindUObject(this, &UDamageReactionComponent::HandleFinisherMontageEnded);
	VictimAnim->Montage_SetEndDelegate(VictimEndDelegate, ActiveFinisherVictimMontage);
	// A paired finisher victim needs the same pose-preserving physics handoff as a normal death.
	TWeakObjectPtr<UDamageReactionComponent> WeakVictimReactions(VictimReactions);
	FOnMontageBlendingOutStarted VictimBlendOutDelegate;
	VictimBlendOutDelegate.BindLambda([WeakVictimReactions](UAnimMontage*, bool)
	{
		if (WeakVictimReactions.IsValid()) WeakVictimReactions->ActivateRagdoll();
	});
	VictimAnim->Montage_SetBlendingOutDelegate(VictimBlendOutDelegate, ActiveFinisherVictimMontage);

	// The victim's normal death montage is suppressed; the paired finisher montage owns the death pose.
	VictimReactions->bDeathHandled = true;
	VictimReactions->ActiveReactionMontage = ActiveFinisherVictimMontage;
	if (UCombatComponent* VictimCombat = VictimCharacter->FindComponentByClass<UCombatComponent>())
	{
		VictimCombat->EnterDeadState();
	}
	if (UCharacterMovementComponent* VictimMovement = VictimCharacter->GetCharacterMovement())
	{
		VictimMovement->StopMovementImmediately();
		// Flying mode keeps CharacterMovement active for root-motion montages without gravity.
		VictimMovement->SetMovementMode(MOVE_Flying);
	}
	if (AController* VictimController = VictimCharacter->GetController())
	{
		VictimController->StopMovement();
		VictimController->SetIgnoreMoveInput(true);
	}

	// Cinematic presentation is opt-in per montage pair. Otherwise the gameplay camera is untouched.
	if (SelectedPair->bUseCinematicCamera)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(FinisherCameraDestroyTimer);
			DestroyFinisherCamera();
			ActiveFinisherCameraShot = SelectedPair->CameraShot;
			ActiveFinisherCameraBlendOutTime = ActiveFinisherCameraShot.BlendOutTime;
			FinisherCameraActor = World->SpawnActor<ACameraActor>();
			if (FinisherCameraActor)
			{
				if (UCameraComponent* Camera = FinisherCameraActor->GetCameraComponent())
				{
					Camera->SetFieldOfView(FMath::Clamp(ActiveFinisherCameraShot.FieldOfView, 5.0f, 150.0f));
				}
				UpdateFinisherCamera();
				SetComponentTickEnabled(ActiveFinisherCameraShot.bFollowCharacters);
				if (PlayerController)
				{
					PlayerController->SetViewTargetWithBlend(FinisherCameraActor,
						FMath::Max(0.0f, ActiveFinisherCameraShot.BlendInTime));
				}
			}
		}
	}

	return true;
}

void UDamageReactionComponent::HandleFinisherMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (!bFinisherActive) return;

	if (bInterrupted)
	{
		EndFinisher(true);
		return;
	}

	if (Montage == ActiveFinisherAttackerMontage)
	{
		bAttackerFinisherEnded = true;
	}
	else if (Montage == ActiveFinisherVictimMontage)
	{
		bVictimFinisherEnded = true;
	}

	if (bAttackerFinisherEnded && bVictimFinisherEnded)
	{
		EndFinisher(false);
	}
}

void UDamageReactionComponent::EndFinisher(bool bStopMontages)
{
	if (!bFinisherActive) return;
	bFinisherActive = false;

	ACharacter* AttackerCharacter = Cast<ACharacter>(GetOwner());
	ACharacter* VictimCharacter = FinisherVictim.Get();

	if (!bStopMontages && IsValid(VictimCharacter))
	{
		if (UDamageReactionComponent* VictimReactions = VictimCharacter->FindComponentByClass<UDamageReactionComponent>())
		{
			if (VictimReactions->bRagdollOnDeath) VictimReactions->ActivateRagdoll();
		}
	}

	if (bStopMontages)
	{
		if (AttackerCharacter && AttackerCharacter->GetMesh())
		{
			if (UAnimInstance* Anim = AttackerCharacter->GetMesh()->GetAnimInstance())
			{
				if (IsValid(ActiveFinisherAttackerMontage))
				{
					Anim->Montage_Stop(0.1f, ActiveFinisherAttackerMontage);
				}
			}
		}
		if (VictimCharacter && VictimCharacter->GetMesh())
		{
			if (UAnimInstance* Anim = VictimCharacter->GetMesh()->GetAnimInstance())
			{
				if (IsValid(ActiveFinisherVictimMontage))
				{
					Anim->Montage_Stop(0.1f, ActiveFinisherVictimMontage);
				}
			}
		}
	}

	SetComponentTickEnabled(false);
	if (APlayerController* Controller = FinisherController.Get())
	{
		// Only request a camera blend when this finisher actually switched to a cinematic camera.
		if (IsValid(FinisherCameraActor))
		{
			if (AActor* RestoreTarget = PreviousViewTarget.Get())
			{
				Controller->SetViewTargetWithBlend(RestoreTarget, ActiveFinisherCameraBlendOutTime);
			}
		}
		Controller->SetIgnoreMoveInput(false);
		Controller->SetIgnoreLookInput(false);
	}

	// Remove only the two targets owned by this finisher. Other combat warp targets remain untouched.
	if (ActiveFinisherAttackerWarpingComponent.IsValid() && !ActiveFinisherAttackerWarpTargetName.IsNone())
	{
		ActiveFinisherAttackerWarpingComponent->RemoveWarpTarget(ActiveFinisherAttackerWarpTargetName);
	}
	if (ActiveFinisherVictimWarpingComponent.IsValid() && !ActiveFinisherVictimWarpTargetName.IsNone())
	{
		ActiveFinisherVictimWarpingComponent->RemoveWarpTarget(ActiveFinisherVictimWarpTargetName);
	}
	ActiveFinisherAttackerWarpingComponent.Reset();
	ActiveFinisherVictimWarpingComponent.Reset();
	ActiveFinisherAttackerWarpTargetName = NAME_None;
	ActiveFinisherVictimWarpTargetName = NAME_None;

	if (IsValid(FinisherCameraActor))
	{
		if (GetWorld() && ActiveFinisherCameraBlendOutTime > 0.0f && FinisherController.IsValid())
		{
			GetWorld()->GetTimerManager().SetTimer(
				FinisherCameraDestroyTimer, this, &UDamageReactionComponent::DestroyFinisherCamera,
				ActiveFinisherCameraBlendOutTime, false);
		}
		else
		{
			DestroyFinisherCamera();
		}
	}

	if (AttackerCharacter)
	{
		if (UCombatComponent* Combat = AttackerCharacter->FindComponentByClass<UCombatComponent>())
		{
			Combat->ExitFinisherState();
		}
	}

	FinisherVictim.Reset();
	FinisherController.Reset();
	PreviousViewTarget.Reset();
	ActiveFinisherAttackerMontage = nullptr;
	ActiveFinisherVictimMontage = nullptr;
	bAttackerFinisherEnded = false;
	bVictimFinisherEnded = false;
}

void UDamageReactionComponent::UpdateFinisherCamera()
{
	ACharacter* AttackerCharacter = Cast<ACharacter>(GetOwner());
	ACharacter* VictimCharacter = FinisherVictim.Get();
	if (!IsValid(FinisherCameraActor) || !IsValid(AttackerCharacter) || !IsValid(VictimCharacter))
	{
		return;
	}

	const FVector Midpoint = (AttackerCharacter->GetActorLocation()
		+ VictimCharacter->GetActorLocation()) * 0.5f;
	const FVector Offset = VictimCharacter->GetActorTransform().TransformVectorNoScale(
		ActiveFinisherCameraShot.RelativeOffset);
	const FVector CameraLocation = Midpoint + Offset;

	FVector LookAtLocation = Midpoint;
	switch (ActiveFinisherCameraShot.LookAt)
	{
	case EFinisherCameraLookAt::Attacker:
		LookAtLocation = AttackerCharacter->GetActorLocation();
		break;
	case EFinisherCameraLookAt::Victim:
		LookAtLocation = VictimCharacter->GetActorLocation();
		break;
	default:
		break;
	}
	LookAtLocation += ActiveFinisherCameraShot.LookAtOffset;
	FinisherCameraActor->SetActorLocationAndRotation(
		CameraLocation, (LookAtLocation - CameraLocation).Rotation());
}

void UDamageReactionComponent::DestroyFinisherCamera()
{
	if (IsValid(FinisherCameraActor))
	{
		FinisherCameraActor->Destroy();
	}
	FinisherCameraActor = nullptr;
}

void UDamageReactionComponent::ActivateRagdoll()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!IsValid(Character) || !Character->GetMesh() || Character->GetMesh()->IsSimulatingPhysics()) return;

	// The blending-out delegate fires while the death montage still owns the pose.
	// Enable full-body simulation at that handoff; the mesh then remains in physics control.
	Character->GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	Character->GetMesh()->SetAllBodiesSimulatePhysics(true);
	Character->GetMesh()->SetSimulatePhysics(true);
	Character->GetMesh()->WakeAllRigidBodies();
	if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
}

void UDamageReactionComponent::ResetReactionState()
{
	EndFinisher(true);
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(DefenseTimeDilationTimer);
	RestoreDefenseTimeDilation();
	bDeathHandled = false;

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (Character->GetMesh())
		{
			if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
			{
				if (IsValid(ActiveReactionMontage))
				{
					AnimInstance->Montage_Stop(0.0f, ActiveReactionMontage);
				}
			}
		}
	}

	ActiveReactionMontage = nullptr;
}
