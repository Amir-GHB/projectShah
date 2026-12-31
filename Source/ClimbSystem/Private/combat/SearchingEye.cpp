// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/SearchingEye.h"

#include "combat/SearchingEyeExposureComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "riding/HorseCharacter.h"
#include "Components/SpotLightComponent.h"
#include "DrawDebugHelpers.h"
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
	VisionVolume->SetUsingAbsoluteScale(true);
	VisionVolume->SetVisibility(false);

	VisionLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("VisionLight"));
	VisionLight->SetupAttachment(EyePivot);
	VisionLight->SetMobility(EComponentMobility::Movable);
	VisionLight->bUseInverseSquaredFalloff = false;
	VisionLight->LightFalloffExponent = 1.0f;

	// The light sits inside the eye, so the eye must not shadow it.
	EyeMesh->SetCastShadow(false);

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
	CurrentPitch = ScanPitchDegrees;
	ApplyAim();

	if (VisionMaterial)
	{
		DynamicVisionMaterial = UMaterialInstanceDynamic::Create(VisionMaterial, this);
		VisionVolume->SetMaterial(0, DynamicVisionMaterial);
	}

	UpdateVisionVisualization();
}

void ASearchingEye::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Preview the sight in the editor so the eye can be aimed while placing it.
	EyePivot->SetRelativeRotation(FRotator(ScanPitchDegrees, 0.0f, 0.0f));
	UpdateVisionVisualization();
}

void ASearchingEye::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdatePlayerDetection(DeltaSeconds);
	UpdateVisionVisualization();
}

void ASearchingEye::UpdateSearchPattern(float DeltaSeconds)
{
	const float Speed = FMath::Max(0.0f, ScanSpeedDegreesPerSecond);
	CurrentPitch = FMath::FInterpConstantTo(CurrentPitch, ScanPitchDegrees, DeltaSeconds, Speed);

	if (EndpointPauseRemaining > 0.0f)
	{
		EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseRemaining - DeltaSeconds);
	}
	else
	{
		// Move toward the endpoint, so the sweep resumes smoothly from wherever focusing left it.
		const float Goal = ScanDirection * FMath::Abs(ScanHalfAngle);
		CurrentScanAngle = FMath::FInterpConstantTo(CurrentScanAngle, Goal, DeltaSeconds, Speed);
		if (FMath::IsNearlyEqual(CurrentScanAngle, Goal, 0.01f))
		{
			ScanDirection *= -1.0f;
			EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
		}
	}

	ApplyAim();
}

void ASearchingEye::TurnToward(const FVector& Target, float DeltaSeconds)
{
	const FRotator Desired = GetActorTransform().InverseTransformVectorNoScale(
		Target - EyePivot->GetComponentLocation()).Rotation();
	const float Step = FocusTurnSpeed * DeltaSeconds;

	const float YawDelta = FMath::FindDeltaAngleDegrees(CurrentScanAngle, static_cast<float>(Desired.Yaw));
	CurrentScanAngle = FMath::UnwindDegrees(CurrentScanAngle + FMath::Clamp(YawDelta, -Step, Step));
	CurrentPitch = FMath::FInterpConstantTo(
		CurrentPitch, static_cast<float>(Desired.Pitch), DeltaSeconds, FocusTurnSpeed);

	ApplyAim();
}

void ASearchingEye::ApplyAim()
{
	EyePivot->SetRelativeRotation(FRotator(CurrentPitch, CurrentScanAngle, 0.0f));
}

float ASearchingEye::GetSafeHalfAngle() const
{
	// 80 degrees is the widest cone a spot light supports.
	return FMath::Clamp(VisionHalfAngleDegrees, 1.0f, 80.0f);
}

bool ASearchingEye::CanSeePlayer(const ACharacter* Player, const ACharacter* PlayerPawn) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Player) || !IsValid(PlayerPawn) || !IsValid(EyePivot))
	{
		return false;
	}

	const FVector Forward = EyePivot->GetForwardVector();
	const FVector EyeLocation = EyePivot->GetComponentLocation();
	const FVector TraceStart = EyeLocation + Forward * TraceStartOffset;
	const float MinimumDot = FMath::Cos(FMath::DegreesToRadians(GetSafeHalfAngle()));

	// Nothing belonging to the player (weapons, horse, rider) counts as cover.
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SearchingEyeVisibility), false, this);
	TArray<AActor*> AttachedActors;
	PlayerPawn->GetAttachedActors(AttachedActors, true, true);
	QueryParams.AddIgnoredActors(AttachedActors);
	QueryParams.AddIgnoredActor(PlayerPawn);
	QueryParams.AddIgnoredActor(Player);

	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;

	// Test the upper body and the centre so a player half inside the sight is still seen.
	for (const float HeightAlpha : { 0.55f, 0.0f })
	{
		const FVector Target = Player->GetActorLocation() + FVector(0.0f, 0.0f, HalfHeight * HeightAlpha);
		const FVector ToTarget = Target - EyeLocation;
		if (ToTarget.SizeSquared() > FMath::Square(VisionRange)
			|| FVector::DotProduct(Forward, ToTarget.GetSafeNormal()) < MinimumDot)
		{
			continue;
		}

		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, TraceStart, Target, ECC_Visibility, QueryParams))
		{
			return true;
		}
	}

	return false;
}

void ASearchingEye::UpdatePlayerDetection(float DeltaSeconds)
{
	// Capturing: keep the sight centred on the player until they are released.
	if (EyeState == ESearchingEyeState::Capturing)
	{
		const USearchingEyeExposureComponent* Captured = CapturedExposure.Get();
		if (Captured && Captured->IsCaughtBy(this))
		{
			TurnToward(Captured->GetOwner()->GetActorLocation(), DeltaSeconds);
			return;
		}

		EyeState = ESearchingEyeState::Recovering;
		RecoveryRemaining = RecoveryWindow;
		DetectionProgress = 0.0f;
		CapturedExposure.Reset();
	}

	// Recovering: the sight stays exactly where it is and ignores the player.
	if (EyeState == ESearchingEyeState::Recovering)
	{
		RecoveryRemaining -= DeltaSeconds;
		if (RecoveryRemaining > 0.0f)
		{
			return;
		}
		EyeState = ESearchingEyeState::Searching;
	}

	ACharacter* PlayerPawn = UGameplayStatics::GetPlayerCharacter(this, 0);

	// While riding, the possessed pawn is the horse; health lives on the rider.
	ACharacter* PlayerCharacter = PlayerPawn;
	if (const AHorseCharacter* Horse = Cast<AHorseCharacter>(PlayerPawn))
	{
		PlayerCharacter = Horse->CurrentRider.Get();
	}

	const UDamageHandlerComponent* Health = IsValid(PlayerCharacter)
		? PlayerCharacter->FindComponentByClass<UDamageHandlerComponent>() : nullptr;

	if ((Health && Health->bIsDead) || !CanSeePlayer(PlayerCharacter, PlayerPawn))
	{
		EyeState = ESearchingEyeState::Searching;
		DetectionProgress = 0.0f;
		UpdateSearchPattern(DeltaSeconds);
		return;
	}

	EyeState = ESearchingEyeState::Focusing;
	TurnToward(PlayerCharacter->GetActorLocation(), DeltaSeconds);

	DetectionProgress = FMath::Min(DetectionTime, DetectionProgress + DeltaSeconds);
	if (DetectionProgress + KINDA_SMALL_NUMBER < DetectionTime)
	{
		return;
	}

	USearchingEyeExposureComponent* Exposure =
		PlayerCharacter->FindComponentByClass<USearchingEyeExposureComponent>();
	if (!IsValid(Exposure))
	{
		// Player classes that are not ACombatCharacterBase get the component on demand.
		Exposure = NewObject<USearchingEyeExposureComponent>(PlayerCharacter);
		Exposure->RegisterComponent();
	}

	if (Exposure->BeginCaughtSequence(this, CaptureDuration, DamagePerTick, DamageInterval))
	{
		EyeState = ESearchingEyeState::Capturing;
		CapturedExposure = Exposure;
		OnPlayerDetected.Broadcast(PlayerCharacter);
	}
	else
	{
		// Another eye has them, or they were just released: build detection up again.
		DetectionProgress = 0.0f;
	}
}

void ASearchingEye::UpdateVisionVisualization()
{
	if (!IsValid(EyePivot) || !IsValid(VisionVolume) || !IsValid(VisionLight))
	{
		return;
	}

	const float SafeRange = FMath::Max(100.0f, VisionRange);
	const float HalfAngle = GetSafeHalfAngle();
	const float HalfAngleRadians = FMath::DegreesToRadians(HalfAngle);
	const float Radius = SafeRange * FMath::Tan(HalfAngleRadians);
	const FVector Forward = EyePivot->GetForwardVector();
	const FVector EyeLocation = EyePivot->GetComponentLocation();

	const float DetectionAlpha = FMath::Clamp(
		DetectionProgress / FMath::Max(0.01f, DetectionTime), 0.0f, 1.0f);
	const FLinearColor Tint = FMath::Lerp(SearchTint, DetectionTint, DetectionAlpha);

	VisionLight->SetRelativeLocation(FVector(TraceStartOffset, 0.0f, 0.0f));
	VisionLight->SetAttenuationRadius(SafeRange);
	VisionLight->SetOuterConeAngle(HalfAngle);
	VisionLight->SetInnerConeAngle(HalfAngle * 0.9f);
	VisionLight->SetIntensity(SightLightIntensity);
	VisionLight->SetLightColor(Tint);

	// The engine cone's tip is along local +Z, so +Z must point back toward the eye.
	VisionVolume->SetWorldLocationAndRotation(
		EyeLocation + Forward * (SafeRange * 0.5f), FRotationMatrix::MakeFromZ(-Forward).Rotator());
	VisionVolume->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, SafeRange / 100.0f));
	VisionVolume->SetVisibility(DynamicVisionMaterial != nullptr);

	if (DynamicVisionMaterial)
	{
		DynamicVisionMaterial->SetVectorParameterValue(TEXT("Tint"), Tint);
		DynamicVisionMaterial->SetScalarParameterValue(TEXT("Opacity"), VisionOpacity);
		DynamicVisionMaterial->SetScalarParameterValue(TEXT("DetectionAlpha"), DetectionAlpha);
	}

	const UWorld* World = GetWorld();
	if (bDrawDebugCone && World && World->IsGameWorld())
	{
		// Slant length, so the outline matches the spherical range used for detection.
		DrawDebugCone(World, EyeLocation, Forward, SafeRange, HalfAngleRadians, HalfAngleRadians,
			24, Tint.ToFColor(true), false, -1.0f, 0, 1.5f);
	}
}

void ASearchingEye::ResetSearchPattern()
{
	CurrentScanAngle = -FMath::Abs(ScanHalfAngle);
	CurrentPitch = ScanPitchDegrees;
	ScanDirection = 1.0f;
	EndpointPauseRemaining = FMath::Max(0.0f, EndpointPauseDuration);
	DetectionProgress = 0.0f;
	RecoveryRemaining = 0.0f;
	EyeState = ESearchingEyeState::Searching;
	CapturedExposure.Reset();
	if (EyePivot)
	{
		ApplyAim();
	}
	UpdateVisionVisualization();
}
