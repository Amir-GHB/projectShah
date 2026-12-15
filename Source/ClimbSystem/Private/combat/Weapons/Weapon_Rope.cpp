// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/Weapons/Weapon_Rope.h"
#include "riding/RidingComponent.h"
#include "riding/HorseCharacter.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "combat/EnemyCharacter.h"
#include "combat/CombatCharacterBase.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/CombatTargetingComponent.h"
#include "combat/RopePullHandle.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/CharacterMovementComponent.h"

AWeapon_Rope::AWeapon_Rope()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	WeaponConfig.WeaponType = EWeaponType::Rope;
	WeaponConfig.WeaponDisplayName = FText::FromString(TEXT("Rope"));
	WeaponConfig.HandSocketName = FName("Hand_R_Socket");
	WeaponConfig.TraceSocketNames.Empty();
	WeaponConfig.bEnableAttackPositioning = false;
	bNoHolster = true;

	RopeSpline = CreateDefaultSubobject<USplineComponent>(TEXT("RopeSpline"));
	RopeSpline->SetupAttachment(RootSceneComponent);
	RopeSpline->SetClosedLoop(false);

	HookMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RopeHook"));
	HookMeshComponent->SetupAttachment(RootSceneComponent);
	HookMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HookMeshComponent->SetGenerateOverlapEvents(false);
	HookMeshComponent->SetVisibility(false);

	for (int32 Index = 0; Index < MaxRopeSegments; ++Index)
	{
		const FName ComponentName(*FString::Printf(TEXT("RopeSegment_%02d"), Index));
		USplineMeshComponent* Segment = CreateDefaultSubobject<USplineMeshComponent>(ComponentName);
		Segment->SetupAttachment(RopeSpline);
		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetForwardAxis(ESplineMeshAxis::X, false);
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segment->SetGenerateOverlapEvents(false);
		Segment->SetVisibility(false);
		RopeSegments.Add(Segment);
	}

	// Decorative rope between the two hands. Same mesh as the main rope, own pool.
	for (int32 Index = 0; Index < MaxHandRopeSegments; ++Index)
	{
		const FName ComponentName(*FString::Printf(TEXT("HandRopeSegment_%02d"), Index));
		USplineMeshComponent* Segment = CreateDefaultSubobject<USplineMeshComponent>(ComponentName);
		Segment->SetupAttachment(RootSceneComponent);
		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetForwardAxis(ESplineMeshAxis::X, false);
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segment->SetGenerateOverlapEvents(false);
		Segment->SetVisibility(false);
		HandRopeSegments.Add(Segment);
	}
}

void AWeapon_Rope::BeginPlay()
{
	Super::BeginPlay();

	WeaponConfig.WeaponType = EWeaponType::Rope;
	WeaponConfig.AttackMontageMode = EAttackMontageMode::SingleComboMontage;
	WeaponConfig.AttackComboMontage = CharacterSwingMontage;
	WeaponConfig.bEnableAttackPositioning = false;
	WeaponConfig.TraceSocketNames.Empty();

	if (!IsValid(ThrowMontage))
	{
		UE_LOG(LogTemp, Warning, TEXT("[AWeapon_Rope] ThrowMontage is not assigned on %s."), *GetName());
	}
	if (!IsValid(RopeSegmentMesh))
	{
		UE_LOG(LogTemp, Warning, TEXT("[AWeapon_Rope] RopeSegmentMesh is not assigned on %s; the rope will be invisible."), *GetName());
	}

	if (IsValid(HookMeshComponent))
	{
		HookMeshComponent->SetStaticMesh(HookMesh);
		HookMeshComponent->SetRelativeScale3D(HookScale);
		HookMeshComponent->SetVisibility(false);
	}
	if (!IsValid(HookMesh))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[AWeapon_Rope] HookMesh is not assigned on %s; no endpoint hook will be rendered."), *GetName());
	}

	for (USplineMeshComponent* Segment : RopeSegments)
	{
		if (!IsValid(Segment)) continue;

		Segment->SetStaticMesh(RopeSegmentMesh);

		// Spline mesh components do not always refresh their material slots
		// reliably when the mesh is assigned at runtime. Copy the source
		// static mesh's material interfaces explicitly so every rope segment
		// renders with the asset's authored materials.
		Segment->EmptyOverrideMaterials();
		if (IsValid(RopeSegmentMesh))
		{
			const TArray<FStaticMaterial>& SourceMaterials = RopeSegmentMesh->GetStaticMaterials();
			for (int32 MaterialIndex = 0; MaterialIndex < SourceMaterials.Num(); ++MaterialIndex)
			{
				Segment->SetMaterial(MaterialIndex, SourceMaterials[MaterialIndex].MaterialInterface);
			}
		}

		Segment->SetVisibility(false);
	}

	for (USplineMeshComponent* Segment : HandRopeSegments)
	{
		if (!IsValid(Segment)) continue;

		Segment->SetStaticMesh(RopeSegmentMesh);
		Segment->EmptyOverrideMaterials();
		if (IsValid(RopeSegmentMesh))
		{
			const TArray<FStaticMaterial>& SourceMaterials = RopeSegmentMesh->GetStaticMaterials();
			for (int32 MaterialIndex = 0; MaterialIndex < SourceMaterials.Num(); ++MaterialIndex)
			{
				Segment->SetMaterial(MaterialIndex, SourceMaterials[MaterialIndex].MaterialInterface);
			}
		}

		const float Thickness = FMath::Max(0.1f, HandRopeThicknessScale);
		Segment->SetStartScale(FVector2D(Thickness, Thickness), false);
		Segment->SetEndScale(FVector2D(Thickness, Thickness), false);
		Segment->SetVisibility(false);
	}

	ResetRopeVisual();
}

void AWeapon_Rope::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetRopeVisual();
	Super::EndPlay(EndPlayReason);
}

void AWeapon_Rope::AttachToHand(ACharacter* TargetCharacter)
{
	ResetRopeVisual();
	Super::AttachToHand(TargetCharacter);
	LastAnchorLocation = GetActorLocation();

	// The held ropes are (re)built on the next tick from the hand's final
	// pose, so they never start from a stale holster-side transform.
	bHeldInHand = true;
	bHeldRopeNeedsInit = true;
	bHandRopeNeedsInit = true;
	HeldSwingBlend = 0.0f;
}

void AWeapon_Rope::AttachToHolster(ACharacter* TargetCharacter)
{
	ResetRopeVisual();
	Super::AttachToHolster(TargetCharacter);

	bHeldInHand = false;
	bHeldRopeNeedsInit = true;
	bHandRopeNeedsInit = true;
	HeldSwingBlend = 0.0f;
	HideHandRope();
	HideSwingRopeComponents();
}

bool AWeapon_Rope::PrepareForNewAim()
{
	if (!IsRopeLifecycleActive())
	{
		return true;
	}

	// PullTarget is assigned when the throw starts, not when it actually
	// catches. Only the active pull/retraction phases prove that a target was
	// physically acquired. An in-flight or blocked throw can be discarded.
	if (bIsPullingTarget || bIsPullingHandle || bIsRetracting || !bSimulatingRope)
	{
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("[AWeapon_Rope] Resetting previous missed throw for a new aim attempt."));
	ResetRopeVisual();
	return true;
}

void AWeapon_Rope::BeginSwing()
{
	// Preserve the already-running ready-state orbit when the player commits to a throw.
	if (!bSwingVisualActive) ResetRopeVisual();
	bSwingActive = true;
	LastAnchorLocation = GetActorLocation();
}

void AWeapon_Rope::BeginSwingVisual()
{
	if (IsRopeLifecycleActive())
	{
		return;
	}

	if (bSwingVisualActive) return;
	bSwingVisualActive = true;

	// Restart the orbit only if the rope is fully dangling. If the previous
	// swing is still blending out, keep its phase so the hook does not snap.
	if (HeldSwingBlend <= KINDA_SMALL_NUMBER)
	{
		SwingVisualElapsed = 0.0f;
	}
	bSwingHookInitialized = false;
}

void AWeapon_Rope::BeginSwingVisual(float TotalDuration)
{
	(void)TotalDuration;
	BeginSwingVisual();
}


void AWeapon_Rope::CancelSwingBeforeRelease()
{
	if (IsRopeLifecycleActive()) return;
	EndSwingVisual();
	bSwingActive = false;
}

void AWeapon_Rope::EndSwingVisual()
{
	if (!bSwingVisualActive)
	{
		return;
	}

	// The rope is not hidden any more. UpdateHeldRope() blends the orbit back
	// into the dangling pose over SwingBlendOutTime, and keeps the orbit phase
	// running until that blend has finished.
	bSwingVisualActive = false;
	bSwingHookInitialized = false;
	SwingHookVelocity = FVector::ZeroVector;
}

void AWeapon_Rope::ReleaseRope(const UAnimSequenceBase* SourceAnimation)
{
	// New flow validates against ThrowMontage. Keep the old combined montage as
	// a fallback for existing legacy attack setups that have not migrated yet.
	UAnimMontage* ExpectedThrowMontage = IsValid(ThrowMontage)
		? ThrowMontage.Get() : CharacterSwingMontage.Get();
	if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
	{
		if (Character->RidingComponent && Character->RidingComponent->IsMounted())
		{
			if (IsValid(MountedThrowMontage))
			{
				ExpectedThrowMontage = MountedThrowMontage;
			}
			else if (!IsValid(ThrowMontage) && IsValid(WeaponConfig.MountedAttackComboMontage))
			{
				ExpectedThrowMontage = WeaponConfig.MountedAttackComboMontage;
			}
		}
	}

	if (!IsValid(ExpectedThrowMontage) || SourceAnimation != ExpectedThrowMontage
		|| !bSwingActive || !GetWorld())
	{
		return;
	}

	EndSwingVisual();

	FVector Direction;
	FVector AimLocation;
	AEnemyCharacter* SelectedTarget = nullptr;
	ARopePullHandle* SelectedHandle = nullptr;
	if (!ResolveThrowDirection(Direction, AimLocation, SelectedTarget, SelectedHandle))
	{
		UE_LOG(LogTemp, Warning, TEXT("[AWeapon_Rope] Could not resolve a valid throw direction."));
		if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
		{
			Character->EndAimCameraMode();
		}
		return;
	}

	// Lock the intended enemy before the rope leaves the hand. Catching the
	// target is now based on the deployed endpoint reaching this aim point,
	// not on a broad collision sweep discovering an enemy by accident.
	PullTarget = SelectedTarget;
	PullHandle = SelectedHandle;
	bSwingActive = false;
	bRestoreAimCameraWhenRopeLifecycleEnds = false;
	if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
	{
		bRestoreAimCameraWhenRopeLifecycleEnds = Character->IsAimCameraModeActive();
	}
	InitializeRopeSimulation(Direction, AimLocation, true);

	// The reticle is only needed for target selection. Keep the shoulder camera
	// until the rope has completed its pull/retraction lifecycle.
	if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
	{
		Character->HideAimCrosshair();
	}

	UE_LOG(LogTemp, Verbose, TEXT("[AWeapon_Rope] Rope physically thrown. Max length: %.1f"), MaxRopeLength);
}

bool AWeapon_Rope::ResolveThrowDirection(
	FVector& OutDirection,
	FVector& OutAimLocation,
	AEnemyCharacter*& OutTarget,
	ARopePullHandle*& OutHandle) const
{
	ACharacter* Character = OwningCharacter.Get();
	UWorld* World = GetWorld();
	if (!IsValid(Character) || !World)
	{
		return false;
	}

	AController* AimController = Character->GetController();
	APawn* ViewPawn = Character;
	if (!AimController)
	{
		if (URidingComponent* Riding = Character->FindComponentByClass<URidingComponent>())
		{
			if (AHorseCharacter* Horse = Riding->GetCurrentHorse())
			{
				AimController = Horse->GetController();
				ViewPawn = Horse;
			}
		}
	}
	FVector ViewLocation = ViewPawn->GetPawnViewLocation();
	FRotator ViewRotation = ViewPawn->GetActorRotation();
	if (APlayerController* PlayerController = Cast<APlayerController>(AimController))
	{
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else if (AimController)
	{
		ViewRotation = AimController->GetControlRotation();
	}

	const FVector Anchor = GetActorLocation();
	const float SafeMaximum = FMath::Max(100.0f, MaxRopeLength - FMath::Max(0.0f, EndSlackLength));
	auto GetEnemyAimPoint = [](const AEnemyCharacter* Enemy)
	{
		if (IsValid(Enemy) && IsValid(Enemy->GetMesh()))
		{
			const FBox MeshBounds = Enemy->GetMesh()->Bounds.GetBox();
			if (MeshBounds.IsValid)
			{
				return FVector(MeshBounds.GetCenter().X, MeshBounds.GetCenter().Y,
					FMath::Lerp(MeshBounds.Min.Z, MeshBounds.Max.Z, 0.68f));
			}
		}
		if (IsValid(Enemy))
		{
			FVector BoundsOrigin;
			FVector BoundsExtent;
			Enemy->GetActorBounds(false, BoundsOrigin, BoundsExtent);
			return BoundsOrigin + FVector(0.0f, 0.0f, BoundsExtent.Z * 0.25f);
		}
		return FVector::ZeroVector;
	};
	const FVector ViewDirection = ViewRotation.Vector().GetSafeNormal();
	if (ViewDirection.IsNearlyZero())
	{
		return false;
	}

	OutTarget = nullptr;
	OutHandle = nullptr;

	if (bUseNonAimTargeting)
	{
		// Test-friendly acquisition: choose the physically nearest eligible enemy
		// inside a cone around the player's view direction. No crosshair or
		// precise center-screen hit is required.
		const float MinimumViewDot = FMath::Cos(FMath::DegreesToRadians(
			FMath::Clamp(NonAimTargetingHalfAngle, 1.0f, 60.0f)));
		float ClosestDistanceSquared = FMath::Square(SafeMaximum);

		FCollisionQueryParams VisibilityParams(SCENE_QUERY_STAT(RopeNonAimTargetVisibility), true, Character);
		VisibilityParams.AddIgnoredActor(this);

		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
		{
			AEnemyCharacter* Enemy = *It;
			if (!IsValid(Enemy) || Enemy->bIsInDamageReaction)
			{
				continue;
			}

			const UDamageHandlerComponent* Damage = Enemy->DamageHandlerComponent;
			if (Damage && Damage->bIsDead)
			{
				continue;
			}

			const FVector CandidatePoint = GetEnemyAimPoint(Enemy);
			const FVector ToCandidate = CandidatePoint - ViewLocation;
			const float DistanceSquared = FVector::DistSquared(Anchor, CandidatePoint);
			if (DistanceSquared > FMath::Square(SafeMaximum) || ToCandidate.IsNearlyZero())
			{
				continue;
			}

			const float ViewDot = FVector::DotProduct(ViewDirection, ToCandidate.GetSafeNormal());
			if (ViewDot < MinimumViewDot || DistanceSquared >= ClosestDistanceSquared)
			{
				continue;
			}

			FHitResult VisibilityHit;
			const bool bBlocked = World->LineTraceSingleByChannel(
				VisibilityHit, ViewLocation, CandidatePoint, ECC_Visibility, VisibilityParams);
			if (bBlocked && VisibilityHit.GetActor() != Enemy)
			{
				continue;
			}

			ClosestDistanceSquared = DistanceSquared;
			OutTarget = Enemy;
			OutAimLocation = CandidatePoint;
		}
	}
	else
	{
		// Preserve the original lock-on/manual-target and center-view trace path.
		AActor* Candidate = GetTargetingActor();
		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Candidate))
		{
			const UDamageHandlerComponent* Damage = Enemy->DamageHandlerComponent;
			const FVector CandidatePoint = GetEnemyAimPoint(Enemy);
			const float CandidateDistance = FVector::Dist(Anchor, CandidatePoint);

			FCollisionQueryParams TargetParams(SCENE_QUERY_STAT(RopePreThrowTarget), true, Character);
			TargetParams.AddIgnoredActor(this);
			FHitResult VisibilityHit;
			const bool bBlocked = World->LineTraceSingleByChannel(
				VisibilityHit, ViewLocation, CandidatePoint, ECC_Visibility, TargetParams);

			if ((!Damage || !Damage->bIsDead)
				&& !Enemy->bIsInDamageReaction
				&& CandidateDistance <= SafeMaximum
				&& (!bBlocked || VisibilityHit.GetActor() == Enemy))
			{
				OutTarget = Enemy;
				OutAimLocation = CandidatePoint;
			}
		}

		// If target lock did not provide a valid in-range enemy, use the same
		// camera-forward visibility trace used by the bow to resolve the aim point.
		if (!IsValid(OutTarget))
		{
			FCollisionQueryParams AimParams(SCENE_QUERY_STAT(RopeAimTrace), true, Character);
			AimParams.AddIgnoredActor(this);
			FHitResult AimHit;
			const FVector TraceEnd = ViewLocation + ViewDirection * 10000.0f;
			OutAimLocation = TraceEnd;
			const bool bViewHit = World->LineTraceSingleByChannel(
				AimHit, ViewLocation, TraceEnd, ECC_Visibility, AimParams) && AimHit.bBlockingHit;
			if (bViewHit)
			{
				OutAimLocation = AimHit.ImpactPoint;

				if (AEnemyCharacter* TraceEnemy = Cast<AEnemyCharacter>(AimHit.GetActor()))
				{
					const UDamageHandlerComponent* Damage = TraceEnemy->DamageHandlerComponent;
					const FVector EnemyPoint = GetEnemyAimPoint(TraceEnemy);
					if ((!Damage || !Damage->bIsDead)
						&& !TraceEnemy->bIsInDamageReaction
						&& FVector::Dist(Anchor, EnemyPoint) <= SafeMaximum)
					{
						OutTarget = TraceEnemy;
						OutAimLocation = EnemyPoint;
					}
				}
			}
		}
	}

	// Enemies take priority. With no enemy, aim at a ropeable handle if one is
	// under the crosshair or inside the small aim-assist cone. An open handle is
	// never offered again.
	if (!IsValid(OutTarget))
	{
		OutHandle = FindRopeHandleTarget(ViewLocation, ViewDirection, SafeMaximum);
		if (IsValid(OutHandle))
		{
			OutAimLocation = OutHandle->GetRopeAttachLocation();
		}
	}

	// If the optional cone search found nobody, keep the throw functional as a
	// free throw along the view ray. In non-aim mode, do not silently fall back
	// to the old precise-target acquisition path.
	if (!IsValid(OutTarget) && !IsValid(OutHandle))
	{
		FCollisionQueryParams AimParams(SCENE_QUERY_STAT(RopeAimTrace), true, Character);
		AimParams.AddIgnoredActor(this);
		FHitResult AimHit;
		const FVector TraceEnd = ViewLocation + ViewDirection * 10000.0f;
		OutAimLocation = TraceEnd;
		const bool bViewHit = World->LineTraceSingleByChannel(
			AimHit, ViewLocation, TraceEnd, ECC_Visibility, AimParams) && AimHit.bBlockingHit;
		if (bViewHit)
		{
			OutAimLocation = AimHit.ImpactPoint;
		}

		const FVector ToAimPoint = OutAimLocation - Anchor;
		const float ArcReserve = FMath::Min(150.0f, FMath::Max(0.0f, EndSlackLength * 0.5f));
		const float FreeAimMaximum = bViewHit
			? SafeMaximum : FMath::Max(100.0f, SafeMaximum - ArcReserve);
		if (ToAimPoint.SizeSquared() > FMath::Square(FreeAimMaximum))
		{
			OutAimLocation = Anchor + ToAimPoint.GetSafeNormal() * FreeAimMaximum;
		}
	}

	const FVector ToAim = OutAimLocation - Anchor;
	if (ToAim.IsNearlyZero())
	{
		return false;
	}

	// The rope follows a lofted path that still terminates at the selected
	// point. The spare rope length is used for the upward arc; at maximum
	// reach the arc naturally flattens rather than overshooting the target.
	const FVector Horizontal = FVector(ToAim.X, ToAim.Y, 0.0f);
	if (Horizontal.IsNearlyZero())
	{
		OutDirection = ToAim.GetSafeNormal();
	}
	else
	{
		OutDirection = (Horizontal.GetSafeNormal() + FVector::UpVector * 0.25f).GetSafeNormal();
	}
	return !OutDirection.IsNearlyZero();
}

AActor* AWeapon_Rope::GetTargetingActor() const
{
	const ACharacter* Character = OwningCharacter.Get();
	const UCombatTargetingComponent* Targeting = Character
		? Character->FindComponentByClass<UCombatTargetingComponent>() : nullptr;
	if (!Targeting)
	{
		return nullptr;
	}
	AActor* Target = Targeting->GetCurrentTarget();
	return IsValid(Target) ? Target : Targeting->GetManualTarget();
}

void AWeapon_Rope::InitializeRopeSimulation(
	const FVector& Direction,
	const FVector& AimLocation,
	bool bHasAimLocation)
{
	const int32 SegmentCount = FMath::Clamp(RopeSegmentCount, 1, MaxRopeSegments);
	const int32 ParticleCount = SegmentCount + 1;
	const FVector Anchor = GetActorLocation();
	const float SafeMaxLength = FMath::Max(0.0f, MaxRopeLength);
	const float SegmentRestLength = SafeMaxLength / static_cast<float>(SegmentCount);

	ParticlePositions.Init(Anchor, ParticleCount);
	PreviousParticlePositions.Init(Anchor, ParticleCount);
	bParticleDeployed.Init(false, ParticleCount);
	ParticleDeploymentPositions.SetNum(ParticleCount);
	ParticleLaunchVelocities.SetNum(ParticleCount);
	
	StepStartPositions.Init(Anchor, ParticleCount);
	GroundContactSteps.Init(0, ParticleCount);
	

	RopeStartLocation = Anchor;
	LastAnchorLocation = Anchor;
	ThrowAimLocation = bHasAimLocation ? AimLocation : Anchor + Direction.GetSafeNormal() * SafeMaxLength;
	bHasThrowAimLocation = bHasAimLocation;
	RopeEndLocation = Anchor;
	CurrentRopeLength = 0.0f;
	SimulationAccumulator = 0.0f;
	bSimulatingRope = true;
	bIsExtending = SafeMaxLength > KINDA_SMALL_NUMBER;

	const float SlackLength = FMath::Clamp(EndSlackLength, 0.0f, SafeMaxLength);
	const float MaximumPathLength = FMath::Max(0.0f, SafeMaxLength - SlackLength);
	const FVector ToAim = ThrowAimLocation - Anchor;
	const float ChordLength = FMath::Min(ToAim.Size(), MaximumPathLength);
	const FVector EndPoint = ToAim.IsNearlyZero()
		? Anchor + Direction.GetSafeNormal() * ChordLength
		: Anchor + ToAim.GetSafeNormal() * ChordLength;

	// Use a quadratic Bezier path. Its control point is lifted above the
	// midpoint, and the lift is limited by the spare rope length so the path
	// plus the loose end slack never exceeds MaxRopeLength.
	const float DesiredPathLength = FMath::Min(
		MaximumPathLength,
		ChordLength + FMath::Min(150.0f, ChordLength * 0.20f));
	const FVector MidPoint = (Anchor + EndPoint) * 0.5f;
	auto BuildCurve = [&](float Height, TArray<FVector>& OutPoints, TArray<float>& OutDistances)
	{
		OutPoints.Reset();
		OutDistances.Reset();
		const FVector Control = MidPoint + FVector::UpVector * Height;
		constexpr int32 CurveSamples = 64;
		float TotalLength = 0.0f;
		for (int32 Sample = 0; Sample <= CurveSamples; ++Sample)
		{
			const float T = static_cast<float>(Sample) / static_cast<float>(CurveSamples);
			const float OneMinusT = 1.0f - T;
			const FVector Point = Anchor * (OneMinusT * OneMinusT)
				+ Control * (2.0f * OneMinusT * T)
				+ EndPoint * (T * T);
			if (!OutPoints.IsEmpty())
			{
				TotalLength += FVector::Distance(OutPoints.Last(), Point);
			}
			OutPoints.Add(Point);
			OutDistances.Add(TotalLength);
		}
		return TotalLength;
	};

	TArray<FVector> CurvePoints;
	TArray<float> CurveDistances;
	float LowHeight = 0.0f;
	float HighHeight = FMath::Max(1.0f, SafeMaxLength);
	for (int32 Iteration = 0; Iteration < 20; ++Iteration)
	{
		const float TestHeight = (LowHeight + HighHeight) * 0.5f;
		TArray<FVector> TestPoints;
		TArray<float> TestDistances;
		const float TestLength = BuildCurve(TestHeight, TestPoints, TestDistances);
		if (TestLength > DesiredPathLength)
		{
			HighHeight = TestHeight;
		}
		else
		{
			LowHeight = TestHeight;
		}
	}
	TargetThrowDistance = BuildCurve(LowHeight, CurvePoints, CurveDistances);
	TargetThrowDistance = FMath::Min(TargetThrowDistance, MaximumPathLength);
	const float ActualSlackLength = FMath::Max(0.0f, SafeMaxLength - TargetThrowDistance);
	const float SlackRadius = ActualSlackLength / PI;
	const FVector EndTangent = (CurvePoints.Last() - CurvePoints[CurvePoints.Num() - 2]).GetSafeNormal();

	for (int32 Index = 0; Index < ParticleCount; ++Index)
	{
		const float MaterialDistance = SegmentRestLength * Index;
		FVector Position = Anchor;
		FVector Tangent = Direction.GetSafeNormal();

		if (MaterialDistance <= TargetThrowDistance && CurvePoints.Num() > 1)
		{
			int32 SampleIndex = 1;
			while (SampleIndex < CurveDistances.Num() && CurveDistances[SampleIndex] < MaterialDistance)
			{
				++SampleIndex;
			}
			SampleIndex = FMath::Clamp(SampleIndex, 1, CurvePoints.Num() - 1);
			const float SegmentDistance = CurveDistances[SampleIndex] - CurveDistances[SampleIndex - 1];
			const float Alpha = SegmentDistance > KINDA_SMALL_NUMBER
				? FMath::Clamp((MaterialDistance - CurveDistances[SampleIndex - 1]) / SegmentDistance, 0.0f, 1.0f)
				: 0.0f;
			Position = FMath::Lerp(CurvePoints[SampleIndex - 1], CurvePoints[SampleIndex], Alpha);
			Tangent = (CurvePoints[SampleIndex] - CurvePoints[SampleIndex - 1]).GetSafeNormal();
		}
		else if (ActualSlackLength > KINDA_SMALL_NUMBER)
		{
			const float SlackDistance = FMath::Clamp(MaterialDistance - TargetThrowDistance, 0.0f, ActualSlackLength);
			const float Angle = SlackRadius > KINDA_SMALL_NUMBER ? SlackDistance / SlackRadius : 0.0f;
			Position = EndPoint
				+ EndTangent * (SlackRadius * FMath::Sin(Angle))
				+ FVector::DownVector * (SlackRadius * (1.0f - FMath::Cos(Angle)));
			Tangent = (EndTangent * FMath::Cos(Angle) + FVector::DownVector * FMath::Sin(Angle)).GetSafeNormal();
		}
		else
		{
			Position = EndPoint;
			Tangent = EndTangent;
		}

		ParticleDeploymentPositions[Index] = Position;
		ParticleLaunchVelocities[Index] = Tangent * FMath::Max(0.0f, ThrowSpeed);
	}

	RopeDirection = CurvePoints.Num() > 1
		? (CurvePoints[1] - CurvePoints[0]).GetSafeNormal()
		: Direction.GetSafeNormal();
	RopeEndLocation = ParticleDeploymentPositions.Last();
	bParticleDeployed[0] = true;
	ParticlePositions[0] = Anchor;
	PreviousParticlePositions[0] = Anchor;
	UpdateRopeVisual();
}

void AWeapon_Rope::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TickRopeLifecycle(DeltaSeconds);

	// Runs after the lifecycle so that, on the frame the rope finishes
	// retracting, the dangling rope is already back in the hand.
	UpdateHeldRope(DeltaSeconds);
}

void AWeapon_Rope::TickRopeLifecycle(float DeltaSeconds)
{
	if (bIsRetracting)
	{
		UpdateRopeRetraction(DeltaSeconds);
		return;
	}

	if (bIsPullingTarget)
	{
		UpdateTargetPull(DeltaSeconds);
		return;
	}

	if (bIsPullingHandle)
	{
		UpdateHandlePull(DeltaSeconds);
		return;
	}

	if (!bSimulatingRope || ParticlePositions.Num() < 2 || !GetWorld())
	{
		const FVector IdleAnchor = GetActorLocation();
		AnchorVelocity = DeltaSeconds > SMALL_NUMBER
			? (IdleAnchor - LastAnchorLocation) / DeltaSeconds
			: FVector::ZeroVector;
		LastAnchorLocation = IdleAnchor;
		return;
	}

	const FVector CurrentAnchor = GetActorLocation();
	const FVector PreviousAnchor = LastAnchorLocation;
	AnchorVelocity = DeltaSeconds > SMALL_NUMBER
		? (CurrentAnchor - PreviousAnchor) / DeltaSeconds
		: FVector::ZeroVector;
	LastAnchorLocation = CurrentAnchor;
 
	// Fixed-step simulation. The hand is interpolated across the substeps so
	// the rope sees smooth motion instead of one jump per frame.
	SimulationAccumulator += FMath::Min(DeltaSeconds, 0.1f);
	const int32 StepCount = FMath::FloorToInt(SimulationAccumulator / SimulationStep);
	for (int32 Step = 1; Step <= StepCount; ++Step)
	{
		const FVector StepAnchor = FMath::Lerp(
			PreviousAnchor, CurrentAnchor, static_cast<float>(Step) / static_cast<float>(StepCount));
		SimulateRopeStep(SimulationStep, StepAnchor);
	}
	SimulationAccumulator -= StepCount * SimulationStep;
 
	// Visual start always matches the hand exactly.
	ParticlePositions[0] = CurrentAnchor;
	PreviousParticlePositions[0] = CurrentAnchor;
 
	if (TryBeginTargetPull())
	{
		UpdateTargetPull(DeltaSeconds);
		return;
	}

	if (TryBeginHandlePull())
	{
		UpdateHandlePull(DeltaSeconds);
		return;
	}

	RopeStartLocation = CurrentAnchor;
	RopeEndLocation = ParticlePositions.Last();
	UpdateRopeVisual();

	// A successful catch keeps the camera in aim mode through the pull and
	// full retraction. A miss restores it once the rope has finished paying out.
	if (!bIsExtending && !bIsPullingTarget && !bIsRetracting
		&& bRestoreAimCameraWhenRopeLifecycleEnds)
	{
		bRestoreAimCameraWhenRopeLifecycleEnds = false;
		if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
			Character->EndAimCameraMode();
	}
}

void AWeapon_Rope::SimulateRopeStep(float StepSeconds)
{
	if (bIsExtending)
	{
		CurrentRopeLength = FMath::Min(
			FMath::Max(0.0f, MaxRopeLength),
			CurrentRopeLength + FMath::Max(0.0f, ExtensionSpeed) * StepSeconds);

		const float SegmentRestLength = FMath::Max(1.0f, MaxRopeLength / FMath::Max(1, ParticlePositions.Num() - 1));
		for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
		{
			if (bParticleDeployed[Index])
			{
				continue;
			}

			const float MaterialDistance = SegmentRestLength * Index;
			if (MaterialDistance > CurrentRopeLength + KINDA_SMALL_NUMBER)
			{
				break;
			}

			const FVector SpawnPosition = ParticleDeploymentPositions[Index];
			ParticlePositions[Index] = SpawnPosition;
			const FVector LaunchVelocity = (ParticleLaunchVelocities.IsValidIndex(Index)
				? ParticleLaunchVelocities[Index] : RopeDirection * FMath::Max(0.0f, ThrowSpeed)) + AnchorVelocity;
			PreviousParticlePositions[Index] = SpawnPosition - LaunchVelocity * StepSeconds;
			bParticleDeployed[Index] = true;
		}

		if (CurrentRopeLength >= MaxRopeLength)
		{
			bIsExtending = false;
		}
	}

	const FVector Gravity(0.0f, 0.0f, GetWorld()->GetGravityZ() * GravityScale);
	const float Damping = FMath::Clamp(1.0f - VelocityDamping, 0.0f, 1.0f);

	for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
	{
		if (!bParticleDeployed[Index])
		{
			continue;
		}

		const FVector Current = ParticlePositions[Index];
		const FVector Velocity = (Current - PreviousParticlePositions[Index]) * Damping;
		PreviousParticlePositions[Index] = Current;
		ParticlePositions[Index] = Current + Velocity + Gravity * (StepSeconds * StepSeconds);
	}

	SolveRopeConstraints();
	ResolveParticleCollisions();
	SolveRopeConstraints();

	ParticlePositions[0] = GetActorLocation();
}

void AWeapon_Rope::SolveRopeConstraints()
{
	const int32 ParticleCount = ParticlePositions.Num();
	if (ParticleCount < 2)
	{
		return;
	}

	// Rope links have a fixed maximum length. They are allowed to compress,
	// which lets excess rope bunch up at the free end rather than being forced
	// into evenly spaced particles along the whole line.
	const float SegmentRestLength = FMath::Max(1.0f, MaxRopeLength / static_cast<float>(ParticleCount - 1));
	const int32 Iterations = FMath::Clamp(ConstraintIterations, 1, 20);

	for (int32 Iteration = 0; Iteration < Iterations; ++Iteration)
	{

		for (int32 Index = 0; Index < ParticleCount - 1; ++Index)
		{
			if (!bParticleDeployed.IsValidIndex(Index + 1) || !bParticleDeployed[Index + 1])
			{
				break;
			}

			FVector& PointA = ParticlePositions[Index];
			FVector& PointB = ParticlePositions[Index + 1];
			const FVector Delta = PointB - PointA;
			const float Distance = Delta.Size();
			if (Distance <= SegmentRestLength || Distance <= KINDA_SMALL_NUMBER)
			{
				continue;
			}

			const FVector Correction = Delta * ((Distance - SegmentRestLength) / Distance);
			if (Index == 0)
			{
				PointB -= Correction;
			}
			else
			{
				PointA += Correction * 0.5f;
				PointB -= Correction * 0.5f;
			}
		}
	}
}

void AWeapon_Rope::ResolveParticleCollisions()
{
	if (!GetWorld())
	{
		return;
	}
 
	for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
	{
		if (!bParticleDeployed.IsValidIndex(Index) || !bParticleDeployed[Index])
		{
			break;
		}
 
		const FVector Start = StepStartPositions[Index];
		const FVector End = ParticlePositions[Index];
 
		FHitResult Hit;
		if (!SweepRope(Hit, Start, End))
		{
			continue;
		}
 
		const FVector Normal = Hit.ImpactNormal.GetSafeNormal();
		FVector NewPosition;
 
		if (Hit.bStartPenetrating)
		{
			// Only happens with moving geometry (doors, enemies). Push straight out.
			NewPosition = Start + Hit.Normal.GetSafeNormal() * (Hit.PenetrationDepth + CollisionSkin);
		}
		else
		{
			// Collide and slide: keep the movement that was left over after the
			// hit, minus the part pointing into the surface. Without this a
			// particle that touches the ground loses its whole sideways move.
			const FVector Surface = Hit.Location + Normal * CollisionSkin;
			FVector Remaining = End - Hit.Location;
			const float Into = FVector::DotProduct(Remaining, Normal);
			if (Into < 0.0f)
			{
				Remaining -= Normal * Into;
			}
			NewPosition = Surface + Remaining;
 
			FHitResult SlideHit;
			if (SweepRope(SlideHit, Surface, NewPosition))
			{
				NewPosition = SlideHit.bStartPenetrating
					? Surface
					: SlideHit.Location + SlideHit.ImpactNormal.GetSafeNormal() * CollisionSkin;
			}
		}
 
		const bool bGround = Normal.Z > 0.6f;
		if (bGround)
		{
			GroundContactSteps[Index] = 6;
		}
 
		FVector Velocity = NewPosition - Start;
		Velocity *= bGround ? (1.0f - GroundTangentialDamping) : 0.85f;
 
		ParticlePositions[Index] = NewPosition;
		PreviousParticlePositions[Index] = NewPosition - Velocity;
 
		if (bIsExtending && !bParticleDeployed.IsValidIndex(Index + 1))
		{
			bIsExtending = false;
		}
		else if (bIsExtending && bParticleDeployed.IsValidIndex(Index + 1) && !bParticleDeployed[Index + 1])
		{
			// Leading particle was blocked: stop paying out more rope.
			bIsExtending = false;
		}
	}
}

bool AWeapon_Rope::TryBeginTargetPull()
{
	AEnemyCharacter* Target = PullTarget.Get();
	if (!IsValid(Target) || !GetWorld() || ParticlePositions.Num() < 2)
	{
		return false;
	}

	const UDamageHandlerComponent* Damage = Target->DamageHandlerComponent;
	if ((Damage && Damage->bIsDead) || Target->bIsInDamageReaction)
	{
		PullTarget.Reset();
		return false;
	}

	int32 LastDeployedIndex = INDEX_NONE;
	for (int32 Index = 0; Index < bParticleDeployed.Num(); ++Index)
	{
		if (bParticleDeployed[Index]) LastDeployedIndex = Index;
		else break;
	}
	if (LastDeployedIndex < 1) return false;

	// The intended target was selected before release. Catch it when the
	// deployed rope path reaches its stored aim point; no pawn collision sweep
	// is used to discover or choose the target.
	const float SegmentRestLength = FMath::Max(
		1.0f, MaxRopeLength / FMath::Max(1, ParticlePositions.Num() - 1));
	const float CatchRadius = FMath::Max(25.0f, RopeCollisionRadius * 4.0f)
		+ SegmentRestLength * 0.75f;
	int32 ClosestIndex = INDEX_NONE;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 Index = 1; Index <= LastDeployedIndex; ++Index)
	{
		const float D = FVector::DistSquared(ParticlePositions[Index], ThrowAimLocation);
		if (D < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = D;
			ClosestIndex = Index;
		}
	}
 
	if (ClosestIndex != INDEX_NONE && ClosestDistanceSquared <= FMath::Square(CatchRadius))
	{
		// Line of sight from the rope to the enemy, ignoring the enemy itself.
		FCollisionQueryParams LosParams(SCENE_QUERY_STAT(RopeCatchLOS), false, this);
		LosParams.AddIgnoredActor(Target);
		if (OwningCharacter.IsValid())
		{
			LosParams.AddIgnoredActor(OwningCharacter.Get());
		}
 
		FHitResult LosHit;
		if (GetWorld()->LineTraceSingleByChannel(
			LosHit, ParticlePositions[ClosestIndex], ThrowAimLocation, RopeTraceChannel, LosParams))
		{
			return false; // geometry between the rope and the enemy
		}
 
		BeginTargetPull(Target);
		return bIsPullingTarget;
	}
	return false;
}

void AWeapon_Rope::BeginTargetPull(AEnemyCharacter* Target)
{
	if (!IsValid(Target) || bIsPullingTarget) return;

	const UDamageHandlerComponent* Damage = Target->DamageHandlerComponent;
	if ((Damage && Damage->bIsDead) || Target->bIsInDamageReaction) return;
	const float OwnerRadius = OwningCharacter.IsValid() && OwningCharacter->GetCapsuleComponent()
		? OwningCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius() : 42.0f;
	const float TargetRadius = Target->GetCapsuleComponent()
		? Target->GetCapsuleComponent()->GetScaledCapsuleRadius() : 42.0f;
	const float StopDistance = OwnerRadius + TargetRadius + FMath::Max(0.0f, PullStopPadding);
	if (!Target->BeginRopePull(this, EnemyPullSpeed, StopDistance))
	{
		PullTarget.Reset();
		return;
	}

	PullTarget = Target;
	bIsPullingTarget = true;
	bIsExtending = false;
	for (int32 Index = 0; Index < bParticleDeployed.Num(); ++Index)
	{
		bParticleDeployed[Index] = true;
	}

	UE_LOG(LogTemp, Log, TEXT("[AWeapon_Rope] Caught enemy %s. Starting root pull."), *GetNameSafe(Target));
}

void AWeapon_Rope::UpdateTargetPull(float DeltaSeconds)
{
	AEnemyCharacter* Target = PullTarget.Get();
	if (!IsValid(Target) || (Target->DamageHandlerComponent && Target->DamageHandlerComponent->bIsDead))
	{
		ResetRopeVisual();
		return;
	}

	// The enemy ends its temporary pull state when it reaches the player or
	// encounters an obstruction. Keep the rope visible briefly while it reels
	// back into the weapon instead of deleting it immediately.
	if (!Target->bIsBeingRopePulled)
	{
		BeginRopeRetraction();
		return;
	}

	const FVector Anchor = GetActorLocation();
	if (ParticlePositions.Num() > 0)
	{
		ParticlePositions[0] = Anchor;
		PreviousParticlePositions[0] = Anchor;
	}

	// Tied to the ragdoll's attach bone while the enemy is dragged limp,
	// otherwise to the upper body as before.
	const FVector TargetPoint = Target->GetRopeAttachLocation();
	const int32 LastIndex = ParticlePositions.Num() - 1;
	for (int32 Index = 1; Index <= LastIndex; ++Index)
	{
		if (!bParticleDeployed.IsValidIndex(Index) || !bParticleDeployed[Index]) break;
		const float Alpha = static_cast<float>(Index) / static_cast<float>(LastIndex);
		const FVector Desired = FMath::Lerp(Anchor, TargetPoint, Alpha);
		ParticlePositions[Index] = FMath::VInterpTo(
			ParticlePositions[Index], Desired, DeltaSeconds, FMath::Max(0.1f, RopeContractionSpeed));
		PreviousParticlePositions[Index] = ParticlePositions[Index];
	}
	if (bParticleDeployed.IsValidIndex(LastIndex) && bParticleDeployed[LastIndex])
	{
		ParticlePositions[LastIndex] = TargetPoint;
		PreviousParticlePositions[LastIndex] = TargetPoint;
	}

	RopeStartLocation = Anchor;
	RopeEndLocation = TargetPoint;
	UpdateRopeVisual();
}

void AWeapon_Rope::BeginRopeRetraction()
{
	if (!bIsPullingTarget && !bIsPullingHandle)
	{
		return;
	}

	AEnemyCharacter* Target = PullTarget.Get();
	if (IsValid(Target) && Target->bIsBeingRopePulled)
	{
		Target->EndRopePull();
	}

	const FVector Anchor = GetActorLocation();
	const FVector EndLocation = ParticlePositions.Num() > 0
		? ParticlePositions.Last() : RopeEndLocation;
	const FVector Delta = EndLocation - Anchor;
	RetractionLength = Delta.Size();
	RetractionDirection = Delta.GetSafeNormal();
	bIsPullingTarget = false;
	bIsRetracting = RetractionLength > KINDA_SMALL_NUMBER;
	PullTarget.Reset();
	bIsExtending = false;

	// The handle keeps turning on its own. Only the rope's part is over: let the
	// character go and contract the rope.
	bIsPullingHandle = false;
	PullHandle.Reset();
	EndHandlePull(true);

	if (!bIsRetracting)
	{
		ResetRopeVisual();
	}
}

void AWeapon_Rope::UpdateRopeRetraction(float DeltaSeconds)
{
	RetractionLength = FMath::Max(0.0f,
		RetractionLength - FMath::Max(0.0f, RopeRetractSpeed) * DeltaSeconds);

	const FVector Anchor = GetActorLocation();
	const FVector EndLocation = Anchor + RetractionDirection * RetractionLength;
	const int32 LastIndex = ParticlePositions.Num() - 1;
	for (int32 Index = 0; Index <= LastIndex; ++Index)
	{
		const float Alpha = LastIndex > 0
			? static_cast<float>(Index) / static_cast<float>(LastIndex) : 0.0f;
		const FVector Position = FMath::Lerp(Anchor, EndLocation, Alpha);
		ParticlePositions[Index] = Position;
		PreviousParticlePositions[Index] = Position;
		if (bParticleDeployed.IsValidIndex(Index))
		{
			bParticleDeployed[Index] = true;
		}
	}

	CurrentRopeLength = RetractionLength;
	RopeStartLocation = Anchor;
	RopeEndLocation = EndLocation;
	UpdateRopeVisual();

	if (RetractionLength <= KINDA_SMALL_NUMBER)
	{
		ResetRopeVisual();
	}
}

void AWeapon_Rope::ResetRopeVisual()
{
	const bool bShouldRestoreAimCamera = bRestoreAimCameraWhenRopeLifecycleEnds;
	bRestoreAimCameraWhenRopeLifecycleEnds = false;
	bSwingVisualActive = false;

	if (AEnemyCharacter* Target = PullTarget.Get())
	{
		Target->EndRopePull();
	}
	PullTarget.Reset();
	EndHandlePull(true);
	PullHandle.Reset();
	bIsPullingHandle = false;
	ThrowAimLocation = FVector::ZeroVector;
	bHasThrowAimLocation = false;
	bIsPullingTarget = false;
	bIsRetracting = false;
	RetractionLength = 0.0f;
	bIsExtending = false;
	bSwingActive = false;
	bSimulatingRope = false;
	CurrentRopeLength = 0.0f;
	SimulationAccumulator = 0.0f;
	ParticlePositions.Empty();
	PreviousParticlePositions.Empty();
	bParticleDeployed.Empty();
	ParticleDeploymentPositions.Empty();
	ParticleLaunchVelocities.Empty();
	StepStartPositions.Empty();
	GroundContactSteps.Empty();
	RopeStartLocation = GetActorLocation();
	LastAnchorLocation = RopeStartLocation;
	AnchorVelocity = FVector::ZeroVector;
	RopeEndLocation = RopeStartLocation;

	for (USplineMeshComponent* Segment : RopeSegments)
	{
		if (IsValid(Segment))
		{
			Segment->SetVisibility(false);
		}
	}
	if (IsValid(HookMeshComponent))
	{
		HookMeshComponent->SetVisibility(false);
	}

	if (IsValid(RopeSpline))
	{
		RopeSpline->ClearSplinePoints(false);
		RopeSpline->AddSplinePoint(FVector::ZeroVector, ESplineCoordinateSpace::Local, false);
		RopeSpline->AddSplinePoint(FVector::ZeroVector, ESplineCoordinateSpace::Local, false);
		RopeSpline->UpdateSpline();
	}

	if (bShouldRestoreAimCamera)
	{
		if (ACombatCharacterBase* Character = Cast<ACombatCharacterBase>(OwningCharacter.Get()))
		{
			Character->EndAimCameraMode();
		}
	}
}



void AWeapon_Rope::UpdateRopeVisual()
{
	int32 ActiveParticleCount = 0;
	while (bParticleDeployed.IsValidIndex(ActiveParticleCount) && bParticleDeployed[ActiveParticleCount])
	{
		++ActiveParticleCount;
	}

	if (!IsValid(RopeSpline) || !IsValid(RopeSegmentMesh) || ActiveParticleCount < 2)
	{
		for (USplineMeshComponent* Segment : RopeSegments)
		{
			if (IsValid(Segment)) Segment->SetVisibility(false);
		}
		if (IsValid(HookMeshComponent))
		{
			HookMeshComponent->SetVisibility(false);
		}
		return;
	}

	RopeSpline->ClearSplinePoints(false);
	for (int32 Index = 0; Index < ActiveParticleCount; ++Index)
	{
		const FVector LocalPosition = GetActorTransform().InverseTransformPosition(ParticlePositions[Index]);
		RopeSpline->AddSplinePoint(LocalPosition, ESplineCoordinateSpace::Local, false);
	}
	for (int32 Index = 0; Index < ActiveParticleCount; ++Index)
	{
		RopeSpline->SetSplinePointType(Index, ESplinePointType::Curve, false);
	}
	RopeSpline->UpdateSpline();

	// Drive the hook directly from the final deployed simulation particle.
	// It is deliberately independent of the last spline segment, whose mesh
	// transform is only a rendering approximation of the rope curve.
	if (IsValid(HookMeshComponent) && IsValid(HookMesh))
	{
		const int32 EndParticleIndex = ActiveParticleCount - 1;
		const FVector HookPosition = ParticlePositions[EndParticleIndex];
		const FVector RopeTangent = EndParticleIndex > 0
			? (ParticlePositions[EndParticleIndex] - ParticlePositions[EndParticleIndex - 1]).GetSafeNormal()
			: RopeDirection.GetSafeNormal();
		const FRotator HookRotation = (RopeTangent.IsNearlyZero()
			? RopeDirection.GetSafeNormal() : RopeTangent).Rotation() + HookRotationOffset;
		const FVector HookWorldPosition = HookPosition + HookRotation.RotateVector(HookPositionOffset);

		HookMeshComponent->SetWorldLocationAndRotation(HookWorldPosition, HookRotation);
		HookMeshComponent->SetRelativeScale3D(HookScale);
		HookMeshComponent->SetVisibility(true);
	}
	else if (IsValid(HookMeshComponent))
	{
		HookMeshComponent->SetVisibility(false);
	}

	const float SplineLength = RopeSpline->GetSplineLength();
	const int32 ActiveSegmentCount = FMath::Min(ActiveParticleCount - 1, RopeSegments.Num());
	const bool bShowRope = SplineLength > KINDA_SMALL_NUMBER;

	for (int32 Index = 0; Index < RopeSegments.Num(); ++Index)
	{
		USplineMeshComponent* Segment = RopeSegments[Index];
		if (!IsValid(Segment)) continue;

		if (!bShowRope || Index >= ActiveSegmentCount)
		{
			Segment->SetVisibility(false);
			continue;
		}

		const float StartDistance = SplineLength * (static_cast<float>(Index) / ActiveSegmentCount);
		const float EndDistance = SplineLength * (static_cast<float>(Index + 1) / ActiveSegmentCount);
		const FVector StartPosition = RopeSpline->GetLocationAtDistanceAlongSpline(StartDistance, ESplineCoordinateSpace::Local);
		const FVector EndPosition = RopeSpline->GetLocationAtDistanceAlongSpline(EndDistance, ESplineCoordinateSpace::Local);
		const FVector StartTangent = RopeSpline->GetTangentAtDistanceAlongSpline(StartDistance, ESplineCoordinateSpace::Local);
		const FVector EndTangent = RopeSpline->GetTangentAtDistanceAlongSpline(EndDistance, ESplineCoordinateSpace::Local);

		Segment->SetStartAndEnd(StartPosition, StartTangent, EndPosition, EndTangent, true);
		Segment->SetVisibility(true);
	}
}

bool AWeapon_Rope::SweepRope(FHitResult& OutHit, const FVector& From, const FVector& To) const
{
	// bTraceComplex = false on purpose: sphere sweeps against triangle meshes
	// give no depenetration data when a particle starts inside geometry.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RopeSweep), /*bTraceComplex=*/false, this);
	if (OwningCharacter.IsValid())
	{
		Params.AddIgnoredActor(OwningCharacter.Get());
	}
 
	return GetWorld()->SweepSingleByChannel(
		OutHit, From, To, FQuat::Identity, RopeTraceChannel,
		FCollisionShape::MakeSphere(FMath::Max(1.0f, RopeCollisionRadius)), Params)
		&& OutHit.bBlockingHit;
}

void AWeapon_Rope::SimulateRopeStep(float StepSeconds, const FVector& StepAnchor)
{
	ParticlePositions[0] = StepAnchor;
	PreviousParticlePositions[0] = StepAnchor;
 
	if (bIsExtending)
	{
		CurrentRopeLength = FMath::Min(
			FMath::Max(0.0f, MaxRopeLength),
			CurrentRopeLength + FMath::Max(0.0f, ExtensionSpeed) * StepSeconds);
 
		const float SegmentRestLength = FMath::Max(1.0f, MaxRopeLength / FMath::Max(1, ParticlePositions.Num() - 1));
		for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
		{
			if (bParticleDeployed[Index])
			{
				continue;
			}
 
			const float MaterialDistance = SegmentRestLength * Index;
			if (MaterialDistance > CurrentRopeLength + KINDA_SMALL_NUMBER)
			{
				break;
			}
 
			// FIX: never teleport a particle across geometry. Sweep from the
			// previous particle (the hand for Index 1) to the planned spawn point.
			const FVector From = ParticlePositions[Index - 1];
			const FVector Desired = ParticleDeploymentPositions[Index];
 
			FHitResult PayoutHit;
			if (SweepRope(PayoutHit, From, Desired))
			{
				const FVector Contact = PayoutHit.bStartPenetrating
					? From
					: PayoutHit.Location + PayoutHit.ImpactNormal.GetSafeNormal() * CollisionSkin;
				ParticlePositions[Index] = Contact;
				PreviousParticlePositions[Index] = Contact;
				bParticleDeployed[Index] = true;
				bIsExtending = false; // surface reached: stop paying out rope
				UE_LOG(LogTemp, Verbose, TEXT("[AWeapon_Rope] Payout blocked by %s"), *GetNameSafe(PayoutHit.GetActor()));
				break;
			}
 
			ParticlePositions[Index] = Desired;
			const FVector LaunchVelocity = (ParticleLaunchVelocities.IsValidIndex(Index)
				? ParticleLaunchVelocities[Index]
				: RopeDirection * FMath::Max(0.0f, ThrowSpeed)) + AnchorVelocity;
			PreviousParticlePositions[Index] = Desired - LaunchVelocity * StepSeconds;
			bParticleDeployed[Index] = true;
		}
 
		if (CurrentRopeLength >= MaxRopeLength)
		{
			bIsExtending = false;
		}
	}
 
	// Snapshot of validated positions. Every collision sweep this step starts here.
	for (int32 Index = 0; Index < ParticlePositions.Num(); ++Index)
	{
		StepStartPositions[Index] = ParticlePositions[Index];
	}
 
	const FVector Gravity(0.0f, 0.0f, GetWorld()->GetGravityZ() * GravityScale);
	const float Damping = FMath::Clamp(1.0f - VelocityDamping, 0.0f, 1.0f);
 
	for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
	{
		if (!bParticleDeployed[Index])
		{
			continue;
		}
 
		GroundContactSteps[Index] = FMath::Max(0, GroundContactSteps[Index] - 1);
 
		const FVector Current = ParticlePositions[Index];
		const FVector Velocity = (Current - PreviousParticlePositions[Index]) * Damping;
		PreviousParticlePositions[Index] = Current;
		ParticlePositions[Index] = Current + Velocity + Gravity * (StepSeconds * StepSeconds);
	}
 
	// FIX: collision runs after EVERY constraint pass, so the last thing that
	// touches the particles is always a collision sweep from a validated position.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		SolveRopeConstraints();
		ResolveParticleCollisions();
	}
 
	ApplyGroundFriction();
	ResolveSegmentCollisions();
}

void AWeapon_Rope::ApplyGroundFriction()
{
	for (int32 Index = 1; Index < ParticlePositions.Num(); ++Index)
	{
		if (!bParticleDeployed.IsValidIndex(Index) || !bParticleDeployed[Index])
		{
			break;
		}
		if (GroundContactSteps[Index] <= 0)
		{
			continue;
		}
 
		// Uses world-up as the ground normal. Fine for floors; on steep slopes
		// store the contact normal per particle if you need it exact.
		const FVector Start = StepStartPositions[Index];
		const FVector Delta = ParticlePositions[Index] - Start;
		FVector Lateral(Delta.X, Delta.Y, 0.0f);
		const float LateralSize = Lateral.Size();
 
		if (LateralSize <= GroundStaticFriction)
		{
			Lateral = FVector::ZeroVector;
			ParticlePositions[Index] = Start + FVector(0.0f, 0.0f, Delta.Z);
			PreviousParticlePositions[Index] = ParticlePositions[Index]; // fully at rest
		}
		else
		{
			// Coulomb-style: moving still costs a fixed amount of displacement.
			Lateral *= (LateralSize - GroundStaticFriction) / LateralSize;
			ParticlePositions[Index] = Start + Lateral + FVector(0.0f, 0.0f, Delta.Z);
		}
	}
}

void AWeapon_Rope::ResolveSegmentCollisions()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
 
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RopeSegmentCheck), /*bTraceComplex=*/false, this);
	if (OwningCharacter.IsValid())
	{
		Params.AddIgnoredActor(OwningCharacter.Get());
	}
 
	// Starts at 1: the hand segment is skipped so standing next to a wall
	// can't pin the first particle.
	for (int32 Index = 1; Index + 1 < ParticlePositions.Num(); ++Index)
	{
		if (!bParticleDeployed.IsValidIndex(Index + 1) || !bParticleDeployed[Index + 1])
		{
			break;
		}
 
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(
			Hit, ParticlePositions[Index], ParticlePositions[Index + 1], RopeTraceChannel, Params))
		{
			continue;
		}
 
		// Push the segment out of the surface it clips, weighted toward the
		// nearer particle. Repeats every substep until the segment clears,
		// so a rope sliding over a wall edge rides up and over it.
		const FVector Push = Hit.ImpactNormal.GetSafeNormal() * (RopeCollisionRadius + CollisionSkin);
		ParticlePositions[Index] += Push * (1.0f - Hit.Time);
		ParticlePositions[Index + 1] += Push * Hit.Time;
	}
}


// =====================================================================
// Held rope visuals: hand-to-hand rope + dangling / swinging rope.
// Purely visual. None of this touches the thrown-rope simulation.
// =====================================================================

namespace
{
	// Dangling rope
	constexpr float GHeldDamping = 0.02f;               // per-step velocity loss
	constexpr float GHeldTransitionDamping = 0.10f;     // extra loss while the orbit winds down
	constexpr float GHeldSwingMomentumKeep = 0.40f;     // share of the orbit's speed handed to the sim during a blend
	constexpr float GHeldHookInvMass = 0.35f;           // < 1: the hook is heavier than the rope, so it hangs straight
	constexpr int32 GHeldConstraintIterations = 8;
	constexpr float GHeldFloorClearance = 3.0f;
	constexpr float GHeldCapsuleScale = 0.95f;          // keep the rope out of the character's body
	constexpr float GHeldUnrollStartScale = 0.08f;      // rope length when it starts paying out of the hand

	// Hand-to-hand rope
	constexpr float GHandRopeDamping = 0.04f;
	constexpr int32 GHandRopeIterations = 12;
	constexpr float GHandRopeLengthInterpSpeed = 18.0f;
}

float AWeapon_Rope::GetHeldRopeDangleLength() const
{
	return HeldRopeDangleLength > KINDA_SMALL_NUMBER
		? HeldRopeDangleLength
		: FMath::Max(10.0f, SwingVisualRadius * 0.55f);
}

bool AWeapon_Rope::GetLeftHandRopeLocation(FVector& OutLocation)
{
	const ACharacter* Character = OwningCharacter.Get();
	USkeletalMeshComponent* Mesh = IsValid(Character) ? Character->GetMesh() : nullptr;
	if (!IsValid(Mesh) || LeftHandSocketName.IsNone())
	{
		return false;
	}

	if (!Mesh->DoesSocketExist(LeftHandSocketName))
	{
		if (!bWarnedMissingLeftHandSocket)
		{
			bWarnedMissingLeftHandSocket = true;
			UE_LOG(LogTemp, Warning,
				TEXT("[AWeapon_Rope] Left hand bone/socket '%s' does not exist on the character mesh; the hand rope is hidden."),
				*LeftHandSocketName.ToString());
		}
		return false;
	}

	const FTransform HandTransform = Mesh->GetSocketTransform(LeftHandSocketName, RTS_World);
	OutLocation = HandTransform.TransformPosition(LeftHandRopeOffset);
	return true;
}

void AWeapon_Rope::HideHandRope()
{
	for (USplineMeshComponent* Segment : HandRopeSegments)
	{
		if (IsValid(Segment))
		{
			Segment->SetVisibility(false);
		}
	}
}

void AWeapon_Rope::HideSwingRopeComponents()
{
	for (USplineMeshComponent* Segment : RopeSegments)
	{
		if (IsValid(Segment))
		{
			Segment->SetVisibility(false);
		}
	}
	if (IsValid(HookMeshComponent))
	{
		HookMeshComponent->SetVisibility(false);
	}
}

void AWeapon_Rope::InitializeHandRope(const FVector& RightHand, const FVector& LeftHand)
{
	const int32 ParticleCount = FMath::Clamp(HandRopeSegmentCount, 2, MaxHandRopeSegments) + 1;
	const float Distance = FVector::Dist(RightHand, LeftHand);
	HandRopeRestLength = Distance * (1.0f + FMath::Max(0.0f, HandRopeSlackRatio)) + FMath::Max(0.0f, HandRopeMinSlack);

	// Start from a plausible sagging shape so the first frame is already calm.
	const float Slack = FMath::Max(0.0f, HandRopeRestLength - Distance);
	const float Sag = FMath::Sqrt(FMath::Max(0.0f, 3.0f * Distance * Slack / 8.0f));

	HandRopePositions.SetNum(ParticleCount);
	HandRopePrevious.SetNum(ParticleCount);
	for (int32 Index = 0; Index < ParticleCount; ++Index)
	{
		const float T = static_cast<float>(Index) / static_cast<float>(ParticleCount - 1);
		const FVector Position = FMath::Lerp(RightHand, LeftHand, T)
			- FVector::UpVector * (Sag * 4.0f * T * (1.0f - T));
		HandRopePositions[Index] = Position;
		HandRopePrevious[Index] = Position;
	}

	HeldLastRightHand = RightHand;
	HeldLastLeftHand = LeftHand;
	bHandRopeNeedsInit = false;
}

void AWeapon_Rope::InitializeHeldRope(const FVector& RightHand)
{
	const int32 SegmentCount = FMath::Clamp(SwingVisualSegmentCount, 2, FMath::Min(6, RopeSegments.Num()));
	const int32 ParticleCount = SegmentCount + 1;

	// Start almost fully retracted into the hand; StepHeldSwingRope pays the
	// rope out over HeldRopeUnrollTime.
	const float StartLength = GetHeldRopeDangleLength() * GHeldUnrollStartScale;

	HeldPositions.SetNum(ParticleCount);
	HeldPrevious.SetNum(ParticleCount);
	HeldLastDisplay.SetNum(ParticleCount);
	for (int32 Index = 0; Index < ParticleCount; ++Index)
	{
		const float T = static_cast<float>(Index) / static_cast<float>(SegmentCount);
		const FVector Position = RightHand - FVector::UpVector * (StartLength * T);
		HeldPositions[Index] = Position;
		HeldPrevious[Index] = Position;
		HeldLastDisplay[Index] = Position;
	}

	HeldUnrollElapsed = 0.0f;
	HeldAccumulator = 0.0f;
	HeldSwingBlend = 0.0f;
	HeldLastRightHand = RightHand;
	bHeldRopeNeedsInit = false;
}

void AWeapon_Rope::StepHandRope(float StepSeconds, const FVector& RightHand, const FVector& LeftHand)
{
	const int32 N = HandRopePositions.Num();
	if (N < 2)
	{
		return;
	}

	// Both ends are pinned to the hands.
	HandRopePositions[0] = RightHand;
	HandRopePrevious[0] = RightHand;
	HandRopePositions[N - 1] = LeftHand;
	HandRopePrevious[N - 1] = LeftHand;

	// The rope always matches the hand spacing plus a little slack, so it
	// extends and retracts with the hands and never gets pulled taut.
	const float Distance = FVector::Dist(RightHand, LeftHand);
	const float TargetLength = Distance * (1.0f + FMath::Max(0.0f, HandRopeSlackRatio))
		+ FMath::Max(0.0f, HandRopeMinSlack);
	HandRopeRestLength = FMath::FInterpTo(HandRopeRestLength, TargetLength, StepSeconds, GHandRopeLengthInterpSpeed);
	const float SegmentRest = HandRopeRestLength / static_cast<float>(N - 1);

	const FVector Gravity(0.0f, 0.0f, GetWorld() ? GetWorld()->GetGravityZ() * GravityScale : -980.0f);
	const float Damping = 1.0f - GHandRopeDamping;
	for (int32 Index = 1; Index < N - 1; ++Index)
	{
		const FVector Current = HandRopePositions[Index];
		const FVector Velocity = (Current - HandRopePrevious[Index]) * Damping;
		HandRopePrevious[Index] = Current;
		HandRopePositions[Index] = Current + Velocity + Gravity * (StepSeconds * StepSeconds);
	}

	for (int32 Iteration = 0; Iteration < GHandRopeIterations; ++Iteration)
	{
		for (int32 Index = 0; Index < N - 1; ++Index)
		{
			const float WeightA = Index == 0 ? 0.0f : 1.0f;
			const float WeightB = Index + 1 == N - 1 ? 0.0f : 1.0f;
			const float WeightSum = WeightA + WeightB;
			if (WeightSum <= 0.0f)
			{
				continue;
			}

			const FVector Delta = HandRopePositions[Index + 1] - HandRopePositions[Index];
			const float Dist = Delta.Size();
			if (Dist < KINDA_SMALL_NUMBER)
			{
				continue;
			}

			// Two-sided: the rope keeps its length, so it can neither stretch nor squash.
			const FVector Correction = Delta * ((Dist - SegmentRest) / Dist);
			HandRopePositions[Index] += Correction * (WeightA / WeightSum);
			HandRopePositions[Index + 1] -= Correction * (WeightB / WeightSum);
		}
	}
}

void AWeapon_Rope::StepHeldSwingRope(float StepSeconds, const FVector& Anchor, bool bBlendingOut)
{
	const int32 N = HeldPositions.Num();
	if (N < 2 || !GetWorld())
	{
		return;
	}

	HeldPositions[0] = Anchor;
	HeldPrevious[0] = Anchor;

	// Pay the rope out of the hand.
	HeldUnrollElapsed += StepSeconds;
	const float UnrollAlpha = HeldRopeUnrollTime > KINDA_SMALL_NUMBER
		? FMath::Clamp(HeldUnrollElapsed / HeldRopeUnrollTime, 0.0f, 1.0f) : 1.0f;
	const float RopeLength = GetHeldRopeDangleLength()
		* FMath::Lerp(GHeldUnrollStartScale, 1.0f, FMath::SmoothStep(0.0f, 1.0f, UnrollAlpha));
	const float SegmentRest = RopeLength / static_cast<float>(N - 1);

	// Body and floor, so the rope hangs beside the character instead of through it.
	const ACharacter* Character = OwningCharacter.Get();
	const UCapsuleComponent* Capsule = IsValid(Character) ? Character->GetCapsuleComponent() : nullptr;
	const FVector CharacterLocation = IsValid(Character) ? Character->GetActorLocation() : Anchor;
	const float CapsuleRadius = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.0f;
	const float CapsuleHalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.0f;
	const float AxisHalfLength = FMath::Max(0.0f, CapsuleHalfHeight - CapsuleRadius);
	const FVector AxisBottom = CharacterLocation - FVector::UpVector * AxisHalfLength;
	const float MinBodyDistance = CapsuleRadius * GHeldCapsuleScale;
	const float FloorZ = CharacterLocation.Z - CapsuleHalfHeight + GHeldFloorClearance;
	const FVector FallbackSide = IsValid(Character) ? Character->GetActorRightVector() : FVector::RightVector;

	const FVector Gravity(0.0f, 0.0f, GetWorld()->GetGravityZ() * GravityScale);
	const float Damping = 1.0f - GHeldDamping - (bBlendingOut ? GHeldTransitionDamping : 0.0f);

	for (int32 Index = 1; Index < N; ++Index)
	{
		const FVector Current = HeldPositions[Index];
		const FVector Velocity = (Current - HeldPrevious[Index]) * Damping;
		HeldPrevious[Index] = Current;
		HeldPositions[Index] = Current + Velocity + Gravity * (StepSeconds * StepSeconds);
	}

	auto InverseMass = [N](int32 Index)
	{
		return Index == 0 ? 0.0f : (Index == N - 1 ? GHeldHookInvMass : 1.0f);
	};

	for (int32 Iteration = 0; Iteration < GHeldConstraintIterations; ++Iteration)
	{
		for (int32 Index = 0; Index < N - 1; ++Index)
		{
			const float WeightA = InverseMass(Index);
			const float WeightB = InverseMass(Index + 1);
			const float WeightSum = WeightA + WeightB;
			if (WeightSum <= 0.0f)
			{
				continue;
			}

			const FVector Delta = HeldPositions[Index + 1] - HeldPositions[Index];
			const float Dist = Delta.Size();
			if (Dist < KINDA_SMALL_NUMBER)
			{
				continue;
			}

			const FVector Correction = Delta * ((Dist - SegmentRest) / Dist);
			HeldPositions[Index] += Correction * (WeightA / WeightSum);
			HeldPositions[Index + 1] -= Correction * (WeightB / WeightSum);
		}

		for (int32 Index = 1; Index < N; ++Index)
		{
			FVector& Position = HeldPositions[Index];

			// Push out of the character capsule.
			const float AxisT = FMath::Clamp(
				FVector::DotProduct(Position - AxisBottom, FVector::UpVector), 0.0f, 2.0f * AxisHalfLength);
			const FVector AxisPoint = AxisBottom + FVector::UpVector * AxisT;
			const FVector Offset = Position - AxisPoint;
			const float OffsetSize = Offset.Size();
			if (OffsetSize < MinBodyDistance)
			{
				const FVector Direction = OffsetSize > 1.0f ? Offset / OffsetSize : FallbackSide;
				Position = AxisPoint + Direction * MinBodyDistance;
			}

			if (Position.Z < FloorZ)
			{
				Position.Z = FloorZ;
			}
		}
	}

	// Rope lying on the floor should not skate around: bleed off sideways speed on contact.
	for (int32 Index = 1; Index < N; ++Index)
	{
		if (HeldPositions[Index].Z <= FloorZ + 0.01f)
		{
			HeldPrevious[Index].Z = HeldPositions[Index].Z;
			HeldPrevious[Index].X = FMath::Lerp(HeldPrevious[Index].X, HeldPositions[Index].X, 0.5f);
			HeldPrevious[Index].Y = FMath::Lerp(HeldPrevious[Index].Y, HeldPositions[Index].Y, 0.5f);
		}
	}
}

void AWeapon_Rope::ComputeSwingPose(int32 SegmentCount, TArray<FVector>& OutPoints) const
{
	OutPoints.SetNum(SegmentCount + 1);

	const ACharacter* Character = OwningCharacter.Get();
	const FVector Hand = GetActorLocation();
	const FVector WorldUp = FVector::UpVector;

	// Orbit angle. The hook position is analytic (a function of time), not
	// chased by a spring, so it always makes true circles.
	const float SpinUpDuration = FMath::Max(0.01f, SwingVisualSpinUpDuration);
	const float SpinUp = FMath::Clamp(SwingVisualSpinUpFraction, 0.01f, 0.99f);
	const float Alpha = FMath::Clamp(SwingVisualElapsed / SpinUpDuration, 0.0f, 1.0f) * SpinUp;
	const float Speed01 = FMath::Clamp(Alpha / SpinUp, 0.0f, 1.0f);
	const float IntegratedRotationTime = SwingVisualElapsed < SpinUpDuration
		? FMath::Square(SwingVisualElapsed) / (2.0f * SpinUpDuration)
		: SwingVisualElapsed - (0.5f * SpinUpDuration);
	const float TurnsPerSecond = FMath::Max(0.1f, SwingVisualTurns);
	const float DirectionSign = SwingVisualDirection < 0.0f ? -1.0f : 1.0f;
	const float AngleRadians = 2.0f * PI * TurnsPerSecond * IntegratedRotationTime * DirectionSign;

	FVector InitialRadial = IsValid(Character)
		? FVector::VectorPlaneProject(Character->GetActorRightVector(), WorldUp).GetSafeNormal()
		: FVector::RightVector;
	if (InitialRadial.IsNearlyZero())
	{
		InitialRadial = FVector::RightVector;
	}
	const FVector Radial = FQuat(WorldUp, AngleRadians).RotateVector(InitialRadial).GetSafeNormal();
	const FVector MoveDirection = FVector::CrossProduct(WorldUp, Radial) * DirectionSign;

	// Orbit centre: over the hand horizontally, lifted to above the head.
	const float CapsuleHalfHeight = (IsValid(Character) && Character->GetCapsuleComponent())
		? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	const float HeadTopZ = (IsValid(Character) ? Character->GetActorLocation().Z : Hand.Z) + CapsuleHalfHeight;
	const float OverheadZ = FMath::Max(Hand.Z, HeadTopZ + SwingVisualOverheadClearance);
	const float Raise = FMath::SmoothStep(0.0f, FMath::Clamp(SwingVisualRaiseFraction, 0.01f, 1.0f), Alpha);
	const FVector OrbitCenter(Hand.X, Hand.Y, FMath::Lerp(Hand.Z, OverheadZ, Raise));

	const float FullRadius = FMath::Max(10.0f, SwingVisualRadius);
	const float Radius = FMath::Lerp(
		FullRadius * FMath::Clamp(SwingVisualStartRadiusFraction, 0.05f, 1.0f), FullRadius,
		FMath::SmoothStep(0.0f, SpinUp, Alpha));

	const FVector HookPosition = OrbitCenter + Radial * Radius
		- WorldUp * FMath::Max(0.0f, SwingHookVerticalDrop);

	// Rope shape: sag fades out and the middle bows backwards as the swing speeds up.
	const float TrailLength = Radius * FMath::Clamp(SwingVisualTrailFraction, 0.0f, 1.0f) * Speed01;
	const float Droop = FMath::Max(0.0f, SwingRopeSag) * (1.0f - 0.85f * Speed01);
	for (int32 PointIndex = 0; PointIndex <= SegmentCount; ++PointIndex)
	{
		const float T = static_cast<float>(PointIndex) / static_cast<float>(SegmentCount);
		const float Bow = 4.0f * T * (1.0f - T);
		OutPoints[PointIndex] = FMath::Lerp(Hand, HookPosition, T)
			- MoveDirection * (TrailLength * Bow)
			- WorldUp * (Droop * Bow);
	}
}

void AWeapon_Rope::RenderHeldSwingRope()
{
	const int32 PointCount = HeldDisplayPoints.Num();
	if (PointCount < 2 || !IsValid(RopeSpline))
	{
		return;
	}
	const int32 SegmentCount = PointCount - 1;
	const FTransform ActorTM = GetActorTransform();

	RopeSpline->ClearSplinePoints(false);
	for (int32 PointIndex = 0; PointIndex < PointCount; ++PointIndex)
	{
		RopeSpline->AddSplinePoint(
			ActorTM.InverseTransformPosition(HeldDisplayPoints[PointIndex]),
			ESplineCoordinateSpace::Local, false);
		RopeSpline->SetSplinePointType(PointIndex, ESplinePointType::Curve, false);
	}
	RopeSpline->UpdateSpline();

	for (int32 Index = 0; Index < RopeSegments.Num(); ++Index)
	{
		USplineMeshComponent* Segment = RopeSegments[Index];
		if (!IsValid(Segment))
		{
			continue;
		}

		if (Index >= SegmentCount)
		{
			Segment->SetVisibility(false);
			continue;
		}

		const FVector StartPosition = RopeSpline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::Local);
		const FVector EndPosition = RopeSpline->GetLocationAtSplinePoint(Index + 1, ESplineCoordinateSpace::Local);
		const FVector StartTangent = RopeSpline->GetTangentAtSplinePoint(Index, ESplineCoordinateSpace::Local);
		const FVector EndTangent = RopeSpline->GetTangentAtSplinePoint(Index + 1, ESplineCoordinateSpace::Local);
		Segment->SetStartAndEnd(StartPosition, StartTangent, EndPosition, EndTangent, true);
		Segment->SetVisibility(true);
	}

	if (IsValid(HookMeshComponent) && IsValid(HookMesh))
	{
		const FVector HookPosition = HeldDisplayPoints.Last();
		const FVector HookTangent = (HookPosition - HeldDisplayPoints[PointCount - 2]).GetSafeNormal();
		const FRotator HookRotation = (HookTangent.IsNearlyZero()
			? FVector::DownVector : HookTangent).Rotation() + HookRotationOffset;
		const FVector HookWorldPosition = HookPosition + HookRotation.RotateVector(HookPositionOffset);
		HookMeshComponent->SetWorldLocationAndRotation(HookWorldPosition, HookRotation);
		HookMeshComponent->SetRelativeScale3D(HookScale);
		HookMeshComponent->SetVisibility(true);
	}
	else if (IsValid(HookMeshComponent))
	{
		HookMeshComponent->SetVisibility(false);
	}
}

void AWeapon_Rope::RenderHandRope()
{
	const int32 N = HandRopePositions.Num();
	if (N < 2)
	{
		HideHandRope();
		return;
	}

	const FTransform ActorTM = GetActorTransform();
	const int32 SegmentCount = FMath::Min(N - 1, HandRopeSegments.Num());
	for (int32 Index = 0; Index < HandRopeSegments.Num(); ++Index)
	{
		USplineMeshComponent* Segment = HandRopeSegments[Index];
		if (!IsValid(Segment))
		{
			continue;
		}

		if (Index >= SegmentCount)
		{
			Segment->SetVisibility(false);
			continue;
		}

		// Catmull-Rom tangents computed directly from the particles.
		const FVector P0 = HandRopePositions[Index];
		const FVector P1 = HandRopePositions[Index + 1];
		const FVector T0 = Index == 0
			? (P1 - P0) : (P1 - HandRopePositions[Index - 1]) * 0.5f;
		const FVector T1 = Index + 1 == N - 1
			? (P1 - P0) : (HandRopePositions[Index + 2] - P0) * 0.5f;

		Segment->SetStartAndEnd(
			ActorTM.InverseTransformPosition(P0), ActorTM.InverseTransformVector(T0),
			ActorTM.InverseTransformPosition(P1), ActorTM.InverseTransformVector(T1), true);
		Segment->SetVisibility(true);
	}
}

void AWeapon_Rope::UpdateHeldRope(float DeltaSeconds)
{
	const ACharacter* Character = OwningCharacter.Get();
	const bool bLifecycle = IsRopeLifecycleActive();

	if (!bHeldInHand || !IsValid(Character) || !IsValid(RopeSegmentMesh) || !IsValid(RopeSpline))
	{
		bHeldRopeNeedsInit = true;
		bHandRopeNeedsInit = true;
		HideHandRope();
		if (!bLifecycle)
		{
			HideSwingRopeComponents();
		}
		return;
	}

	const FVector RightHand = GetActorLocation();
	FVector LeftHand = RightHand;
	const bool bHasLeftHand = bShowHandRope && GetLeftHandRopeLocation(LeftHand);
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);

	if (bLifecycle)
	{
		// A thrown rope owns the segments and the hook. When it is over,
		// the dangling rope pays out of the hand again.
		bHeldRopeNeedsInit = true;
		HeldSwingBlend = 0.0f;
	}
	else if (bHeldRopeNeedsInit)
	{
		InitializeHeldRope(RightHand);
	}

	if (bHasLeftHand && bHandRopeNeedsInit)
	{
		InitializeHandRope(RightHand, LeftHand);
	}
	else if (!bHasLeftHand)
	{
		bHandRopeNeedsInit = true;
	}

	const FVector PreviousRight = HeldLastRightHand;
	const FVector PreviousLeft = HeldLastLeftHand;
	HeldLastRightHand = RightHand;
	HeldLastLeftHand = LeftHand;

	// Blend weight between the dangling pose (0) and the overhead orbit (1).
	// The orbit phase keeps running while it blends out, so the hook winds
	// down instead of freezing.
	if (!bLifecycle)
	{
		const float Target = bSwingVisualActive ? 1.0f : 0.0f;
		const float Rate = Dt / FMath::Max(0.01f, Target > HeldSwingBlend ? SwingBlendInTime : SwingBlendOutTime);
		HeldSwingBlend = HeldSwingBlend < Target
			? FMath::Min(Target, HeldSwingBlend + Rate)
			: FMath::Max(Target, HeldSwingBlend - Rate);

		if (bSwingVisualActive || HeldSwingBlend > 0.0f)
		{
			SwingVisualElapsed += Dt;
		}
		else
		{
			SwingVisualElapsed = 0.0f;
		}
	}

	// Fixed-step simulation of both ropes. The hands are interpolated across
	// the substeps so the ropes see smooth motion.
	HeldAccumulator += Dt;
	const int32 StepCount = FMath::FloorToInt(HeldAccumulator / SimulationStep);
	HeldAccumulator -= StepCount * SimulationStep;

	const bool bBlendingOut = !bSwingVisualActive && HeldSwingBlend > 0.0f;
	for (int32 Step = 1; Step <= StepCount; ++Step)
	{
		const float StepAlpha = static_cast<float>(Step) / static_cast<float>(StepCount);
		const FVector StepRight = FMath::Lerp(PreviousRight, RightHand, StepAlpha);

		if (bHasLeftHand && HandRopePositions.Num() >= 2)
		{
			StepHandRope(SimulationStep, StepRight, FMath::Lerp(PreviousLeft, LeftHand, StepAlpha));
		}
		if (!bLifecycle && HeldPositions.Num() >= 2)
		{
			StepHeldSwingRope(SimulationStep, StepRight, bBlendingOut);
		}
	}

	// ---- Hand-to-hand rope ----
	if (bHasLeftHand && HandRopePositions.Num() >= 2)
	{
		// Visual ends always sit exactly on the hands.
		HandRopePositions[0] = RightHand;
		HandRopePrevious[0] = RightHand;
		HandRopePositions.Last() = LeftHand;
		HandRopePrevious.Last() = LeftHand;
		RenderHandRope();
	}
	else
	{
		HideHandRope();
	}

	// ---- Swing rope: dangling <-> overhead orbit ----
	if (bLifecycle || HeldPositions.Num() < 2)
	{
		return;
	}

	HeldPositions[0] = RightHand;
	HeldPrevious[0] = RightHand;

	const int32 PointCount = HeldPositions.Num();
	HeldDisplayPoints = HeldPositions;
	if (HeldSwingBlend > 0.0f)
	{
		ComputeSwingPose(PointCount - 1, HeldPoseScratch);
		const float Eased = FMath::SmoothStep(0.0f, 1.0f, HeldSwingBlend);
		const float VelocityScale = FMath::Min(SimulationStep / FMath::Max(Dt, 0.0001f), 4.0f);

		for (int32 Index = 1; Index < PointCount; ++Index)
		{
			const FVector Shown = FMath::Lerp(HeldPositions[Index], HeldPoseScratch[Index], Eased);
			const FVector ShownStepVelocity = (Shown - HeldLastDisplay[Index]) * VelocityScale;

			// Feed the blended pose back into the simulation. The simulation
			// is therefore always continuous with what is on screen, and when the
			// blend ends it carries a share of the orbit's momentum and falls
			// into the dangling pose instead of snapping.
			HeldDisplayPoints[Index] = Shown;
			HeldPositions[Index] = Shown;
			HeldPrevious[Index] = Shown - ShownStepVelocity * GHeldSwingMomentumKeep;
		}
	}
	HeldDisplayPoints[0] = RightHand;

	for (int32 Index = 0; Index < PointCount; ++Index)
	{
		HeldLastDisplay[Index] = HeldDisplayPoints[Index];
	}

	// Kept up to date for anything that reads the hook state.
	const FVector HookPosition = HeldDisplayPoints.Last();
	SwingHookVelocity = (bSwingHookInitialized && Dt > SMALL_NUMBER)
		? (HookPosition - SwingHookPosition) / Dt : FVector::ZeroVector;
	SwingHookPosition = HookPosition;
	bSwingHookInitialized = true;

	RenderHeldSwingRope();
}


// =====================================================================
// Ropeable handles / levers
// =====================================================================

ARopePullHandle* AWeapon_Rope::FindRopeHandleTarget(
	const FVector& ViewLocation, const FVector& ViewDirection, float MaxDistance) const
{
	UWorld* World = GetWorld();
	ACharacter* Character = OwningCharacter.Get();
	if (!World || !IsValid(Character) || ViewDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const FVector Anchor = GetActorLocation();
	const float MaxDistanceSquared = FMath::Square(MaxDistance);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RopeHandleAim), true, Character);
	Params.AddIgnoredActor(this);

	// 1) Exact: whatever the crosshair is on.
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(
		Hit, ViewLocation, ViewLocation + ViewDirection * 10000.0f, ECC_Visibility, Params)
		&& Hit.bBlockingHit)
	{
		ARopePullHandle* Handle = Cast<ARopePullHandle>(Hit.GetActor());
		if (IsValid(Handle) && Handle->CanBeRoped()
			&& FVector::DistSquared(Anchor, Handle->GetRopeAttachLocation()) <= MaxDistanceSquared)
		{
			return Handle;
		}
	}

	// 2) Forgiving: the best handle inside a small cone, with a clear view of it.
	const float HalfAngle = bUseNonAimTargeting
		? FMath::Max(NonAimTargetingHalfAngle, HandleAimAssistHalfAngle) : HandleAimAssistHalfAngle;
	const float MinimumDot = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfAngle, 0.0f, 60.0f)));
	const FVector AimDirection = ViewDirection.GetSafeNormal();

	ARopePullHandle* Best = nullptr;
	float BestDot = MinimumDot;
	for (TActorIterator<ARopePullHandle> It(World); It; ++It)
	{
		ARopePullHandle* Candidate = *It;
		if (!IsValid(Candidate) || !Candidate->CanBeRoped())
		{
			continue;
		}

		const FVector Point = Candidate->GetRopeAttachLocation();
		const FVector ToCandidate = Point - ViewLocation;
		if (FVector::DistSquared(Anchor, Point) > MaxDistanceSquared || ToCandidate.IsNearlyZero())
		{
			continue;
		}

		const float Dot = FVector::DotProduct(AimDirection, ToCandidate.GetSafeNormal());
		if (Dot < BestDot)
		{
			continue;
		}

		FHitResult Los;
		if (World->LineTraceSingleByChannel(Los, ViewLocation, Point, ECC_Visibility, Params)
			&& Los.GetActor() != Candidate)
		{
			continue;
		}

		Best = Candidate;
		BestDot = Dot;
	}
	return Best;
}

bool AWeapon_Rope::TryBeginHandlePull()
{
	ARopePullHandle* Handle = PullHandle.Get();
	if (!IsValid(Handle) || !GetWorld() || ParticlePositions.Num() < 2)
	{
		return false;
	}

	if (!Handle->CanBeRoped())
	{
		// Opened (or disabled) while the rope was in flight: just a normal throw now.
		PullHandle.Reset();
		return false;
	}

	int32 LastDeployedIndex = INDEX_NONE;
	for (int32 Index = 0; Index < bParticleDeployed.Num(); ++Index)
	{
		if (bParticleDeployed[Index]) LastDeployedIndex = Index;
		else break;
	}
	if (LastDeployedIndex < 1) return false;

	// Same idea as catching an enemy: the deployed rope has to reach the point
	// the throw was aimed at.
	const FVector AttachPoint = Handle->GetRopeAttachLocation();
	const float SegmentRestLength = FMath::Max(
		1.0f, MaxRopeLength / FMath::Max(1, ParticlePositions.Num() - 1));
	const float CatchRadius = FMath::Max(Handle->RopeCatchRadius, RopeCollisionRadius * 4.0f)
		+ SegmentRestLength * 0.5f;

	int32 ClosestIndex = INDEX_NONE;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 Index = 1; Index <= LastDeployedIndex; ++Index)
	{
		const float D = FVector::DistSquared(ParticlePositions[Index], AttachPoint);
		if (D < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = D;
			ClosestIndex = Index;
		}
	}
	if (ClosestIndex == INDEX_NONE || ClosestDistanceSquared > FMath::Square(CatchRadius))
	{
		return false;
	}

	// No catching through walls.
	FCollisionQueryParams LosParams(SCENE_QUERY_STAT(RopeHandleCatchLOS), false, this);
	LosParams.AddIgnoredActor(Handle);
	if (OwningCharacter.IsValid())
	{
		LosParams.AddIgnoredActor(OwningCharacter.Get());
	}
	FHitResult LosHit;
	if (GetWorld()->LineTraceSingleByChannel(
		LosHit, ParticlePositions[ClosestIndex], AttachPoint, RopeTraceChannel, LosParams))
	{
		return false;
	}

	BeginHandlePull(Handle);
	return bIsPullingHandle;
}

void AWeapon_Rope::BeginHandlePull(ARopePullHandle* Handle)
{
	if (!IsValid(Handle) || bIsPullingHandle)
	{
		return;
	}

	// This starts the handle's own rotation. From here on the handle is
	// autonomous; the rope only waits for it to finish.
	if (!Handle->BeginRopePull(OwningCharacter.Get()))
	{
		PullHandle.Reset();
		return;
	}

	PullHandle = Handle;
	bIsPullingHandle = true;
	bIsExtending = false;
	for (int32 Index = 0; Index < bParticleDeployed.Num(); ++Index)
	{
		bParticleDeployed[Index] = true;
	}

	ACharacter* Character = OwningCharacter.Get();
	bool bMounted = false;
	if (ACombatCharacterBase* CombatCharacter = Cast<ACombatCharacterBase>(Character))
	{
		bMounted = CombatCharacter->RidingComponent && CombatCharacter->RidingComponent->IsMounted();
	}

	// Pull animation, fitted to the handle's open duration so they end together.
	UAnimMontage* Montage = bMounted ? MountedHandlePullMontage.Get() : HandlePullMontage.Get();
	if (IsValid(Character) && IsValid(Montage) && IsValid(Character->GetMesh()))
	{
		if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
		{
			float PlayRate = 1.0f;
			const float Duration = Handle->GetPullDuration();
			if (bFitHandlePullMontageToDuration && Duration > 0.05f)
			{
				PlayRate = FMath::Clamp(
					Montage->GetPlayLength() / Duration, MinHandlePullPlayRate, MaxHandlePullPlayRate);
			}
			if (Anim->Montage_Play(Montage, PlayRate) > 0.0f)
			{
				ActiveHandlePullMontage = Montage;
			}
		}
	}

	// Hold the character in place, so the stretched rope cannot be walked away from.
	if (bLockMovementWhilePullingHandle && !bMounted && IsValid(Character))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			if (Movement->IsMovingOnGround())
			{
				Movement->StopMovementImmediately();
				Movement->DisableMovement();
				bHandleMovementLocked = true;
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[AWeapon_Rope] Caught handle %s. Pull animation fitted to %.2fs."),
		*GetNameSafe(Handle), Handle->GetPullDuration());
}

void AWeapon_Rope::UpdateHandlePull(float DeltaSeconds)
{
	ARopePullHandle* Handle = PullHandle.Get();
	if (!IsValid(Handle))
	{
		ResetRopeVisual();
		return;
	}

	const FVector Anchor = GetActorLocation();
	const FVector AttachPoint = Handle->GetRopeAttachLocation();

	// The handle turns on its own. When it has finished, or if the rope is
	// stretched further than it can reach, the rope's part is over: contract.
	const bool bHandleFinished = Handle->IsOpen();
	const bool bOverstretched = FVector::Dist(Anchor, AttachPoint)
		> MaxRopeLength * FMath::Max(1.0f, HandleRopeBreakDistanceScale);
	if (bHandleFinished || bOverstretched)
	{
		BeginRopeRetraction();
		return;
	}

	if (ParticlePositions.Num() > 0)
	{
		ParticlePositions[0] = Anchor;
		PreviousParticlePositions[0] = Anchor;
	}

	// Stretched: every particle is pulled onto the straight line between the
	// hand and the handle. The end is snapped to the attach point, which turns
	// with the handle, so the rope follows the lever through its whole swing.
	const int32 LastIndex = ParticlePositions.Num() - 1;
	for (int32 Index = 1; Index <= LastIndex; ++Index)
	{
		if (!bParticleDeployed.IsValidIndex(Index) || !bParticleDeployed[Index]) break;
		const float Alpha = static_cast<float>(Index) / static_cast<float>(LastIndex);
		const FVector Desired = FMath::Lerp(Anchor, AttachPoint, Alpha);
		ParticlePositions[Index] = FMath::VInterpTo(
			ParticlePositions[Index], Desired, DeltaSeconds, FMath::Max(0.1f, HandleRopeTautenSpeed));
		PreviousParticlePositions[Index] = ParticlePositions[Index];
	}
	if (bParticleDeployed.IsValidIndex(LastIndex) && bParticleDeployed[LastIndex])
	{
		ParticlePositions[LastIndex] = AttachPoint;
		PreviousParticlePositions[LastIndex] = AttachPoint;
	}

	RopeStartLocation = Anchor;
	RopeEndLocation = AttachPoint;
	UpdateRopeVisual();
}

void AWeapon_Rope::EndHandlePull(bool bStopMontage)
{
	ACharacter* Character = OwningCharacter.Get();

	if (bStopMontage)
	{
		UAnimMontage* Montage = ActiveHandlePullMontage.Get();
		if (IsValid(Character) && IsValid(Character->GetMesh()) && IsValid(Montage))
		{
			if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
			{
				if (Anim->Montage_IsPlaying(Montage))
				{
					Anim->Montage_Stop(0.2f, Montage);
				}
			}
		}
	}
	ActiveHandlePullMontage.Reset();

	if (bHandleMovementLocked)
	{
		bHandleMovementLocked = false;
		if (IsValid(Character))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				// Only undo our own lock, and never bring a dead character back to life.
				const UDamageHandlerComponent* Damage = Character->FindComponentByClass<UDamageHandlerComponent>();
				if (Movement->MovementMode == MOVE_None && !(Damage && Damage->bIsDead))
				{
					Movement->SetMovementMode(MOVE_Walking);
				}
			}
		}
	}
}
