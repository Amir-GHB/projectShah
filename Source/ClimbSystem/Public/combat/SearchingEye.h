// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SearchingEye.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USpotLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ACharacter;
class USearchingEyeExposureComponent;
class UAnimMontage;

UENUM(BlueprintType)
enum class ESearchingEyeState : uint8
{
	Searching,
	Focusing,
	Capturing,
	Recovering
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSearchingEyePlayerDetected, ACharacter*, Player);

/**
 * A configurable scanning eye. It sweeps through a horizontal arc, detects the local player
 * after a continuous line-of-sight delay, and drives a replaceable cone visualization.
 */
UCLASS()
class CLIMBSYSTEM_API ASearchingEye : public AActor
{
	GENERATED_BODY()

public:
	ASearchingEye();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<USceneComponent> EyePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<UStaticMeshComponent> EyeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye|Visualization")
	TObjectPtr<UStaticMeshComponent> VisionVolume;

	/** Lights up exactly the searched area. Needs no material and casts shadows behind cover. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye|Visualization")
	TObjectPtr<USpotLightComponent> VisionLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="0.0", ClampMax="180.0"))
	float ScanHalfAngle = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="1.0"))
	float ScanSpeedDegreesPerSecond = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="0.0"))
	float EndpointPauseDuration = 0.5f;

	/** Negative values tilt the sight down toward the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="-89.0", ClampMax="89.0"))
	float ScanPitchDegrees = -20.0f;

	/** Moves the light and visibility trace forward so the eye's own mount does not block them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Vision", meta=(ClampMin="0.0"))
	float TraceStartOffset = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Vision", meta=(ClampMin="100.0"))
	float VisionRange = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Vision", meta=(ClampMin="1.0", ClampMax="80.0"))
	float VisionHalfAngleDegrees = 28.0f;

	/** How fast the sight turns to centre on a seen player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="1.0"))
	float FocusTurnSpeed = 180.0f;

	/** After releasing the player, the sight holds still and cannot catch them, so they can hide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="0.0"))
	float RecoveryWindow = 2.0f;

	/** Played on the player while their movement is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Animation")
	TObjectPtr<UAnimMontage> CaughtMontage = nullptr;

	/** Optional version for a player caught on horseback. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Animation")
	TObjectPtr<UAnimMontage> MountedCaughtMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="0.0"))
	float DetectionTime = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="0.0"))
	float CaptureDuration = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="0.0"))
	float DamagePerTick = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Detection", meta=(ClampMin="0.05"))
	float DamageInterval = 0.35f;

	/** Optional translucent material. Expected parameters: Tint (Vector), Opacity (Scalar), DetectionAlpha (Scalar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization")
	TObjectPtr<UMaterialInterface> VisionMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization")
	FLinearColor SearchTint = FLinearColor(0.05f, 0.65f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization")
	FLinearColor DetectionTint = FLinearColor(1.0f, 0.08f, 0.025f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization", meta=(ClampMin="0.0", ClampMax="1.0"))
	float VisionOpacity = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization", meta=(ClampMin="0.0"))
	float SightLightIntensity = 10.0f;

	/** Wireframe outline of the sight. Not drawn in Shipping builds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Visualization")
	bool bDrawDebugCone = true;

	UPROPERTY(BlueprintAssignable, Category="Searching Eye|Events")
	FOnSearchingEyePlayerDetected OnPlayerDetected;

	UFUNCTION(BlueprintCallable, Category="Searching Eye")
	void ResetSearchPattern();

	UFUNCTION(BlueprintPure, Category="Searching Eye")
	float GetDetectionProgress() const { return DetectionProgress; }

	UFUNCTION(BlueprintPure, Category="Searching Eye")
	ESearchingEyeState GetEyeState() const { return EyeState; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicVisionMaterial = nullptr;

	float CurrentScanAngle = 0.0f;
	float ScanDirection = 1.0f;
	float EndpointPauseRemaining = 0.0f;
	float DetectionProgress = 0.0f;
	float CurrentPitch = 0.0f;
	float RecoveryRemaining = 0.0f;
	ESearchingEyeState EyeState = ESearchingEyeState::Searching;
	TWeakObjectPtr<USearchingEyeExposureComponent> CapturedExposure;

	void UpdateSearchPattern(float DeltaSeconds);
	void TurnToward(const FVector& Target, float DeltaSeconds);
	void ApplyAim();
	void UpdateVisionVisualization();
	float GetSafeHalfAngle() const;
	bool CanSeePlayer(const ACharacter* Player, const ACharacter* PlayerPawn) const;
	void UpdatePlayerDetection(float DeltaSeconds);
};
