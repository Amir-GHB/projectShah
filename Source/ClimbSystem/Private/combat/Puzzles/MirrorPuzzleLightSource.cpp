#include "combat/Puzzles/MirrorPuzzleLightSource.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "combat/Puzzles/MirrorPuzzleMirror.h"

AMirrorPuzzleLightSource::AMirrorPuzzleLightSource()
{
	PrimaryActorTick.bCanEverTick = true;

	PuzzleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PuzzleRoot"));
	SetRootComponent(PuzzleRoot);

	LightSourcePoint = CreateDefaultSubobject<USceneComponent>(TEXT("LightSourcePoint"));
	LightSourcePoint->SetupAttachment(PuzzleRoot);
}

void AMirrorPuzzleLightSource::BeginPlay()
{
	Super::BeginPlay();
	InitializeMirrorChain();

	if (bEvaluateOnBeginPlay)
	{
		ReevaluatePuzzle();
	}
}

void AMirrorPuzzleLightSource::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateBeamOpacity(DeltaSeconds);
}

void AMirrorPuzzleLightSource::InitializeMirrorChain()
{
	InitializedMirrors.Reset();
	TSet<AMirrorPuzzleMirror*> Visited;
	AMirrorPuzzleMirror* CurrentMirror = FirstMirror;

	while (IsValid(CurrentMirror) && !Visited.Contains(CurrentMirror))
	{
		Visited.Add(CurrentMirror);
		InitializedMirrors.Add(CurrentMirror);
		CurrentMirror->SetPuzzleContext(this, PuzzleRoot);
		CurrentMirror = CurrentMirror->NextMirror;
	}
}

void AMirrorPuzzleLightSource::NotifyMirrorTransformChanged(AMirrorPuzzleMirror* ChangedMirror)
{
	if (!IsValid(ChangedMirror))
	{
		return;
	}

	// The controller owns validation. Mirrors do not run their own Tick checks.
	ReevaluatePuzzle();
}

bool AMirrorPuzzleLightSource::GetFinalTargetWorldLocation(FVector& OutLocation) const
{
	// An assigned actor reference takes precedence. The explicit flag is useful
	// when a missing actor reference should be treated as an invalid setup.
	if (IsValid(FinalTarget) || bUseFinalTargetActor)
	{
		if (!IsValid(FinalTarget))
		{
			return false;
		}
		OutLocation = FinalTarget->GetActorLocation();
		return true;
	}

	OutLocation = PuzzleRoot->GetComponentTransform().TransformPosition(FinalTargetLocation);
	return true;
}

AMirrorPuzzleLightSource::FBeamSegmentState& AMirrorPuzzleLightSource::GetOrCreateBeamSegment(int32 Index)
{
	while (BeamSegments.Num() <= Index)
	{
		FBeamSegmentState NewState;
		if (IsValid(BeamMesh))
		{
			UStaticMeshComponent* BeamComponent = NewObject<UStaticMeshComponent>(this);
			BeamComponent->SetMobility(EComponentMobility::Movable);
			BeamComponent->SetStaticMesh(BeamMesh);
			BeamComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BeamComponent->SetGenerateOverlapEvents(false);
			BeamComponent->SetCastShadow(false);
			BeamComponent->SetHiddenInGame(true);
			BeamComponent->SetupAttachment(PuzzleRoot);
			AddInstanceComponent(BeamComponent);
			BeamComponent->RegisterComponent();

			UMaterialInterface* SourceMaterial = IsValid(BeamMaterial)
				? BeamMaterial.Get()
				: BeamMesh->GetMaterial(0);
			if (IsValid(SourceMaterial))
			{
				NewState.DynamicMaterial = UMaterialInstanceDynamic::Create(SourceMaterial, this);
				BeamComponent->SetMaterial(0, NewState.DynamicMaterial);
				if (IsValid(NewState.DynamicMaterial))
				{
					NewState.DynamicMaterial->SetVectorParameterValue(BeamColorParameter, BeamColor);
					NewState.DynamicMaterial->SetScalarParameterValue(BeamOpacityParameter, 0.0f);
				}
			}
			NewState.Component = BeamComponent;
		}
		BeamSegments.Add(NewState);
	}

	return BeamSegments[Index];
}

void AMirrorPuzzleLightSource::SetBeamSegment(int32 Index, const FVector& Start, const FVector& End, float TargetOpacity)
{
	if (FVector::DistSquared(Start, End) <= FMath::Square(0.5f))
	{
		return;
	}

	FBeamSegmentState& State = GetOrCreateBeamSegment(Index);
	if (!IsValid(State.Component))
	{
		return;
	}

	const FVector Delta = End - Start;
	const float Length = Delta.Size();
	const float MeshLength = BeamMesh->GetBounds().BoxExtent.X * 2.0f;
	const float SafeMeshLength = FMath::Max(1.0f, MeshLength);

	State.Component->SetWorldLocation((Start + End) * 0.5f);
	State.Component->SetWorldRotation(Delta.Rotation());
	State.Component->SetWorldScale3D(FVector(Length / SafeMeshLength, BeamThickness, BeamThickness));
	State.Component->SetHiddenInGame(false);
	State.TargetOpacity = FMath::Clamp(TargetOpacity, 0.0f, 1.0f);

	if (IsValid(State.DynamicMaterial))
	{
		State.DynamicMaterial->SetVectorParameterValue(BeamColorParameter, BeamColor);
	}
}

void AMirrorPuzzleLightSource::AddBeamPath(
	const FVector& Start,
	const FVector& End,
	float StartOpacity,
	float EndOpacity,
	int32 Subdivisions)
{
	const int32 Count = FMath::Max(1, Subdivisions);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float T0 = static_cast<float>(Index) / static_cast<float>(Count);
		const float T1 = static_cast<float>(Index + 1) / static_cast<float>(Count);
		const FVector SegmentStart = FMath::Lerp(Start, End, T0);
		const FVector SegmentEnd = FMath::Lerp(Start, End, T1);
		const float Opacity = FMath::Lerp(StartOpacity, EndOpacity, (T0 + T1) * 0.5f);
		SetBeamSegment(BeamWriteIndex++, SegmentStart, SegmentEnd, Opacity);
	}
}

void AMirrorPuzzleLightSource::FadeUnusedBeamSegments()
{
	for (int32 Index = BeamWriteIndex; Index < BeamSegments.Num(); ++Index)
	{
		BeamSegments[Index].TargetOpacity = 0.0f;
	}
}

void AMirrorPuzzleLightSource::UpdateBeamOpacity(float DeltaSeconds)
{
	for (FBeamSegmentState& State : BeamSegments)
	{
		if (!IsValid(State.Component))
		{
			continue;
		}

		State.CurrentOpacity = FMath::FInterpTo(
			State.CurrentOpacity,
			State.TargetOpacity,
			DeltaSeconds,
			FMath::Max(0.0f, BeamActivationSpeed));

		if (IsValid(State.DynamicMaterial))
		{
			State.DynamicMaterial->SetScalarParameterValue(BeamOpacityParameter, State.CurrentOpacity);
		}

		if (State.CurrentOpacity <= 0.005f && State.TargetOpacity <= 0.005f)
		{
			State.Component->SetHiddenInGame(true);
		}
		else
		{
			State.Component->SetHiddenInGame(false);
		}
	}
}

void AMirrorPuzzleLightSource::ReevaluatePuzzle()
{
	BeamWriteIndex = 0;
	LastValidatedMirrorCount = 0;
	const bool bWasComplete = bPuzzleComplete;
	bPuzzleComplete = false;

	if (!IsValid(FirstMirror) || !IsValid(LightSourcePoint))
	{
		FadeUnusedBeamSegments();
		return;
	}

	TSet<AMirrorPuzzleMirror*> Visited;
	AMirrorPuzzleMirror* CurrentMirror = FirstMirror;
	FVector BeamStart = LightSourcePoint->GetComponentLocation();
	bool bReachedFinalTarget = false;

	while (IsValid(CurrentMirror))
	{
		if (Visited.Contains(CurrentMirror))
		{
			// A circular chain is invalid. Stop at the repeated reference.
			break;
		}

		Visited.Add(CurrentMirror);
		CurrentMirror->SetPuzzleContext(this, PuzzleRoot);
		++LastValidatedMirrorCount;

		if (!CurrentMirror->IsAtRequiredLocation())
		{
			// The beam aims for the authored correct location, not the displaced mirror.
			AddBeamPath(
				BeamStart,
				CurrentMirror->GetRequiredWorldLocation(),
				1.0f,
				0.0f,
				FMath::Max(2, FadeSegmentCount));
			break;
		}

		const FVector Incoming = CurrentMirror->GetIncomingBeamWorldLocation();
		AddBeamPath(BeamStart, Incoming, 1.0f, 1.0f, 1);

		if (!CurrentMirror->IsAtRequiredRotation())
		{
			const FVector Outgoing = CurrentMirror->GetOutgoingBeamWorldLocation();
			AddBeamPath(Incoming, Outgoing, 1.0f, 1.0f, 1);

			FVector WrongDirection = CurrentMirror->GetIncorrectOutgoingWorldDirection();
			if (WrongDirection.IsNearlyZero())
			{
				WrongDirection = CurrentMirror->GetActorForwardVector();
			}
			AddBeamPath(
				Outgoing,
				Outgoing + WrongDirection * WrongRotationPreviewDistance,
				1.0f,
				0.0f,
				FMath::Max(2, FadeSegmentCount));
			break;
		}

		BeamStart = CurrentMirror->GetOutgoingBeamWorldLocation();
		if (!IsValid(CurrentMirror->NextMirror))
		{
			FVector TargetLocation = FVector::ZeroVector;
			if (GetFinalTargetWorldLocation(TargetLocation))
			{
				AddBeamPath(BeamStart, TargetLocation, 1.0f, 1.0f, 1);
				bReachedFinalTarget = true;
			}
			break;
		}

		CurrentMirror = CurrentMirror->NextMirror;
	}

	bPuzzleComplete = bReachedFinalTarget;
	FadeUnusedBeamSegments();

	if (bPuzzleComplete && !bWasComplete)
	{
		OnPuzzleCompleted.Broadcast(this);
	}
}
