// Copyright Epic Games, Inc. All Rights Reserved.

#include "puzzles/mirror/LinkedMirrorLightSource.h"

#include "ClimbSystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "puzzles/mirror/LightBeamRendererComponent.h"
#include "puzzles/mirror/LightBeamSplineComponent.h"
#include "puzzles/mirror/LinkedMirror.h"

namespace
{
	/** Ignore segments shorter than this; they carry no visible beam. */
	constexpr double MinSegmentLength = 0.1;
}

ALinkedMirrorLightSource::ALinkedMirrorLightSource()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only ticks when a mirror moved
	PrimaryActorTick.TickGroup = TG_PostPhysics;    // after the mirrors have moved this frame

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	SourceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SourceMesh"));
	SourceMesh->SetupAttachment(SceneRoot);

	BeamOrigin = CreateDefaultSubobject<USceneComponent>(TEXT("BeamOrigin"));
	BeamOrigin->SetupAttachment(SceneRoot);

	BeamRenderer = CreateDefaultSubobject<ULightBeamSplineComponent>(TEXT("BeamRenderer"));
}

void ALinkedMirrorLightSource::BeginPlay()
{
	Super::BeginPlay();

	RebuildMirrorChain();
	ReevaluateBeamPath();
}

void ALinkedMirrorLightSource::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromChain();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------
// Chain handling
// ---------------------------------------------------------------------------------------------

bool ALinkedMirrorLightSource::ResolveChain(TArray<ALinkedMirror*>& OutChain, FString& OutProblem) const
{
	OutChain.Reset();
	OutProblem.Reset();

	if (!IsValid(FirstMirror))
	{
		OutProblem = TEXT("FirstMirror is not set.");
		return false;
	}

	TSet<const ALinkedMirror*> Visited;
	const int32 MaxLength = FMath::Max(MaxChainLength, 1);

	for (ALinkedMirror* Mirror = FirstMirror; Mirror != nullptr; Mirror = Mirror->GetNextMirror())
	{
		if (!IsValid(Mirror))
		{
			OutProblem = TEXT("The chain contains a mirror that is being destroyed.");
			return false;
		}
		if (Visited.Contains(Mirror))
		{
			OutProblem = FString::Printf(TEXT("Circular NextMirror reference at '%s'."), *Mirror->GetName());
			return false;
		}
		if (OutChain.Num() >= MaxLength)
		{
			OutProblem = FString::Printf(TEXT("Mirror chain is longer than MaxChainLength (%d)."), MaxLength);
			return false;
		}

		Visited.Add(Mirror);
		OutChain.Add(Mirror);
	}

	return true;
}

void ALinkedMirrorLightSource::RebuildMirrorChain()
{
	UnbindFromChain();

	TArray<ALinkedMirror*> NewChain;
	FString Problem;
	bChainValid = ResolveChain(NewChain, Problem);

	// Even an invalid chain keeps its valid prefix so the beam can still be shown
	ChainMirrors.Reset();
	for (ALinkedMirror* Mirror : NewChain)
	{
		ChainMirrors.Add(Mirror);
	}

	if (!bChainValid && Problem != LastChainProblem)
	{
		UE_LOG(LogClimbSystem, Warning, TEXT("%s: invalid mirror chain - %s The puzzle cannot be completed."),
			*GetName(), *Problem);
	}
	LastChainProblem = Problem;

	BindToChain();
	bPathDirty = true;
}

void ALinkedMirrorLightSource::BindToChain()
{
	for (ALinkedMirror* Mirror : ChainMirrors)
	{
		if (IsValid(Mirror))
		{
			Mirror->OnMirrorTransformChanged.AddUniqueDynamic(this, &ALinkedMirrorLightSource::HandleMirrorTransformChanged);
		}
	}
}

void ALinkedMirrorLightSource::UnbindFromChain()
{
	for (ALinkedMirror* Mirror : ChainMirrors)
	{
		if (IsValid(Mirror))
		{
			Mirror->OnMirrorTransformChanged.RemoveDynamic(this, &ALinkedMirrorLightSource::HandleMirrorTransformChanged);
		}
	}
}

TArray<ALinkedMirror*> ALinkedMirrorLightSource::GetMirrorChain() const
{
	TArray<ALinkedMirror*> Result;
	for (ALinkedMirror* Mirror : ChainMirrors)
	{
		Result.Add(Mirror);
	}
	return Result;
}

void ALinkedMirrorLightSource::HandleMirrorTransformChanged(ALinkedMirror* Mirror)
{
	// Many mirrors may change in one frame; re-evaluate once, after they have all moved
	bPathDirty = true;
	SetActorTickEnabled(true);
}

void ALinkedMirrorLightSource::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bPathDirty)
	{
		ReevaluateBeamPath();
	}
	SetActorTickEnabled(false);
}

// ---------------------------------------------------------------------------------------------
// Beam path
// ---------------------------------------------------------------------------------------------

FVector ALinkedMirrorLightSource::GetTargetPoint() const
{
	return IsValid(TargetActor)
		? TargetActor->GetActorTransform().TransformPosition(TargetOffset)
		: GetActorLocation();
}

void ALinkedMirrorLightSource::ReevaluateBeamPath()
{
	bPathDirty = false;

	// Pick up NextMirror changes made at runtime (cheap: bounded walk, no allocations beyond the array)
	{
		TArray<ALinkedMirror*> CurrentChain;
		FString Problem;
		const bool bValidNow = ResolveChain(CurrentChain, Problem);

		bool bChanged = (bValidNow != bChainValid) || (CurrentChain.Num() != ChainMirrors.Num());
		for (int32 i = 0; !bChanged && i < CurrentChain.Num(); ++i)
		{
			bChanged = CurrentChain[i] != ChainMirrors[i];
		}
		if (bChanged)
		{
			RebuildMirrorChain();
			bPathDirty = false;
		}
	}

	BuildBeamPath(BeamResult);
	PushToRenderer();
	UpdateCompletion();

	OnBeamPathUpdated.Broadcast(BeamResult);
}

void ALinkedMirrorLightSource::BuildBeamPath(FLinkedMirrorBeamResult& OutResult) const
{
	OutResult = FLinkedMirrorBeamResult();
	OutResult.bChainValid = bChainValid;
	OutResult.NumMirrors = ChainMirrors.Num();

	if (ChainMirrors.IsEmpty())
	{
		return;
	}

	auto AddSegment = [&OutResult](const FVector& Start, const FVector& End, const bool bFadeOut)
	{
		if (FVector::Dist(Start, End) >= MinSegmentLength)
		{
			OutResult.Segments.Emplace(Start, End, bFadeOut);
		}
	};

	FVector Current = BeamOrigin->GetComponentLocation();
	FVector LastDirection = GetActorForwardVector(); // only a fallback for degenerate geometry
	bool bPathBroken = false;

	for (int32 Index = 0; Index < ChainMirrors.Num(); ++Index)
	{
		const ALinkedMirror* Mirror = ChainMirrors[Index];
		if (!IsValid(Mirror))
		{
			bPathBroken = true;
			break;
		}

		if (Mirror->IsMoving())
		{
			OutResult.bMirrorsSettled = false;
		}

		const FLinkedMirrorState State = Mirror->GetMirrorState();
		const FVector RequiredPoint = Mirror->GetRequiredReflectionPoint();

		// Wrong position: the beam aims at where the mirror SHOULD be, passes through and fades out
		if (!State.bPositionCorrect)
		{
			FVector Direction = (RequiredPoint - Current).GetSafeNormal();
			if (Direction.IsNearlyZero())
			{
				Direction = LastDirection;
			}
			AddSegment(Current, RequiredPoint, false);
			AddSegment(RequiredPoint, RequiredPoint + Direction * IncorrectBeamLength, true);
			bPathBroken = true;
			break;
		}

		// Right position: the beam follows the predefined path and ends at the required reflection
		// point, so its direction never depends on where inside the tolerance the mirror sits
		const FVector Impact = RequiredPoint;
		AddSegment(Current, Impact, false);

		const FVector Incoming = (Impact - Current).GetSafeNormal();
		if (!Incoming.IsNearlyZero())
		{
			LastDirection = Incoming;
		}

		// Right position, wrong rotation: bend away from the ideal path by the rotation error
		if (!State.bRotationCorrect)
		{
			FVector NextTarget;
			if (Index + 1 < ChainMirrors.Num() && IsValid(ChainMirrors[Index + 1]))
			{
				NextTarget = ChainMirrors[Index + 1]->GetRequiredReflectionPoint();
			}
			else if (HasValidTarget())
			{
				NextTarget = GetTargetPoint();
			}
			else
			{
				NextTarget = Impact + LastDirection * IncorrectBeamLength;
			}

			FVector Ideal = (NextTarget - Impact).GetSafeNormal();
			if (Ideal.IsNearlyZero())
			{
				Ideal = LastDirection;
			}

			const FVector Deflected = ComputeDeflectedDirection(Ideal, Mirror->GetRotationErrorQuat());
			AddSegment(Impact, Impact + Deflected * IncorrectBeamLength, true);
			bPathBroken = true;
			break;
		}

		// Fully correct: continue from here
		Current = Impact;
		++OutResult.NumCorrectMirrors;
	}

	OutResult.bAllMirrorsCorrect = !bPathBroken && OutResult.NumCorrectMirrors == ChainMirrors.Num();

	// Last mirror correct: the beam travels on to the target (only for a valid chain)
	if (OutResult.bAllMirrorsCorrect && bChainValid && HasValidTarget())
	{
		AddSegment(Current, GetTargetPoint(), false);
		OutResult.bReachesTarget = true;
	}
}

FVector ALinkedMirrorLightSource::ComputeDeflectedDirection(const FVector& IdealDirection, const FQuat& RotationError) const
{
	FVector Axis = FVector::UpVector;
	double Angle = 0.0;
	RotationError.ToAxisAndAngle(Axis, Angle);

	// Shortest signed angle, then scaled by the multiplier and capped
	if (Angle > UE_DOUBLE_PI)
	{
		Angle -= UE_DOUBLE_TWO_PI;
	}
	const double MaxAngle = FMath::DegreesToRadians(static_cast<double>(MaxDeflectionDegrees));
	const double Scaled = FMath::Clamp(Angle * DeflectionMultiplier, -MaxAngle, MaxAngle);

	FVector Deflected = FQuat(Axis, Scaled).RotateVector(IdealDirection).GetSafeNormal();

	// If the error axis is parallel to the beam the direction would not change at all. The mirror
	// is still wrong, so bend the beam sideways by the same amount to keep the error visible.
	if (FMath::Abs(Scaled) > KINDA_SMALL_NUMBER && FVector::DotProduct(Deflected, IdealDirection) > 0.9998)
	{
		FVector Sideways = FVector::CrossProduct(IdealDirection, FVector::UpVector);
		if (!Sideways.Normalize())
		{
			Sideways = FVector::RightVector;
		}
		Deflected = FQuat(Sideways, FMath::Abs(Scaled)).RotateVector(IdealDirection).GetSafeNormal();
	}

	return Deflected;
}

// ---------------------------------------------------------------------------------------------
// Rendering and completion
// ---------------------------------------------------------------------------------------------

void ALinkedMirrorLightSource::SetBeamActive(const bool bNewActive)
{
	if (bBeamActive == bNewActive)
	{
		return;
	}
	bBeamActive = bNewActive;
	PushToRenderer();
	UpdateCompletion();
}

void ALinkedMirrorLightSource::SetBeamRenderer(ULightBeamRendererComponent* NewRenderer)
{
	if (NewRenderer == BeamRenderer)
	{
		return;
	}

	if (BeamRenderer)
	{
		BeamRenderer->SetBeamActive(false);
	}
	BeamRenderer = NewRenderer;
	PushToRenderer();
}

void ALinkedMirrorLightSource::PushToRenderer()
{
	if (BeamRenderer)
	{
		BeamRenderer->SetBeamSegments(BeamResult.Segments);
		BeamRenderer->SetBeamActive(bBeamActive);
	}
}

void ALinkedMirrorLightSource::UpdateCompletion()
{
	// Once solved with locked mirrors, the puzzle stays solved
	if (bPuzzleCompleted && bDisableMirrorsOnCompletion)
	{
		return;
	}

	const bool bSolvedNow = bBeamActive && BeamResult.IsSolved();
	if (bSolvedNow == bPuzzleCompleted)
	{
		return;
	}

	bPuzzleCompleted = bSolvedNow;
	if (bPuzzleCompleted)
	{
		if (bDisableMirrorsOnCompletion)
		{
			DisableChainInteraction();
		}
		OnPuzzleCompleted.Broadcast(this);
	}
	else
	{
		OnPuzzleCompletionLost.Broadcast(this);
	}
}

void ALinkedMirrorLightSource::DisableChainInteraction()
{
	for (ALinkedMirror* Mirror : ChainMirrors)
	{
		if (IsValid(Mirror))
		{
			Mirror->SetInteractionEnabled(false);
		}
	}
}
