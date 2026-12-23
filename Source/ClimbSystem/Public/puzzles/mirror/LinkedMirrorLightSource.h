// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "puzzles/mirror/LinkedMirrorTypes.h"
#include "LinkedMirrorLightSource.generated.h"

class ALinkedMirror;
class ALinkedMirrorLightSource;
class ULightBeamRendererComponent;
class USceneComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLinkedMirrorPuzzleCompletedSignature,
	ALinkedMirrorLightSource*, Puzzle);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLinkedMirrorPuzzleCompletionLostSignature,
	ALinkedMirrorLightSource*, Puzzle);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLinkedMirrorBeamPathUpdatedSignature,
	const FLinkedMirrorBeamResult&, Result);

/**
 * Light source and controller of a linked mirror puzzle.
 *
 * The beam is NOT simulated. It is built from the mirrors' predefined poses:
 *  - The first beam always aims at FirstMirror's required reflection point, whatever the
 *    source's own rotation or the mirror's current transform.
 *  - Mirror in the right place and rotation: the beam continues to the next mirror's required
 *    reflection point (or to the target after the last mirror).
 *  - Mirror in the wrong place: the beam goes through the mirror's correct position and fades out.
 *  - Mirror in the right place but wrongly rotated: the beam is deflected by the rotation error
 *    and fades out.
 * The chain is followed through NextMirror links with loop and length protection.
 * The puzzle is solved when every mirror is correct and settled and the beam reaches the target.
 *
 * Rendering goes through ULightBeamRendererComponent, so the temporary spline beam can be
 * swapped for a final Niagara/lighting solution without touching this logic.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API ALinkedMirrorLightSource : public AActor
{
	GENERATED_BODY()

public:
	ALinkedMirrorLightSource();

	/** Rebuilds the beam path now and updates the renderer and completion state. */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror Puzzle")
	void ReevaluateBeamPath();

	/** Re-reads FirstMirror/NextMirror links. Call after changing the chain at runtime. */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror Puzzle")
	void RebuildMirrorChain();

	UFUNCTION(BlueprintCallable, Category="Linked Mirror Puzzle")
	void SetBeamActive(bool bNewActive);

	/** Swaps the beam visualization (e.g. for a Niagara renderer). The previous one is switched off. */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror Puzzle")
	void SetBeamRenderer(ULightBeamRendererComponent* NewRenderer);

	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	bool IsPuzzleCompleted() const { return bPuzzleCompleted; }

	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	bool IsBeamActive() const { return bBeamActive; }

	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	FLinkedMirrorBeamResult GetBeamResult() const { return BeamResult; }

	/** The validated mirror sequence, starting at FirstMirror. */
	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	TArray<ALinkedMirror*> GetMirrorChain() const;

	/** World point the final beam aims at. */
	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	FVector GetTargetPoint() const;

	UFUNCTION(BlueprintPure, Category="Linked Mirror Puzzle")
	bool HasValidTarget() const { return IsValid(TargetActor); }

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> SourceMesh;

	/** Where the beam starts. Its rotation is irrelevant; only its location is used. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> BeamOrigin;

	/** Beam visualization. Defaults to the spline beam; replaceable via SetBeamRenderer(). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<ULightBeamRendererComponent> BeamRenderer;

	// ---- Puzzle setup ----

	/** Start of the mirror sequence. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup")
	TObjectPtr<ALinkedMirror> FirstMirror;

	/** What the final beam must reach. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup")
	TObjectPtr<AActor> TargetActor;

	/** Aim point relative to TargetActor's transform. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup", meta=(Units="cm"))
	FVector TargetOffset = FVector::ZeroVector;

	/** Safety cap on the number of mirrors followed through NextMirror. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup", AdvancedDisplay, meta=(ClampMin="1", ClampMax="256"))
	int32 MaxChainLength = 32;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup")
	bool bBeamActive = true;

	/** Lock every mirror in the chain once the puzzle is solved. The solved state then stays permanent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Setup")
	bool bDisableMirrorsOnCompletion = true;

	// ---- Incorrect beam ----

	/** Length of the fading beam shown for a misplaced or misrotated mirror. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Incorrect Beam", meta=(ClampMin="10.0", Units="cm"))
	float IncorrectBeamLength = 400.0f;

	/** How strongly a rotation error bends the beam. A real flat mirror doubles the error, so 2 feels natural. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Incorrect Beam", meta=(ClampMin="0.0", ClampMax="8.0"))
	float DeflectionMultiplier = 2.0f;

	/** Upper limit for the deflection angle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror Puzzle|Incorrect Beam", meta=(ClampMin="1.0", ClampMax="170.0", Units="deg"))
	float MaxDeflectionDegrees = 120.0f;

	// ---- Events ----

	/** Fires once when the puzzle is solved. */
	UPROPERTY(BlueprintAssignable, Category="Linked Mirror Puzzle|Events")
	FOnLinkedMirrorPuzzleCompletedSignature OnPuzzleCompleted;

	/** Fires if a solved puzzle is broken again (only possible when bDisableMirrorsOnCompletion is false). */
	UPROPERTY(BlueprintAssignable, Category="Linked Mirror Puzzle|Events")
	FOnLinkedMirrorPuzzleCompletionLostSignature OnPuzzleCompletionLost;

	/** Fires after every beam re-evaluation. */
	UPROPERTY(BlueprintAssignable, Category="Linked Mirror Puzzle|Events")
	FOnLinkedMirrorBeamPathUpdatedSignature OnBeamPathUpdated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void HandleMirrorTransformChanged(ALinkedMirror* Mirror);

	/** Walks FirstMirror -> NextMirror -> ... without ever visiting a mirror twice. */
	bool ResolveChain(TArray<ALinkedMirror*>& OutChain, FString& OutProblem) const;
	void BindToChain();
	void UnbindFromChain();

	void BuildBeamPath(FLinkedMirrorBeamResult& OutResult) const;
	FVector ComputeDeflectedDirection(const FVector& IdealDirection, const FQuat& RotationError) const;
	void UpdateCompletion();
	void DisableChainInteraction();
	void PushToRenderer();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ALinkedMirror>> ChainMirrors;

	FLinkedMirrorBeamResult BeamResult;
	FString LastChainProblem;
	bool bChainValid = false;
	bool bPathDirty = false;
	bool bPuzzleCompleted = false;
};
