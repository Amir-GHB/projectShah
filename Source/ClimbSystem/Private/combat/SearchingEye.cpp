// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/SearchingEye.h"

#include "combat/SearchingEyeExposureComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASearchingEye::ASearchingEye()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EyePivot = CreateDefaultSubobject<USceneComponent>(TEXT("EyePivot"));
	EyePivot->SetupAttachment(SceneRoot);

	EyeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EyeMesh"));
	EyeMesh->SetupAttachment(EyePivot);
	EyeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	VisionVolume = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisionVolume"));
	VisionVolume->SetupAttachment(EyePivot);
	VisionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisionVolume->SetCastShadow(false);
	VisionVolume->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	VisionVolume->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		EyeMesh->SetStaticMesh(SphereMesh.Object);
		EyeMesh->SetRelativeScale3D(FVector(0.45f));
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(
		TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (ConeMesh.Succeeded())
	{
		VisionVolume->SetStaticMesh(ConeMesh.Object);
	}
}

void ASearchingEye::BeginPlay()
{
	Super::BeginPlay();

	CurrentScanAngle = -FMath::Abs(ScanHalfAngle);
	ScanDirection = 1.0f;
	EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
	EyePivot->SetRelativeRotation(FRotator(0.0f, CurrentScanAngle, 0.0f));

	if (VisionMaterial && VisionVolume)
	{
		DynamicVisionMaterial = UMaterialInstanceDynamic::Create(VisionMaterial, this);
		if (DynamicVisionMaterial)
		{
			VisionVolume->SetMaterial(0, DynamicVisionMaterial);
			VisionVolume->SetVisibility(true);
		}
	}

	UpdateVisionVisualization();
}

void ASearchingEye::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSearchPattern(DeltaSeconds);
	UpdatePlayerDetection(DeltaSeconds);
	UpdateVisionVisualization();
}

void ASearchingEye::UpdateSearchPattern(float DeltaSeconds)
{
	if (EndpointPauseRemaining > 0.0f)
	{
		EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseRemaining - DeltaSeconds);
		return;
	}

	const float Limit = FMath::Abs(ScanHalfAngle);
	CurrentScanAngle += ScanDirection * FMath::Max(0.0f, ScanSpeedDegreesPerSecond) * DeltaSeconds;

	if (CurrentScanAngle >= Limit)
	{
		CurrentScanAngle = Limit;
		ScanDirection = -1.0f;
		EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
	}
	else if (CurrentScanAngle <= -Limit)
	{
		CurrentScanAngle = -Limit;
		ScanDirection = 1.0f;
		EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
	}

	EyePivot->SetRelativeRotation(FRotator(0.0f, CurrentScanAngle, 0.0f));
}

bool ASearchingEye::CanSeePlayer(ACharacter* PlayerCharacter) const
{
	if (!IsValid(PlayerCharacter) || !IsValid(EyePivot))
	{
		return false;
	}

	FVector TargetLocation = PlayerCharacter->GetActorLocation();
	if (const UCapsuleComponent* Capsule = PlayerCharacter->GetCapsuleComponent())
	{
		TargetLocation.Z += Capsule->GetScaledCapsuleHalfHeight() * 0.55f;
	}

	const FVector EyeLocation = EyePivot->GetComponentLocation();
	const FVector ToTarget = TargetLocation - EyeLocation;
	const float DistanceSquared = ToTarget.SizeSquared();
	if (DistanceSquared > FMath::Square(FMath::Max(0.0f, VisionRange))
		|| DistanceSquared <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const FVector DirectionToTarget = ToTarget.GetSafeNormal();
	const float MinimumDot = FMath::Cos(FMath::DegreesToRadians(
		FMath::Clamp(VisionHalfAngleDegrees, 1.0f, 89.0f)));
	if (FVector::DotProduct(EyePivot->GetForwardVector(), DirectionToTarget) < MinimumDot)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SearchingEyeVisibility), true, this);
	QueryParams.AddIgnoredActor(this);

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit, EyeLocation, TargetLocation, ECC_Visibility, QueryParams);

	// A clear trace or a trace that reaches the player means the player is visible.
	return !bHit || Hit.GetActor() == PlayerCharacter;
}

void ASearchingEye::UpdatePlayerDetection(float DeltaSeconds)
{
	ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!IsValid(PlayerCharacter) || !CanSeePlayer(PlayerCharacter))
	{
		DetectionProgress = 0.0f;
		bTriggeredForCurrentExposure = false;
		return;
	}

	if (bTriggeredForCurrentExposure)
	{
		return;
	}

	DetectionProgress = FMath::Min(
		FMath::Max(0.0f, DetectionTime),
		DetectionProgress + DeltaSeconds);

	if (DetectionProgress + KINDA_SMALL_NUMBER < FMath::Max(0.0f, DetectionTime))
	{
		return;
	}

	USearchingEyeExposureComponent* Exposure =
		PlayerCharacter->FindComponentByClass<USearchingEyeExposureComponent>();
	if (!IsValid(Exposure))
	{
		return;
	}

	bTriggeredForCurrentExposure = true;
	if (Exposure->BeginCaughtSequence(this, CaptureDuration, DamagePerTick, DamageInterval))
	{
		OnPlayerDetected.Broadcast(PlayerCharacter);
	}
}

void ASearchingEye::UpdateVisionVisualization()
{
	if (!IsValid(VisionVolume))
	{
		return;
	}

	const float SafeRange = FMath::Max(100.0f, VisionRange);
	const float Radius = SafeRange * FMath::Tan(FMath::DegreesToRadians(
		FMath::Clamp(VisionHalfAngleDegrees, 1.0f, 89.0f)));

	// The engine cone points along local +Z. Rotate it so its tip sits at the eye
	// and its broad end reaches the configured vision range along local +X.
	VisionVolume->SetRelativeLocation(FVector(SafeRange * 0.5f, 0.0f, 0.0f));
	VisionVolume->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	VisionVolume->SetRelativeScale3D(FVector(
		Radius / 50.0f, Radius / 50.0f, SafeRange / 100.0f));

	if (DynamicVisionMaterial)
	{
		const float DetectionAlpha = FMath::Clamp(
			DetectionProgress / FMath::Max(0.01f, DetectionTime), 0.0f, 1.0f);
		const FLinearColor Tint = FMath::Lerp(SearchTint, DetectionTint, DetectionAlpha);
		DynamicVisionMaterial->SetVectorParameterValue(TEXT("Tint"), Tint);
		DynamicVisionMaterial->SetScalarParameterValue(TEXT("Opacity"), VisionOpacity);
		DynamicVisionMaterial->SetScalarParameterValue(TEXT("DetectionAlpha"), DetectionAlpha);
	}
}

void ASearchingEye::ResetSearchPattern()
{
	CurrentScanAngle = -FMath::Abs(ScanHalfAngle);
	ScanDirection = 1.0f;
	EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
	DetectionProgress = 0.0f;
	bTriggeredForCurrentExposure = false;
	if (EyePivot)
	{
		EyePivot->SetRelativeRotation(FRotator(0.0f, CurrentScanAngle, 0.0f));
	}
	UpdateVisionVisualization();
}
