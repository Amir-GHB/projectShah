// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/SearchingEyeExposureComponent.h"

#include "combat/CombatTypes.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/SearchingEye.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

USearchingEyeExposureComponent::USearchingEyeExposureComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool USearchingEyeExposureComponent::BeginCaughtSequence(
	ASearchingEye* SourceEye,
	float Duration,
	float InDamagePerTick,
	float DamageInterval)
{
	if (bIsCaught || !IsValid(SourceEye) || !GetOwner() || Duration <= 0.0f)
	{
		return false;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!IsValid(Character))
	{
		return false;
	}

	CachedMovementComponent = Character->GetCharacterMovement();
	CachedDamageHandler = Character->FindComponentByClass<UDamageHandlerComponent>();
	if (!IsValid(CachedMovementComponent))
	{
		return false;
	}

	bIsCaught = true;
	ActiveSourceEye = SourceEye;
	RemainingCaptureTime = Duration;
	DamagePerTick = FMath::Max(0.0f, InDamagePerTick);

	PreviousMovementMode = CachedMovementComponent->MovementMode;
	PreviousCustomMovementMode = CachedMovementComponent->CustomMovementMode;
	CachedMovementComponent->StopMovementImmediately();
	CachedMovementComponent->DisableMovement();

	OnCaughtStarted.Broadcast(SourceEye);

	// Apply the first pulse immediately, then continue at the configured interval.
	ApplyExposureDamage();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CaptureTimer, this, &USearchingEyeExposureComponent::EndCaughtSequence,
			Duration, false);

		if (DamagePerTick > 0.0f)
		{
			World->GetTimerManager().SetTimer(
				DamageTimer, this, &USearchingEyeExposureComponent::ApplyExposureDamage,
				FMath::Max(0.05f, DamageInterval), true);
		}
	}
	else
	{
		EndCaughtSequence();
		return false;
	}

	return true;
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

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CaptureTimer);
		World->GetTimerManager().ClearTimer(DamageTimer);
	}

	bIsCaught = false;

	if (IsValid(CachedMovementComponent)
		&& CachedMovementComponent->MovementMode == MOVE_None
		&& (!IsValid(CachedDamageHandler) || !CachedDamageHandler->bIsDead))
	{
		CachedMovementComponent->SetMovementMode(
			PreviousMovementMode, PreviousCustomMovementMode);
	}

	ASearchingEye* PreviousEye = ActiveSourceEye;
	ActiveSourceEye = nullptr;
	CachedMovementComponent = nullptr;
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
