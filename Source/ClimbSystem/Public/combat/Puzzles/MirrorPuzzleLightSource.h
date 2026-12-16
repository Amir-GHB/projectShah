#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MirrorPuzzleLightSource.generated.h"

class AMirrorPuzzleMirror;
class AMirrorPuzzleLightSource;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMirrorPuzzleCompleted, AMirrorPuzzleLightSource*, Puzzle);

/**
 * Owns validation and beam presentation for an authored linked-mirror puzzle.
 * The chain is followed through each mirror's NextMirror reference. No light
 * physics, collision queries, or runtime mirror discovery are performed.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API AMirrorPuzzleLightSource : public AActor
{
	GENERATED_BODY()

public:
	AMirrorPuzzleLightSource();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Mirror Puzzle")
	void ReevaluatePuzzle();

	/** Called by a mirror after one of its supported transform operations. */
	void NotifyMirrorTransformChanged(AMirrorPuzzleMirror* ChangedMirror);

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	bool IsPuzzleComplete() const { return bPuzzleComplete; }

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	int32 GetLastValidatedMirrorCount() const { return LastValidatedMirrorCount; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle")
	TObjectPtr<USceneComponent> PuzzleRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle")
	TObjectPtr<USceneComponent> LightSourcePoint;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Mirror Puzzle|Sequence")
	TObjectPtr<AMirrorPuzzleMirror> FirstMirror = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Mirror Puzzle|Target")
	TObjectPtr<AActor> FinalTarget = nullptr;

	/** Used when FinalTarget is not assigned. Expressed in PuzzleRoot local space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Target")
	FVector FinalTargetLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Target")
	bool bUseFinalTargetActor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization")
	TObjectPtr<UStaticMesh> BeamMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization")
	TObjectPtr<UMaterialInterface> BeamMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization")
	FName BeamOpacityParameter = TEXT("Opacity");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization")
	FName BeamColorParameter = TEXT("BeamColor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization")
	FLinearColor BeamColor = FLinearColor(1.0f, 0.82f, 0.35f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization", meta = (ClampMin = "0.1"))
	float BeamThickness = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization", meta = (ClampMin = "0.0"))
	float BeamActivationSpeed = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization", meta = (ClampMin = "1.0"))
	float WrongRotationPreviewDistance = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Visualization", meta = (ClampMin = "2", ClampMax = "32"))
	int32 FadeSegmentCount = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle")
	bool bEvaluateOnBeginPlay = true;

	UPROPERTY(BlueprintAssignable, Category = "Mirror Puzzle|Events")
	FMirrorPuzzleCompleted OnPuzzleCompleted;

private:
	struct FBeamSegmentState
	{
		TObjectPtr<UStaticMeshComponent> Component = nullptr;
		TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial = nullptr;
		float CurrentOpacity = 0.0f;
		float TargetOpacity = 0.0f;
	};

	void InitializeMirrorChain();
	bool GetFinalTargetWorldLocation(FVector& OutLocation) const;
	void AddBeamPath(const FVector& Start, const FVector& End, float StartOpacity, float EndOpacity, int32 Subdivisions);
	void SetBeamSegment(int32 Index, const FVector& Start, const FVector& End, float TargetOpacity);
	FBeamSegmentState& GetOrCreateBeamSegment(int32 Index);
	void FadeUnusedBeamSegments();
	void UpdateBeamOpacity(float DeltaSeconds);

	TArray<FBeamSegmentState> BeamSegments;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AMirrorPuzzleMirror>> InitializedMirrors;

	bool bPuzzleComplete = false;
	int32 LastValidatedMirrorCount = 0;
	int32 BeamWriteIndex = 0;
};
