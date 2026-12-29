// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SearchingEye.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ACharacter;
class USearchingEyeExposureComponent;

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<USceneComponent> EyePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye")
	TObjectPtr<UStaticMeshComponent> EyeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Searching Eye|Visualization")
	TObjectPtr<UStaticMeshComponent> VisionVolume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="0.0", ClampMax="180.0"))
	float ScanHalfAngle = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="1.0"))
	float ScanSpeedDegreesPerSecond = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Search", meta=(ClampMin="0.0"))
	float EndpointPauseDuration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Vision", meta=(ClampMin="100.0"))
	float VisionRange = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Searching Eye|Vision", meta=(ClampMin="1.0", ClampMax="89.0"))
	float VisionHalfAngleDegrees = 28.0f;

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

	UPROPERTY(BlueprintAssignable, Category="Searching Eye|Events")
	FOnSearchingEyePlayerDetected OnPlayerDetected;

	UFUNCTION(BlueprintCallable, Category="Searching Eye")
	void ResetSearchPattern();

	UFUNCTION(BlueprintPure, Category="Searching Eye")
	float GetDetectionProgress() const { return DetectionProgress; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicVisionMaterial = nullptr;

	float CurrentScanAngle = 0.0f;
	float ScanDirection = 1.0f;
	float EndpointPauseRemaining = 0.0f;
	float DetectionProgress = 0.0f;
	bool bTriggeredForCurrentExposure = false;

	void UpdateSearchPattern(float DeltaSeconds);
	void UpdateVisionVisualization();
	bool CanSeePlayer(ACharacter* PlayerCharacter) const;
	void UpdatePlayerDetection(float DeltaSeconds);
};
