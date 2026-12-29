// Copyright Epic Games, Inc. All Rights Reserved.

#include "interaction/RotatingStoneGate.h"

#include "interaction/InteractionComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	FVector AxisToVector(const EStoneGateAxis Axis)
	{
		switch (Axis)
		{
		case EStoneGateAxis::X: return FVector::ForwardVector;
		case EStoneGateAxis::Y: return FVector::RightVector;
		default:                return FVector::UpVector;
		}
	}
}

ARotatingStoneGate::ARotatingStoneGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only ticks while animating

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	GateAssembly = CreateDefaultSubobject<USceneComponent>(TEXT("GateAssembly"));
	GateAssembly->SetupAttachment(SceneRoot);
	GateAssembly->SetMobility(EComponentMobility::Movable);

	GateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateMesh"));
	GateMesh->SetupAttachment(GateAssembly);
	GateMesh->SetMobility(EComponentMobility::Movable);

	StoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneMesh"));
	StoneMesh->SetupAttachment(GateAssembly);
	StoneMesh->SetMobility(EComponentMobility::Movable);

	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(GateAssembly);
	InteractionRange->SetSphereRadius(InteractionRadius);
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionRange->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionRange->SetGenerateOverlapEvents(true);
	InteractionRange->OnComponentBeginOverlap.AddDynamic(this, &ARotatingStoneGate::OnRangeBeginOverlap);
	InteractionRange->OnComponentEndOverlap.AddDynamic(this, &ARotatingStoneGate::OnRangeEndOverlap);
}

void ARotatingStoneGate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Keep the interaction range centered on the stone, whatever the stone's placement
	InteractionRange->SetSphereRadius(FMath::Max(InteractionRadius, 1.0f));
	InteractionRange->SetRelativeLocation(StoneMesh->GetRelativeLocation());
}

void ARotatingStoneGate::BeginPlay()
{
	Super::BeginPlay();

	CacheInitialTransforms();

	// Register with any interaction component already inside the range at start
	TArray<AActor*> OverlappingActors;
	InteractionRange->GetOverlappingActors(OverlappingActors);
	for (AActor* Actor : OverlappingActors)
	{
		if (UInteractionComponent* Interaction = Actor ? Actor->FindComponentByClass<UInteractionComponent>() : nullptr)
		{
			Interaction->RegisterInteractable(this, InteractionRange);
		}
	}
}

void ARotatingStoneGate::CacheInitialTransforms()
{
	// Mechanism-space values (axis, pivot) are converted into the assembly's local space,
	// which is where the stone's relative transform lives. This supports any initial transform.
	const FTransform AssemblyRelative = GateAssembly->GetRelativeTransform();

	GateClosedLocation = AssemblyRelative.GetLocation();
	GateOpenLocation = GateClosedLocation + AxisToVector(GateMovementAxis) * GateOpenDistance;

	InitialStoneTransform = StoneMesh->GetRelativeTransform();

	switch (PivotMode)
	{
	case EStonePivotMode::StoneBoundsCenter:
		if (const UStaticMesh* Mesh = StoneMesh->GetStaticMesh())
		{
			StonePivotInAssemblySpace = InitialStoneTransform.TransformPosition(Mesh->GetBounds().Origin);
		}
		else
		{
			StonePivotInAssemblySpace = InitialStoneTransform.GetLocation();
		}
		break;
	case EStonePivotMode::Custom:
		StonePivotInAssemblySpace = AssemblyRelative.InverseTransformPosition(RotationPivot);
		break;
	default:
		StonePivotInAssemblySpace = InitialStoneTransform.GetLocation();
		break;
	}

	RotationAxisInAssemblySpace = AssemblyRelative
		.InverseTransformVectorNoScale(AxisToVector(RotationAxis)).GetSafeNormal();
	if (RotationAxisInAssemblySpace.IsNearlyZero())
	{
		RotationAxisInAssemblySpace = FVector::UpVector;
	}

	CurrentStoneAngle = 0.0f;
}

void ARotatingStoneGate::Interaction(AActor* Interactor)
{
	// Ignore (never queue) input unless ready. Completed mechanisms stay disabled.
	if (State != EStoneGateState::ReadyForInteraction || RotationCount >= RequiredRotationCount)
	{
		return;
	}

	BeginStoneRotation();
}

void ARotatingStoneGate::BeginStoneRotation()
{
	RotationStartAngle = CurrentStoneAngle;
	RotationTargetAngle = CurrentStoneAngle + AngleDegreesPerInteraction;
	AnimationElapsed = 0.0f;

	SetState(EStoneGateState::StoneRotating);
	SetActorTickEnabled(true);
}

void ARotatingStoneGate::FinishStoneRotation()
{
	CurrentStoneAngle = RotationTargetAngle;
	ApplyStoneAngle(CurrentStoneAngle);
	++RotationCount;

	if (RotationCount >= RequiredRotationCount)
	{
		SetState(EStoneGateState::PuzzleCompleted);
		DisableInteraction();
		BeginGateOpening();
	}
	else
	{
		SetState(EStoneGateState::ReadyForInteraction);
		SetActorTickEnabled(false);
	}
}

void ARotatingStoneGate::BeginGateOpening()
{
	AnimationElapsed = 0.0f;
	SetState(EStoneGateState::GateOpening);
	SetActorTickEnabled(true);
}

void ARotatingStoneGate::FinishGateOpening()
{
	GateAssembly->SetRelativeLocation(GateOpenLocation);
	SetState(EStoneGateState::GateOpen);
	SetActorTickEnabled(false);
}

void ARotatingStoneGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == EStoneGateState::StoneRotating)
	{
		AnimationElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(AnimationElapsed / FMath::Max(RotationDuration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, RotationEaseExponent);
		ApplyStoneAngle(FMath::Lerp(RotationStartAngle, RotationTargetAngle, Eased));

		if (Alpha >= 1.0f)
		{
			FinishStoneRotation();
		}
	}
	else if (State == EStoneGateState::GateOpening)
	{
		AnimationElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(AnimationElapsed / FMath::Max(GateOpeningDuration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, GateEaseExponent);
		GateAssembly->SetRelativeLocation(FMath::Lerp(GateClosedLocation, GateOpenLocation, Eased));

		if (Alpha >= 1.0f)
		{
			FinishGateOpening();
		}
	}
	else
	{
		SetActorTickEnabled(false);
	}
}

void ARotatingStoneGate::ApplyStoneAngle(const float AngleDegrees)
{
	// Rotate the stone's initial transform around the pivot, independent of the mesh's own origin
	const FQuat Delta(RotationAxisInAssemblySpace, FMath::DegreesToRadians(AngleDegrees));
	const FVector NewLocation = StonePivotInAssemblySpace
		+ Delta.RotateVector(InitialStoneTransform.GetLocation() - StonePivotInAssemblySpace);
	const FQuat NewRotation = Delta * InitialStoneTransform.GetRotation();

	StoneMesh->SetRelativeLocationAndRotation(NewLocation, NewRotation);
}

void ARotatingStoneGate::DisableInteraction()
{
	TArray<AActor*> OverlappingActors;
	InteractionRange->GetOverlappingActors(OverlappingActors);
	for (AActor* Actor : OverlappingActors)
	{
		if (UInteractionComponent* Interaction = Actor ? Actor->FindComponentByClass<UInteractionComponent>() : nullptr)
		{
			Interaction->UnregisterInteractable(this);
		}
	}

	InteractionRange->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ARotatingStoneGate::SetState(const EStoneGateState NewState)
{
	if (State == NewState)
	{
		return;
	}

	const EStoneGateState Previous = State;
	State = NewState;
	OnStateChanged.Broadcast(Previous, NewState);
}

void ARotatingStoneGate::OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (State == EStoneGateState::ReadyForInteraction || State == EStoneGateState::StoneRotating)
	{
		if (UInteractionComponent* Interaction = OtherActor ? OtherActor->FindComponentByClass<UInteractionComponent>() : nullptr)
		{
			Interaction->RegisterInteractable(this, InteractionRange);
		}
	}
}

void ARotatingStoneGate::OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (UInteractionComponent* Interaction = OtherActor ? OtherActor->FindComponentByClass<UInteractionComponent>() : nullptr)
	{
		Interaction->UnregisterInteractable(this);
	}
}