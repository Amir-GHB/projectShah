// Copyright Epic Games, Inc. All Rights Reserved.

#include "puzzles/mirror/LinkedMirror.h"

#include "interaction/InteractionComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	FVector AxisToVector(const ELinkedMirrorAxis Axis)
	{
		switch (Axis)
		{
		case ELinkedMirrorAxis::X: return FVector::ForwardVector;
		case ELinkedMirrorAxis::Y: return FVector::RightVector;
		default:                   return FVector::UpVector;
		}
	}

	UInteractionComponent* FindInteraction(AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UInteractionComponent>() : nullptr;
	}
}

ALinkedMirror::ALinkedMirror()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only ticks while animating

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Movable);

	MirrorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorMesh"));
	MirrorMesh->SetupAttachment(SceneRoot);
	MirrorMesh->SetMobility(EComponentMobility::Movable);

	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(SceneRoot);
	InteractionRange->SetSphereRadius(InteractionRadius);
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionRange->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionRange->SetGenerateOverlapEvents(true);
	InteractionRange->OnComponentBeginOverlap.AddDynamic(this, &ALinkedMirror::OnRangeBeginOverlap);
	InteractionRange->OnComponentEndOverlap.AddDynamic(this, &ALinkedMirror::OnRangeEndOverlap);
}

void ALinkedMirror::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	InteractionRange->SetSphereRadius(FMath::Max(InteractionRadius, 1.0f));
}

void ALinkedMirror::BeginPlay()
{
	Super::BeginPlay();

	CachePose();

	// Any transform change (our own animation or external movement) is reported to the light source
	if (USceneComponent* Root = GetRootComponent())
	{
		TransformUpdatedHandle = Root->TransformUpdated.AddUObject(this, &ALinkedMirror::HandleRootTransformUpdated);
	}

	ApplyInteractionState();
}

void ALinkedMirror::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USceneComponent* Root = GetRootComponent())
	{
		Root->TransformUpdated.Remove(TransformUpdatedHandle);
	}
	TransformUpdatedHandle.Reset();

	Super::EndPlay(EndPlayReason);
}

void ALinkedMirror::CachePose()
{
	InitialLocation = GetActorLocation();
	InitialRotation = GetActorQuat();
	CurrentAngle = 0.0f;
	bMotionActive = false;
	bPoseCached = true;
}

// ---------------------------------------------------------------------------------------------
// Pose validation
// ---------------------------------------------------------------------------------------------

FTransform ALinkedMirror::GetRequiredTransform() const
{
	return FTransform(RequiredRotation, RequiredLocation, GetActorScale3D());
}

FVector ALinkedMirror::GetCurrentReflectionPoint() const
{
	return GetActorTransform().TransformPosition(ReflectionPointOffset);
}

FVector ALinkedMirror::GetRequiredReflectionPoint() const
{
	return GetRequiredTransform().TransformPosition(ReflectionPointOffset);
}

FLinkedMirrorState ALinkedMirror::GetMirrorState() const
{
	FLinkedMirrorState State;
	State.LocationError = static_cast<float>(FVector::Dist(GetActorLocation(), RequiredLocation));
	State.RotationErrorDegrees = static_cast<float>(
		FMath::RadiansToDegrees(GetActorQuat().AngularDistance(RequiredRotation.Quaternion())));
	State.bPositionCorrect = State.LocationError <= LocationTolerance;
	State.bRotationCorrect = State.RotationErrorDegrees <= RotationTolerance;
	return State;
}

FQuat ALinkedMirror::GetRotationErrorQuat() const
{
	FQuat Error = GetActorQuat() * RequiredRotation.Quaternion().Inverse();
	Error.Normalize();
	return Error;
}

float ALinkedMirror::GetDisplacementFromInitial() const
{
	return bPoseCached ? static_cast<float>(FVector::Dist(GetActorLocation(), InitialLocation)) : 0.0f;
}

FVector ALinkedMirror::GetHandleWorldLocation(const int32 HandleIndex) const
{
	return RotationHandles.IsValidIndex(HandleIndex)
		? GetActorTransform().TransformPosition(RotationHandles[HandleIndex].LocalLocation)
		: GetActorLocation();
}

void ALinkedMirror::CaptureRequiredPoseFromCurrent()
{
	Modify();
	RequiredLocation = GetActorLocation();
	RequiredRotation = GetActorRotation();
}

// ---------------------------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------------------------

void ALinkedMirror::Interaction(AActor* Interactor)
{
	// Never queue input: ignore it while disabled or animating
	if (!bInteractionEnabled || bMotionActive || !IsValid(Interactor))
	{
		return;
	}

	const FVector InteractorLocation = Interactor->GetActorLocation();

	switch (InteractionMode)
	{
	case ELinkedMirrorInteractionMode::PushOnly:
		PushAwayFrom(InteractorLocation);
		break;

	case ELinkedMirrorInteractionMode::RotateOnly:
		{
			// Nearest handle decides the direction, wherever the player stands
			const int32 Handle = FindHandleForInteractor(InteractorLocation, false);
			const bool bReverse = RotationHandles.IsValidIndex(Handle) && RotationHandles[Handle].bReverseDirection;
			RotateMirror(bReverse ? -1 : 1);
		}
		break;

	case ELinkedMirrorInteractionMode::PushOrRotate:
	default:
		{
			const int32 Handle = FindHandleForInteractor(InteractorLocation, true);
			if (RotationHandles.IsValidIndex(Handle))
			{
				RotateMirror(RotationHandles[Handle].bReverseDirection ? -1 : 1);
			}
			else
			{
				PushAwayFrom(InteractorLocation);
			}
		}
		break;
	}
}

int32 ALinkedMirror::FindHandleForInteractor(const FVector& InteractorLocation, const bool bRequireWithinRadius) const
{
	int32 BestIndex = INDEX_NONE;
	double BestDistanceSquared = TNumericLimits<double>::Max();

	for (int32 Index = 0; Index < RotationHandles.Num(); ++Index)
	{
		const FLinkedMirrorRotationHandle& Handle = RotationHandles[Index];
		const double DistanceSquared = FVector::DistSquared(GetHandleWorldLocation(Index), InteractorLocation);

		if (bRequireWithinRadius && DistanceSquared > FMath::Square(static_cast<double>(Handle.ActivationRadius)))
		{
			continue;
		}
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestIndex = Index;
		}
	}
	return BestIndex;
}

bool ALinkedMirror::PushAwayFrom(const FVector& FromWorldLocation)
{
	// Push along the allowed axis that best matches "away from the player"
	const FVector Away = GetActorLocation() - FromWorldLocation;

	const bool bAllowed[3] = { MovementAxes.bAllowX, MovementAxes.bAllowY, MovementAxes.bAllowZ };
	const FVector LocalAxes[3] = { FVector::ForwardVector, FVector::RightVector, FVector::UpVector };

	double BestProjection = -1.0;
	FVector BestDirection = FVector::ZeroVector;

	for (int32 i = 0; i < 3; ++i)
	{
		if (!bAllowed[i])
		{
			continue;
		}
		const FVector Axis = ToWorldAxis(LocalAxes[i], MovementAxisSpace);
		const double Dot = FVector::DotProduct(Away, Axis);
		if (FMath::Abs(Dot) > BestProjection)
		{
			BestProjection = FMath::Abs(Dot);
			BestDirection = Dot >= 0.0 ? Axis : -Axis;
		}
	}

	return PushMirror(BestDirection);
}

bool ALinkedMirror::PushMirror(FVector WorldDirection)
{
	if (!bPoseCached || bMotionActive || WorldDirection.IsNearlyZero())
	{
		return false;
	}

	// Strip every component that is not along an allowed axis
	const bool bAllowed[3] = { MovementAxes.bAllowX, MovementAxes.bAllowY, MovementAxes.bAllowZ };
	const FVector LocalAxes[3] = { FVector::ForwardVector, FVector::RightVector, FVector::UpVector };

	FVector Constrained = FVector::ZeroVector;
	for (int32 i = 0; i < 3; ++i)
	{
		if (bAllowed[i])
		{
			const FVector Axis = ToWorldAxis(LocalAxes[i], MovementAxisSpace);
			Constrained += Axis * FVector::DotProduct(WorldDirection, Axis);
		}
	}
	if (!Constrained.Normalize())
	{
		return false;
	}

	// Offset from the initial location, kept inside the displacement sphere
	const FVector CurrentOffset = GetActorLocation() - InitialLocation;
	const FVector TargetOffset = (CurrentOffset + Constrained * PushStepDistance)
		.GetClampedToMaxSize(GetEffectiveMaxDisplacement());

	if (FVector::DistSquared(TargetOffset, CurrentOffset) < FMath::Square(0.5))
	{
		return false; // already at the limit
	}

	BeginMotion(TargetOffset, CurrentAngle, PushDuration);
	return true;
}

bool ALinkedMirror::RotateMirror(const int32 Steps)
{
	if (!bPoseCached || bMotionActive || Steps == 0)
	{
		return false;
	}

	const FVector CurrentOffset = GetActorLocation() - InitialLocation;
	BeginMotion(CurrentOffset, CurrentAngle + static_cast<float>(Steps) * RotationStepDegrees, RotationDuration);
	return true;
}

FVector ALinkedMirror::ToWorldAxis(const FVector& LocalAxis, const ELinkedMirrorAxisSpace Space) const
{
	return (Space == ELinkedMirrorAxisSpace::InitialLocal)
		? InitialRotation.RotateVector(LocalAxis).GetSafeNormal()
		: LocalAxis;
}

FVector ALinkedMirror::GetWorldRotationAxis() const
{
	return ToWorldAxis(AxisToVector(RotationAxis), RotationAxisSpace);
}

float ALinkedMirror::GetEffectiveMaxDisplacement() const
{
	return FMath::Clamp(MaxDisplacement, 0.0f, MaxAllowedDisplacement);
}

// ---------------------------------------------------------------------------------------------
// Motion
// ---------------------------------------------------------------------------------------------

void ALinkedMirror::BeginMotion(const FVector& TargetOffset, const float TargetAngle, const float Duration)
{
	MotionStartOffset = GetActorLocation() - InitialLocation;
	MotionTargetOffset = TargetOffset;
	MotionStartAngle = CurrentAngle;
	MotionTargetAngle = TargetAngle;
	MotionDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	MotionElapsed = 0.0f;
	bMotionActive = true;

	SetActorTickEnabled(true);
	OnMirrorTransformChanged.Broadcast(this); // lets the puzzle know the mirror is no longer settled
}

void ALinkedMirror::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bMotionActive)
	{
		SetActorTickEnabled(false);
		return;
	}

	MotionElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(MotionElapsed / MotionDuration, 0.0f, 1.0f);
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, EaseExponent);

	ApplyPose(FMath::Lerp(MotionStartOffset, MotionTargetOffset, Eased),
		FMath::Lerp(MotionStartAngle, MotionTargetAngle, Eased));

	if (Alpha >= 1.0f)
	{
		FinishMotion();
	}
}

void ALinkedMirror::FinishMotion()
{
	// Clear the flag first so observers reacting to the final transform see a settled mirror
	bMotionActive = false;
	ApplyPose(MotionTargetOffset, FRotator::NormalizeAxis(MotionTargetAngle));
	SetActorTickEnabled(false);
	OnMirrorTransformChanged.Broadcast(this);
}

void ALinkedMirror::ApplyPose(const FVector& Offset, const float AngleDegrees)
{
	CurrentAngle = AngleDegrees;

	const FQuat Rotation = FQuat(GetWorldRotationAxis(), FMath::DegreesToRadians(AngleDegrees)) * InitialRotation;
	SetActorLocationAndRotation(InitialLocation + Offset, Rotation, false, nullptr, ETeleportType::None);
}

void ALinkedMirror::HandleRootTransformUpdated(USceneComponent* UpdatedComponent,
	EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport)
{
	OnMirrorTransformChanged.Broadcast(this);
}

// ---------------------------------------------------------------------------------------------
// Interaction range registration (mirrors the project's other interactables)
// ---------------------------------------------------------------------------------------------

void ALinkedMirror::SetInteractionEnabled(const bool bEnabled)
{
	if (bInteractionEnabled == bEnabled)
	{
		return;
	}
	bInteractionEnabled = bEnabled;
	ApplyInteractionState();
}

void ALinkedMirror::ApplyInteractionState()
{
	if (bInteractionEnabled)
	{
		InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		RegisterOverlappingInteractors();
	}
	else
	{
		// Unregister first: no end-overlap events fire once collision is off
		UnregisterOverlappingInteractors();
		InteractionRange->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ALinkedMirror::RegisterOverlappingInteractors()
{
	TArray<AActor*> OverlappingActors;
	InteractionRange->GetOverlappingActors(OverlappingActors);
	for (AActor* Actor : OverlappingActors)
	{
		if (UInteractionComponent* Interaction = FindInteraction(Actor))
		{
			Interaction->RegisterInteractable(this, InteractionRange);
		}
	}
}

void ALinkedMirror::UnregisterOverlappingInteractors()
{
	TArray<AActor*> OverlappingActors;
	InteractionRange->GetOverlappingActors(OverlappingActors);
	for (AActor* Actor : OverlappingActors)
	{
		if (UInteractionComponent* Interaction = FindInteraction(Actor))
		{
			Interaction->UnregisterInteractable(this);
		}
	}
}

void ALinkedMirror::OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bInteractionEnabled)
	{
		if (UInteractionComponent* Interaction = FindInteraction(OtherActor))
		{
			Interaction->RegisterInteractable(this, InteractionRange);
		}
	}
}

void ALinkedMirror::OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (UInteractionComponent* Interaction = FindInteraction(OtherActor))
	{
		Interaction->UnregisterInteractable(this);
	}
}
