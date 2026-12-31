// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/SearchingEyeExposureComponent.h"

#include "combat/CombatCharacterBase.h"
#include "combat/CombatComponent.h"
#include "combat/CombatTypes.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/SearchingEye.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "riding/HorseCharacter.h"

USearchingEyeExposureComponent::USearchingEyeExposureComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool USearchingEyeExposureComponent::BeginCaughtSequence(
	ASearchingEye* SourceEye,
	float Duration,
	float InDamagePerTick,
	float DamageInterval)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UWorld* World = GetWorld();
	if (bIsCaught || !World || World->GetTimeSeconds() < ImmuneUntilTime
		|| !IsValid(SourceEye) || !IsValid(Character) || Duration <= 0.0f)
	{
		return false;
	}

	CachedDamageHandler = Character->FindComponentByClass<UDamageHandlerComponent>();
	if (!CachedDamageHandler)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SearchingEye] %s has no DamageHandlerComponent, so it takes no damage."),
			*Character->GetName());
	}

	bIsCaught = true;
	ActiveSourceEye = SourceEye;
	RemainingCaptureTime = Duration;
	DamagePerTick = FMath::Max(0.0f, InDamagePerTick);
	DamageIntervalSeconds = FMath::Max(0.05f, DamageInterval);
	TimeUntilNextDamage = DamageIntervalSeconds;

	// While riding, the horse holds the player controller.
	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	ACharacter* Mount = Cast<AHorseCharacter>(Character->GetAttachParentActor());
	if (!PC && Mount)
	{
		PC = Cast<APlayerController>(Mount->GetController());
	}
	if (PC)
	{
		PC->SetIgnoreMoveInput(true);
		InputLockedController = PC;
	}

	LockMovement(Character);
	LockMovement(Mount);
	SetComponentTickEnabled(true);

	ImmunityDuration = SourceEye->RecoveryWindow;
	ActiveMontage = Mount ? SourceEye->MountedCaughtMontage : SourceEye->CaughtMontage;
	// Cancel attacks and aiming first, so they cannot override the caught animation.
	SetCombatLocked(true);
	PlayCaughtMontage();

	OnCaughtStarted.Broadcast(SourceEye);

	// Apply the first pulse immediately, then continue at the configured interval.
	ApplyExposureDamage();
	return true;
}

void USearchingEyeExposureComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsCaught)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!IsValid(Character) || (IsValid(CachedDamageHandler) && CachedDamageHandler->bIsDead))
	{
		EndCaughtSequence();
		return;
	}

	// Re-apply every frame: riding, rope and climb code can restore movement mid-capture.
	LockMovement(Character);
	LockMovement(Cast<AHorseCharacter>(Character->GetAttachParentActor()));

	// Replays the montage if it ended early or something else replaced it.
	PlayCaughtMontage();

	const float ActiveTime = FMath::Min(DeltaTime, RemainingCaptureTime);
	RemainingCaptureTime -= ActiveTime;
	TimeUntilNextDamage -= ActiveTime;
	while (bIsCaught && TimeUntilNextDamage <= 0.0f)
	{
		TimeUntilNextDamage += DamageIntervalSeconds;
		ApplyExposureDamage();
	}

	if (RemainingCaptureTime <= 0.0f)
	{
		EndCaughtSequence();
	}
}

void USearchingEyeExposureComponent::SetCombatLocked(bool bLocked)
{
	if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(GetOwner()))
	{
		if (bLocked)
		{
			Character->EndAimCameraMode();
		}
		if (Character->CombatComponent)
		{
			Character->CombatComponent->SetIncapacitated(bLocked);
		}
	}
}

void USearchingEyeExposureComponent::PlayCaughtMontage()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (ActiveMontage && Anim && !Anim->Montage_IsPlaying(ActiveMontage))
	{
		Character->PlayAnimMontage(ActiveMontage);
	}
}

void USearchingEyeExposureComponent::LockMovement(ACharacter* Character)
{
	UCharacterMovementComponent* Movement = IsValid(Character) ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || Movement->MovementMode == MOVE_None)
	{
		return;
	}

	if (Movement->IsFalling())
	{
		// Let an airborne character drop instead of freezing in mid-air.
		Movement->Velocity.X = 0.0f;
		Movement->Velocity.Y = 0.0f;
		return;
	}

	FLockedMovement* Locked = LockedMovements.FindByPredicate(
		[Character](const FLockedMovement& Entry) { return Entry.Character.Get() == Character; });
	if (!Locked)
	{
		Locked = &LockedMovements.AddDefaulted_GetRef();
		Locked->Character = Character;
	}
	Locked->Mode = Movement->MovementMode;
	Locked->CustomMode = Movement->CustomMovementMode;

	Movement->StopMovementImmediately();
	Movement->DisableMovement();
}

void USearchingEyeExposureComponent::RestoreMovement()
{
	const bool bDead = IsValid(CachedDamageHandler) && CachedDamageHandler->bIsDead;
	for (const FLockedMovement& Locked : LockedMovements)
	{
		ACharacter* Character = Locked.Character.Get();
		UCharacterMovementComponent* Movement = IsValid(Character) ? Character->GetCharacterMovement() : nullptr;

		// A rider who mounted during the capture must stay disabled.
		if (Movement && !bDead && Movement->MovementMode == MOVE_None
			&& !Cast<AHorseCharacter>(Character->GetAttachParentActor()))
		{
			Movement->SetMovementMode(Locked.Mode, Locked.CustomMode);
		}
	}
	LockedMovements.Reset();

	// SetIgnoreMoveInput is counted, so release exactly the one we added.
	if (APlayerController* PC = InputLockedController.Get())
	{
		PC->SetIgnoreMoveInput(false);
	}
	InputLockedController.Reset();
}

void USearchingEyeExposureComponent::ApplyExposureDamage()
{
	if (!bIsCaught || DamagePerTick <= 0.0f || !IsValid(CachedDamageHandler)
		|| CachedDamageHandler->bIsDead || !IsValid(ActiveSourceEye))
	{
		return;
	}

	AActor* Victim = GetOwner();
	if (!IsValid(Victim))
	{
		return;
	}

	FDamageInfo DamageInfo;
	DamageInfo.BaseDamage = DamagePerTick;
	DamageInfo.DamageMultiplier = 1.0f;
	DamageInfo.PoiseDamage = 0.0f;
	DamageInfo.KnockbackImpulse = 0.0f;
	DamageInfo.DamageCategory = EDamageCategory::Physical;
	DamageInfo.bSuppressHitReaction = true;
	DamageInfo.DamageCauser = ActiveSourceEye;
	DamageInfo.DamageDirection = (Victim->GetActorLocation()
		- ActiveSourceEye->GetActorLocation()).GetSafeNormal();

	FHitResult EmptyHit;
	CachedDamageHandler->ApplyDamage(ActiveSourceEye, Victim, DamageInfo, EmptyHit);
}

void USearchingEyeExposureComponent::CancelCaughtSequence()
{
	EndCaughtSequence();
}

void USearchingEyeExposureComponent::EndCaughtSequence()
{
	if (!bIsCaught)
	{
		return;
	}

	bIsCaught = false;
	SetComponentTickEnabled(false);
	RestoreMovement();
	SetCombatLocked(false);

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (ActiveMontage)
		{
			Character->StopAnimMontage(ActiveMontage);
		}
	}
	ActiveMontage = nullptr;

	if (const UWorld* World = GetWorld())
	{
		ImmuneUntilTime = World->GetTimeSeconds() + ImmunityDuration;
	}

	ASearchingEye* PreviousEye = ActiveSourceEye;
	ActiveSourceEye = nullptr;
	CachedDamageHandler = nullptr;
	RemainingCaptureTime = 0.0f;
	DamagePerTick = 0.0f;

	OnCaughtEnded.Broadcast(PreviousEye);
}

void USearchingEyeExposureComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndCaughtSequence();
	Super::EndPlay(EndPlayReason);
}
