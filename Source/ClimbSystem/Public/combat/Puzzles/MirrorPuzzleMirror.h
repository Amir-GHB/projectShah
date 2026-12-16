#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MirrorPuzzleMirror.generated.h"

class AActor;
class AMirrorPuzzleLightSource;
class UArrowComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * A configurable mirror in a linked, authored light puzzle.
 *
 * RequiredLocation and RequiredRotation are expressed in the owning puzzle
 * root's local space. Attach the mirror actor to the puzzle root (or to an
 * actor attached beneath it) so moving the puzzle preserves its layout.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API AMirrorPuzzleMirror : public AActor
{
	GENERATED_BODY()

public:
	AMirrorPuzzleMirror();

	/** Move along the configured puzzle-space translation axes. Distance is in cm. */
	UFUNCTION(BlueprintCallable, Category = "Mirror Puzzle|Movement")
	void MoveMirror(FVector LocalInput, float DistanceCm);

	/** Rotate by an integer number of configured discrete steps. */
	UFUNCTION(BlueprintCallable, Category = "Mirror Puzzle|Rotation")
	void RotateMirrorSteps(int32 StepCount = 1);

	/** Restore the transform captured when this mirror joined its puzzle. */
	UFUNCTION(BlueprintCallable, Category = "Mirror Puzzle|Movement")
	void ResetMirrorTransform();

	/** Call after external SetActorLocation/SetActorRotation operations. */
	UFUNCTION(BlueprintCallable, Category = "Mirror Puzzle")
	void NotifyPuzzleOfTransformChange();

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	bool IsAtRequiredLocation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	bool IsAtRequiredRotation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FVector GetRequiredWorldLocation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FRotator GetRequiredWorldRotation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FVector GetIncomingBeamWorldLocation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FVector GetOutgoingBeamWorldLocation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FVector GetIncorrectOutgoingWorldDirection() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FVector GetPuzzleSpaceLocation() const;

	UFUNCTION(BlueprintPure, Category = "Mirror Puzzle")
	FRotator GetPuzzleSpaceRotation() const;

	/** Assigned by the light-source controller during puzzle initialization. */
	void SetPuzzleContext(AMirrorPuzzleLightSource* InPuzzle, USceneComponent* InPuzzleRoot);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle")
	TObjectPtr<UStaticMeshComponent> MirrorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle|Beam Points")
	TObjectPtr<UArrowComponent> IncomingBeamPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror Puzzle|Beam Points")
	TObjectPtr<UArrowComponent> OutgoingBeamPoint;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Mirror Puzzle|Sequence")
	TObjectPtr<AMirrorPuzzleMirror> NextMirror = nullptr;

	/** Correct transform relative to the puzzle root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Required Transform")
	FVector RequiredLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Required Transform")
	FRotator RequiredRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Validation", meta = (ClampMin = "0.0"))
	float LocationTolerance = 5.0f;

	/** Maximum angular error, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Validation", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float RotationTolerance = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Movement", meta = (ClampMin = "0.0"))
	float MaxTranslationDistance = 100.0f;

	/** Per-axis movement mask in puzzle-root local space. Values are normally 0 or 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Movement")
	FVector TranslationAxes = FVector(1.0f, 1.0f, 1.0f);

	/** Local axis used for each discrete rotation step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Rotation")
	FVector RotationAxis = FVector(0.0f, 0.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Rotation", meta = (ClampMin = "1.0"))
	float RotationStepDegrees = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Rotation", meta = (ClampMin = "1"))
	int32 RotationStepCount = 12;

	/** Direction used to draw a wrong reflection, in this mirror actor's local space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror Puzzle|Beam Points")
	FVector IncorrectOutgoingDirectionLocal = FVector::ForwardVector;

private:
	friend class AMirrorPuzzleLightSource;

	void CaptureInitialPuzzleTransform();
	FTransform GetPuzzleRootTransform() const;

	UPROPERTY(Transient)
	TObjectPtr<AMirrorPuzzleLightSource> OwningPuzzle = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> PuzzleRoot = nullptr;

	FTransform InitialPuzzleSpaceTransform = FTransform::Identity;
	bool bHasInitialPuzzleTransform = false;
	int32 CurrentRotationStep = 0;
};
