// Fill out your copyright notice in the Description page of Project Settings.

// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SideScrollingInteractable.h"
#include "RotatingStoneGate.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USphereComponent;
class UPrimitiveComponent;

/** Axis in the mechanism's local space. */
UENUM(BlueprintType)
enum class EStoneGateAxis : uint8
{
	X,
	Y,
	Z
};

UENUM(BlueprintType)
enum class EStoneGateState : uint8
{
	ReadyForInteraction,
	StoneRotating,
	PuzzleCompleted,
	GateOpening,
	GateOpen
};

UENUM(BlueprintType)
enum class EStonePivotMode : uint8
{
	/** Rotate around the stone mesh's own origin. */
	StoneOrigin,
	/** Rotate around the center of the stone mesh's bounds. */
	StoneBoundsCenter,
	/** Rotate around RotationPivot (mechanism local space). */
	Custom
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStoneGateStateChangedSignature,
	EStoneGateState, PreviousState, EStoneGateState, NewState);

/**
 * A rotating stone mounted on a sliding gate, as a single reusable mechanism.
 * The player rotates the stone one step per interaction. After RequiredRotationCount
 * steps the gate slides open once. Everything is configured per instance.
 *
 * Hierarchy: SceneRoot -> GateAssembly (slides) -> { GateMesh, StoneMesh, InteractionRange }
 * Axes, pivot and gate direction are in SceneRoot (actor) local space.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API ARotatingStoneGate : public AActor, public ISideScrollingInteractable
{
	GENERATED_BODY()

public:
	ARotatingStoneGate();

	// ~begin ISideScrollingInteractable
	virtual void Interaction(AActor* Interactor) override;
	// ~end ISideScrollingInteractable

	UFUNCTION(BlueprintPure, Category="Stone Gate")
	EStoneGateState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="Stone Gate")
	int32 GetRotationCount() const { return RotationCount; }

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Moves as a unit when the gate opens. Carries the gate, the stone and the interaction range. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> GateAssembly;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> GateMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> StoneMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USphereComponent> InteractionRange;

	// ---- Interaction ----

	/** Radius around the stone in which the player can interact. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Interaction", meta=(ClampMin="1.0", Units="cm"))
	float InteractionRadius = 200.0f;

	// ---- Stone rotation ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone")
	EStoneGateAxis RotationAxis = EStoneGateAxis::Z;

	/** Degrees added to the stone's rotation per interaction (negative reverses direction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone", meta=(Units="deg"))
	float AngleDegreesPerInteraction = 45.0f;

	/** Number of interactions needed to complete the mechanism. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone", meta=(ClampMin="1"))
	int32 RequiredRotationCount = 4;

	/** Time each rotation takes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone", meta=(ClampMin="0.01", Units="s"))
	float RotationDuration = 0.6f;

	/** 1 = linear, 2 = smooth ease in/out, higher = stronger easing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone", meta=(ClampMin="1.0", ClampMax="8.0"))
	float RotationEaseExponent = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone")
	EStonePivotMode PivotMode = EStonePivotMode::StoneBoundsCenter;

	/** Pivot in the mechanism's local space. Used when PivotMode is Custom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Stone",
		meta=(MakeEditWidget="true", EditCondition="PivotMode == EStonePivotMode::Custom"))
	FVector RotationPivot = FVector::ZeroVector;

	// ---- Gate movement ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Gate")
	EStoneGateAxis GateMovementAxis = EStoneGateAxis::Y;

	/** Distance the gate slides along GateMovementAxis (negative slides the opposite way). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Gate", meta=(Units="cm"))
	float GateOpenDistance = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Gate", meta=(ClampMin="0.01", Units="s"))
	float GateOpeningDuration = 2.0f;

	/** 1 = linear, 2 = smooth ease in/out, higher = stronger easing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stone Gate|Gate", meta=(ClampMin="1.0", ClampMax="8.0"))
	float GateEaseExponent = 2.0f;

	// ---- Runtime state ----

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Stone Gate|State")
	EStoneGateState State = EStoneGateState::ReadyForInteraction;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Stone Gate|State")
	int32 RotationCount = 0;

	UPROPERTY(BlueprintAssignable, Category="Stone Gate|Events")
	FOnStoneGateStateChangedSignature OnStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void SetState(EStoneGateState NewState);
	void CacheInitialTransforms();
	void BeginStoneRotation();
	void FinishStoneRotation();
	void BeginGateOpening();
	void FinishGateOpening();
	void ApplyStoneAngle(float AngleDegrees);
	void DisableInteraction();

	// Cached at BeginPlay so any initial transform works
	FTransform InitialStoneTransform = FTransform::Identity;
	FVector StonePivotInAssemblySpace = FVector::ZeroVector;
	FVector RotationAxisInAssemblySpace = FVector::UpVector;
	FVector GateClosedLocation = FVector::ZeroVector;
	FVector GateOpenLocation = FVector::ZeroVector;

	// Animation state
	float CurrentStoneAngle = 0.0f;
	float RotationStartAngle = 0.0f;
	float RotationTargetAngle = 0.0f;
	float AnimationElapsed = 0.0f;
};