#include "combat/Puzzles/MirrorPuzzleMirror.h"

#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "combat/Puzzles/MirrorPuzzleLightSource.h"

AMirrorPuzzleMirror::AMirrorPuzzleMirror()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	MirrorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorMesh"));
	MirrorMesh->SetupAttachment(SceneRoot);
	MirrorMesh->SetMobility(EComponentMobility::Movable);
	MirrorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	IncomingBeamPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("IncomingBeamPoint"));
	IncomingBeamPoint->SetupAttachment(SceneRoot);
	IncomingBeamPoint->ArrowColor = FColor(80, 180, 255);
	IncomingBeamPoint->ArrowSize = 1.5f;

	OutgoingBeamPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("OutgoingBeamPoint"));
	OutgoingBeamPoint->SetupAttachment(SceneRoot);
	OutgoingBeamPoint->ArrowColor = FColor(255, 190, 60);
	OutgoingBeamPoint->ArrowSize = 1.5f;
}

void AMirrorPuzzleMirror::SetPuzzleContext(AMirrorPuzzleLightSource* InPuzzle, USceneComponent* InPuzzleRoot)
{
	OwningPuzzle = InPuzzle;
	if (PuzzleRoot != InPuzzleRoot || !bHasInitialPuzzleTransform)
	{
		PuzzleRoot = InPuzzleRoot;
		CaptureInitialPuzzleTransform();
	}
}

FTransform AMirrorPuzzleMirror::GetPuzzleRootTransform() const
{
	return IsValid(PuzzleRoot) ? PuzzleRoot->GetComponentTransform() : FTransform::Identity;
}

void AMirrorPuzzleMirror::CaptureInitialPuzzleTransform()
{
	InitialPuzzleSpaceTransform = GetActorTransform().GetRelativeTransform(GetPuzzleRootTransform());
	bHasInitialPuzzleTransform = true;
	CurrentRotationStep = 0;
}

FVector AMirrorPuzzleMirror::GetPuzzleSpaceLocation() const
{
	return GetActorTransform().GetRelativeTransform(GetPuzzleRootTransform()).GetLocation();
}

FRotator AMirrorPuzzleMirror::GetPuzzleSpaceRotation() const
{
	return GetActorTransform().GetRelativeTransform(GetPuzzleRootTransform()).Rotator();
}

FVector AMirrorPuzzleMirror::GetRequiredWorldLocation() const
{
	return GetPuzzleRootTransform().TransformPosition(RequiredLocation);
}

FRotator AMirrorPuzzleMirror::GetRequiredWorldRotation() const
{
	const FQuat WorldRotation = GetPuzzleRootTransform().GetRotation() * RequiredRotation.Quaternion();
	return WorldRotation.Rotator();
}

bool AMirrorPuzzleMirror::IsAtRequiredLocation() const
{
	return FVector::Distance(GetPuzzleSpaceLocation(), RequiredLocation) <= FMath::Max(0.0f, LocationTolerance);
}

bool AMirrorPuzzleMirror::IsAtRequiredRotation() const
{
	const FQuat Current = GetPuzzleSpaceRotation().Quaternion().GetNormalized();
	const FQuat Required = RequiredRotation.Quaternion().GetNormalized();
	const float ErrorDegrees = FMath::RadiansToDegrees(Current.AngularDistance(Required));
	return ErrorDegrees <= FMath::Max(0.0f, RotationTolerance);
}

FVector AMirrorPuzzleMirror::GetIncomingBeamWorldLocation() const
{
	return IsValid(IncomingBeamPoint) ? IncomingBeamPoint->GetComponentLocation() : GetActorLocation();
}

FVector AMirrorPuzzleMirror::GetOutgoingBeamWorldLocation() const
{
	return IsValid(OutgoingBeamPoint) ? OutgoingBeamPoint->GetComponentLocation() : GetActorLocation();
}

FVector AMirrorPuzzleMirror::GetIncorrectOutgoingWorldDirection() const
{
	return GetActorTransform().TransformVectorNoScale(IncorrectOutgoingDirectionLocal).GetSafeNormal();
}

void AMirrorPuzzleMirror::MoveMirror(FVector LocalInput, float DistanceCm)
{
	if (!bHasInitialPuzzleTransform || FMath::IsNearlyZero(DistanceCm))
	{
		return;
	}

	LocalInput = LocalInput.GetClampedToMaxSize(1.0f);
	const FVector AllowedInput(
		LocalInput.X * FMath::Clamp(TranslationAxes.X, 0.0f, 1.0f),
		LocalInput.Y * FMath::Clamp(TranslationAxes.Y, 0.0f, 1.0f),
		LocalInput.Z * FMath::Clamp(TranslationAxes.Z, 0.0f, 1.0f));

	const FVector DeltaPuzzle = AllowedInput * DistanceCm;
	const FTransform PuzzleTransform = GetPuzzleRootTransform();
	const FVector CurrentPuzzleLocation = GetPuzzleSpaceLocation();
	const FVector RequestedPuzzleLocation = CurrentPuzzleLocation + DeltaPuzzle;
	const FVector FromInitial = RequestedPuzzleLocation - InitialPuzzleSpaceTransform.GetLocation();
	const FVector ClampedPuzzleLocation = InitialPuzzleSpaceTransform.GetLocation()
		+ FromInitial.GetClampedToMaxSize(FMath::Max(0.0f, MaxTranslationDistance));

	const FVector NewWorldLocation = PuzzleTransform.TransformPosition(ClampedPuzzleLocation);
	SetActorLocation(NewWorldLocation);
	NotifyPuzzleOfTransformChange();
}

void AMirrorPuzzleMirror::RotateMirrorSteps(int32 StepCount)
{
	if (StepCount == 0)
	{
		return;
	}

	const FVector Axis = RotationAxis.GetSafeNormal();
	if (Axis.IsNearlyZero())
	{
		return;
	}

	const int32 SafeStepCount = FMath::Max(1, RotationStepCount);
	const int32 SignedSteps = StepCount;
	const float AngleDegrees = RotationStepDegrees * static_cast<float>(SignedSteps);
	const FQuat DeltaRotation(Axis, FMath::DegreesToRadians(AngleDegrees));
	SetActorRotation(GetActorQuat() * DeltaRotation);
	CurrentRotationStep = ((CurrentRotationStep + SignedSteps) % SafeStepCount + SafeStepCount) % SafeStepCount;
	NotifyPuzzleOfTransformChange();
}

void AMirrorPuzzleMirror::ResetMirrorTransform()
{
	if (!bHasInitialPuzzleTransform)
	{
		return;
	}

	const FTransform WorldTransform = InitialPuzzleSpaceTransform * GetPuzzleRootTransform();
	SetActorTransform(WorldTransform);
	CurrentRotationStep = 0;
	NotifyPuzzleOfTransformChange();
}

void AMirrorPuzzleMirror::NotifyPuzzleOfTransformChange()
{
	if (IsValid(OwningPuzzle))
	{
		OwningPuzzle->NotifyMirrorTransformChanged(this);
	}
}
