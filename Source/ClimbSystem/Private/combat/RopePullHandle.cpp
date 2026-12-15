// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/RopePullHandle.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"

ARopePullHandle::ARopePullHandle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	BaseMesh->SetCollisionProfileName(TEXT("BlockAll"));

	HandleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandleMesh"));
	HandleMesh->SetupAttachment(Root);
	HandleMesh->SetCollisionProfileName(TEXT("BlockAll"));

	RopeAttachPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RopeAttachPoint"));
	RopeAttachPoint->SetupAttachment(HandleMesh);

	// Query-only, blocks Visibility so the aim trace and the rope's sweeps find it,
	// but never pushes the player or enemies around.
	RopeTargetSphere = CreateDefaultSubobject<USphereComponent>(TEXT("RopeTargetSphere"));
	RopeTargetSphere->SetupAttachment(RopeAttachPoint);
	RopeTargetSphere->SetSphereRadius(RopeTargetRadius);
	RopeTargetSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RopeTargetSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	RopeTargetSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RopeTargetSphere->SetGenerateOverlapEvents(false);
}

void ARopePullHandle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (RopeTargetSphere)
	{
		RopeTargetSphere->SetSphereRadius(FMath::Max(5.0f, RopeTargetRadius));
	}
}

void ARopePullHandle::BeginPlay()
{
	Super::BeginPlay();

	// The pose the mesh has in the level is the closed pose.
	ClosedRelativeRotation = HandleMesh ? HandleMesh->GetRelativeRotation().Quaternion() : FQuat::Identity;

	if (bStartOpen)
	{
		State = ERopeHandleState::Open;
		CurrentAlpha = 1.0f;
		ApplyOpenAlpha(1.0f);
	}
}

bool ARopePullHandle::BeginRopePull(AActor* PullInstigator)
{
	if (!CanBeRoped() || !IsValid(HandleMesh))
	{
		return false;
	}

	State = ERopeHandleState::Pulling;
	Elapsed = 0.0f;
	CurrentAlpha = 0.0f;
	SetActorTickEnabled(true);

	OnRopePullStarted(PullInstigator);
	OnPullStarted.Broadcast(this);
	return true;
}

FVector ARopePullHandle::GetRopeAttachLocation() const
{
	if (RopeAttachPoint)
	{
		return RopeAttachPoint->GetComponentLocation();
	}
	return HandleMesh ? HandleMesh->GetComponentLocation() : GetActorLocation();
}

float ARopePullHandle::EvaluateEase(float LinearAlpha) const
{
	const float Clamped = FMath::Clamp(LinearAlpha, 0.0f, 1.0f);
	if (OpenCurve)
	{
		return FMath::Clamp(OpenCurve->GetFloatValue(Clamped), 0.0f, 1.0f);
	}
	return FMath::InterpEaseInOut(0.0f, 1.0f, Clamped, FMath::Max(1.0f, RotationEaseExponent));
}

void ARopePullHandle::ApplyOpenAlpha(float Alpha)
{
	if (!IsValid(HandleMesh))
	{
		return;
	}

	FVector Axis = RotationAxis.GetSafeNormal();
	if (Axis.IsNearlyZero())
	{
		Axis = FVector::RightVector;
	}

	// Rotating the closed pose about its own local axis keeps the rotation
	// correct whatever orientation the mesh was placed in.
	const FQuat Delta(Axis, FMath::DegreesToRadians(OpenAngle * Alpha));
	HandleMesh->SetRelativeRotation(ClosedRelativeRotation * Delta);
}

void ARopePullHandle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State != ERopeHandleState::Pulling)
	{
		SetActorTickEnabled(false);
		return;
	}

	Elapsed += DeltaSeconds;
	const float Linear = Elapsed / GetPullDuration();
	CurrentAlpha = EvaluateEase(Linear);
	ApplyOpenAlpha(CurrentAlpha);

	if (Linear >= 1.0f)
	{
		// Land exactly on the target angle, then lock for good.
		CurrentAlpha = 1.0f;
		ApplyOpenAlpha(1.0f);
		State = ERopeHandleState::Open;
		SetActorTickEnabled(false);

		OnHandleOpened();
		OnOpened.Broadcast(this);
	}
}
