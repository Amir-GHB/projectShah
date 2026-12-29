// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SideScrollingInteractable.h"
#include "puzzles/mirror/LinkedMirrorTypes.h"
#include "LinkedMirror.generated.h"

class ALinkedMirror;
class UPrimitiveComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLinkedMirrorTransformChangedSignature,
	ALinkedMirror*, Mirror);

/**
 * One mirror of a linked mirror puzzle.
 *
 * The mirror knows its required pose (world space), how it may be moved/rotated and who
 * follows it in the chain (NextMirror). It does not simulate light; the light source reads
 * GetMirrorState() / the reflection points and decides what the beam does.
 *
 * Interaction goes through the project's UInteractionComponent: the mirror registers
 * itself while a character is in range and receives Interaction() from TryInteract().
 *
 * Pose model: the mirror stores a displacement from its initial location (limited to
 * 1 m) and a rotation angle (a multiple of RotationStepDegrees) around one axis.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API ALinkedMirror : public AActor, public ISideScrollingInteractable
{
	GENERATED_BODY()

public:
	/** Hard upper bound of the distance a mirror may be moved from where it started. */
	static constexpr float MaxAllowedDisplacement = 100.0f;

	ALinkedMirror();

	// ~begin ISideScrollingInteractable
	virtual void Interaction(AActor* Interactor) override;
	// ~end ISideScrollingInteractable

	// ---- Programmatic control (also used by Interaction) ----

	/**
	 * Pushes one step along WorldDirection, restricted to the allowed movement axes and the
	 * displacement limit. Returns false if nothing could move (busy, disabled axis, at limit).
	 */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror")
	bool PushMirror(FVector WorldDirection);

	/** Rotates by Steps * RotationStepDegrees around the rotation axis. Returns false if busy. */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror")
	bool RotateMirror(int32 Steps);

	/** Enables or disables player interaction (range registration included). */
	UFUNCTION(BlueprintCallable, Category="Linked Mirror")
	void SetInteractionEnabled(bool bEnabled);

	// ---- Queries ----

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	bool IsInteractionEnabled() const { return bInteractionEnabled; }

	/** True while a push or rotation is animating. */
	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	bool IsMoving() const { return bMotionActive; }

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	ALinkedMirror* GetNextMirror() const { return NextMirror; }

	/** Validates the current pose against the required pose and tolerances. */
	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	FLinkedMirrorState GetMirrorState() const;

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	bool IsCorrect() const { return GetMirrorState().IsCorrect(); }

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	FTransform GetRequiredTransform() const;

	/** Where the beam hits the mirror right now (ReflectionPointOffset on the current transform). */
	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	FVector GetCurrentReflectionPoint() const;

	/** Where the beam must hit the mirror when it is in its required pose: the "required incoming position". */
	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	FVector GetRequiredReflectionPoint() const;

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	float GetDisplacementFromInitial() const;

	UFUNCTION(BlueprintPure, Category="Linked Mirror")
	FVector GetHandleWorldLocation(int32 HandleIndex) const;

	/** World-space rotation that takes the required rotation to the current one (identity when correct). */
	FQuat GetRotationErrorQuat() const;

	/** Editor helper: stores the mirror's current transform as its required pose. */
	UFUNCTION(CallInEditor, Category="Linked Mirror|Required Pose")
	void CaptureRequiredPoseFromCurrent();

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> MirrorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USphereComponent> InteractionRange;

	// ---- Chain ----

	/** Next mirror the beam travels to. Leave empty on the last mirror (the beam then goes to the target). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Linked Mirror|Chain")
	TObjectPtr<ALinkedMirror> NextMirror;

	// ---- Required pose ----

	/** Required world location. Tip: place the mirror correctly, press "Capture Required Pose From Current", then move it to its start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Required Pose", meta=(Units="cm"))
	FVector RequiredLocation = FVector::ZeroVector;

	/** Required world rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Required Pose")
	FRotator RequiredRotation = FRotator::ZeroRotator;

	/** Max distance from RequiredLocation that still counts as correct. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Required Pose", meta=(ClampMin="0.0", Units="cm"))
	float LocationTolerance = 15.0f;

	/** Max angle from RequiredRotation that still counts as correct. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Required Pose", meta=(ClampMin="0.0", ClampMax="180.0", Units="deg"))
	float RotationTolerance = 3.0f;

	/** Where on the mirror the beam hits, in the mirror's local space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Required Pose", meta=(MakeEditWidget="true"))
	FVector ReflectionPointOffset = FVector::ZeroVector;

	// ---- Interaction ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Interaction")
	ELinkedMirrorInteractionMode InteractionMode = ELinkedMirrorInteractionMode::PushOrRotate;

	/** Radius around the mirror in which a character can interact with it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Interaction", meta=(ClampMin="1.0", Units="cm"))
	float InteractionRadius = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Interaction")
	bool bInteractionEnabled = true;

	/** Spots that rotate the mirror. Used by PushOrRotate and RotateOnly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Interaction")
	TArray<FLinkedMirrorRotationHandle> RotationHandles;

	// ---- Push ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Push")
	FLinkedMirrorMovementAxes MovementAxes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Push")
	ELinkedMirrorAxisSpace MovementAxisSpace = ELinkedMirrorAxisSpace::World;

	/** Distance moved per push. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Push", meta=(ClampMin="1.0", Units="cm"))
	float PushStepDistance = 25.0f;

	/** Largest allowed distance from the initial location. Never exceeds 100 cm (1 m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Push", meta=(ClampMin="0.0", ClampMax="100.0", Units="cm"))
	float MaxDisplacement = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Push", meta=(ClampMin="0.01", Units="s"))
	float PushDuration = 0.25f;

	// ---- Rotation ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Rotation")
	ELinkedMirrorAxis RotationAxis = ELinkedMirrorAxis::Z;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Rotation")
	ELinkedMirrorAxisSpace RotationAxisSpace = ELinkedMirrorAxisSpace::World;

	/** Angle added per rotation step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Rotation", meta=(ClampMin="0.1", ClampMax="180.0", Units="deg"))
	float RotationStepDegrees = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Rotation", meta=(ClampMin="0.01", Units="s"))
	float RotationDuration = 0.25f;

	/** 1 = linear, 2 = smooth ease in/out, higher = stronger easing. Applies to push and rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Linked Mirror|Rotation", AdvancedDisplay, meta=(ClampMin="1.0", ClampMax="8.0"))
	float EaseExponent = 2.0f;

	// ---- Events ----

	/** Fires whenever the mirror's transform changes (every frame while animating). The light source listens to this. */
	UPROPERTY(BlueprintAssignable, Category="Linked Mirror|Events")
	FOnLinkedMirrorTransformChangedSignature OnMirrorTransformChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void HandleRootTransformUpdated(USceneComponent* UpdatedComponent, EUpdateTransformFlags UpdateTransformFlags,
		ETeleportType Teleport);

	void CachePose();
	void ApplyInteractionState();
	void RegisterOverlappingInteractors();
	void UnregisterOverlappingInteractors();

	bool PushAwayFrom(const FVector& FromWorldLocation);
	int32 FindHandleForInteractor(const FVector& InteractorLocation, bool bRequireWithinRadius) const;

	FVector ToWorldAxis(const FVector& LocalAxis, ELinkedMirrorAxisSpace Space) const;
	FVector GetWorldRotationAxis() const;
	float GetEffectiveMaxDisplacement() const;

	void BeginMotion(const FVector& TargetOffset, float TargetAngle, float Duration);
	void FinishMotion();
	void ApplyPose(const FVector& Offset, float AngleDegrees);

	// Pose at BeginPlay; push offset and rotation are relative to it
	FVector InitialLocation = FVector::ZeroVector;
	FQuat InitialRotation = FQuat::Identity;
	bool bPoseCached = false;

	// Last applied rotation (degrees around the rotation axis, relative to the initial rotation)
	float CurrentAngle = 0.0f;

	// Motion animation
	bool bMotionActive = false;
	float MotionElapsed = 0.0f;
	float MotionDuration = 0.25f;
	FVector MotionStartOffset = FVector::ZeroVector;
	FVector MotionTargetOffset = FVector::ZeroVector;
	float MotionStartAngle = 0.0f;
	float MotionTargetAngle = 0.0f;

	FDelegateHandle TransformUpdatedHandle;
};
