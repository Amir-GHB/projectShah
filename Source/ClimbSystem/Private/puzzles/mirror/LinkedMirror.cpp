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
	PushStage = 0;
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
	// Primary input pushes. Never queue input: ignore it while disabled or animating.
	if (!bInteractionEnabled || bMotionActive || InteractionMode == ELinkedMirrorInteractionMode::RotateOnly)
	{
		return;
	}
	AdvancePush();
}

void ALinkedMirror::SecondaryInteraction(AActor* Interactor)
{
	// Secondary input rotates
	if (!bInteractionEnabled || bMotionActive || InteractionMode == ELinkedMirrorInteractionMode::PushOnly)
	{
		return;
	}
	RotateMirror(1);
}

bool ALinkedMirror::AdvancePush()
{
	if (!bPoseCached || bMotionActive || PushSequence.IsEmpty())
	{
		return false;
	}

	// Keep the stage valid even if PushSequence was edited at runtime
	const int32 StageCount = PushSequence.Num() * 2;
	PushStage = PushStage % StageCount;

	// Even stage: resting in the middle -> go to the next position. Odd stage: go back to the middle.
	// Offsets are absolute from the initial location, so a position is never stacked on another one.
	FVector TargetOffset = FVector::ZeroVector;
	if (PushStage % 2 == 0)
	{
		TargetOffset = PushDirectionToWorldVector(PushSequence[PushStage / 2]) * GetEffectivePushDistance();
	}

	PushStage = (PushStage + 1) % StageCount;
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

bool ALinkedMirror::IsAtMiddlePosition() const
{
	return (PushStage % 2) == 0;
}

ELinkedMirrorPushDirection ALinkedMirror::GetCurrentPushDirection() const
{
	const int32 Index = (PushStage - 1) / 2;
	return (PushStage % 2 == 1 && PushSequence.IsValidIndex(Index))
		? PushSequence[Index]
		: ELinkedMirrorPushDirection::Right;
}

FVector ALinkedMirror::PushDirectionToWorldVector(const ELinkedMirrorPushDirection Direction) const
{
	FVector Local = FVector::ZeroVector;
	switch (Direction)
	{
	case ELinkedMirrorPushDirection::Right: Local = FVector::RightVector;    break;
	case ELinkedMirrorPushDirection::Left:  Local = FVector::LeftVector;     break;
	case ELinkedMirrorPushDirection::Front: Local = FVector::ForwardVector;  break;
	case ELinkedMirrorPushDirection::Back:  Local = FVector::BackwardVector; break;
	case ELinkedMirrorPushDirection::Up:    Local = FVector::UpVector;       break;
	case ELinkedMirrorPushDirection::Down:  Local = FVector::DownVector;     break;
	}
	return ToWorldAxis(Local, MovementAxisSpace);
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

float ALinkedMirror::GetEffectivePushDistance() const
{
	// The 1 m displacement limit is enforced here as well as in the property's clamp
	return FMath::Clamp(PushDistance, 0.0f, MaxAllowedDisplacement);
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
