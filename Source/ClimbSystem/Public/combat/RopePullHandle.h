// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RopePullHandle.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class USphereComponent;
class UCurveFloat;
class ARopePullHandle;

UENUM(BlueprintType)
enum class ERopeHandleState : uint8
{
	/** Untouched. Can be roped. */
	Closed,
	/** The rope has caught it and it is turning by itself. */
	Pulling,
	/** Finished. A handle only opens once, so it can never be roped again. */
	Open
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRopeHandleEvent, ARopePullHandle*, Handle);

/**
 * A lever or handle that the rope weapon can catch.
 *
 * Once caught, HandleMesh turns by OpenAngle degrees around RotationAxis over
 * OpenDuration seconds, on its own, with an eased (smoothed) interpolation. The
 * rope only starts it; it does not drive it. When the rotation is finished the
 * handle stays open for good and cannot be roped again.
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API ARopePullHandle : public AActor
{
	GENERATED_BODY()

public:
	ARopePullHandle();

	// ---- Components ----

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope Handle|Components")
	TObjectPtr<USceneComponent> Root;

	/** Static part of the handle (frame, base, wall plate). Optional. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope Handle|Components")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** The one mesh that rotates. Place it in its closed pose; that pose is the rotation start. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope Handle|Components")
	TObjectPtr<UStaticMeshComponent> HandleMesh;

	/** Where the rope end is tied. A child of HandleMesh, so it turns with the handle. Move it to the grip. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope Handle|Components")
	TObjectPtr<USceneComponent> RopeAttachPoint;

	/** Generous aiming target around the attach point. Blocks the Visibility channel only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope Handle|Components")
	TObjectPtr<USphereComponent> RopeTargetSphere;

	// ---- Settings (custom per handle) ----

	/** Master switch. Set to false to make a handle that the rope ignores. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope Handle")
	bool bCanBeRoped = true;

	/** For levels that need this handle already open. It then cannot be roped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle")
	bool bStartOpen = false;

	/** Rotation axis in HandleMesh's closed-pose local space (Y = a lever that swings forward and back). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rotation")
	FVector RotationAxis = FVector(0.0f, 1.0f, 0.0f);

	/** Degrees the handle turns when it opens. Negative turns the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rotation")
	float OpenAngle = 60.0f;

	/** Seconds the rotation takes. The character's pull animation is fitted to this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rotation", meta = (ClampMin = "0.1"))
	float OpenDuration = 1.2f;

	/** Ease strength when no curve is set. 1 = linear, 2 = smooth start and finish, higher = more pronounced. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rotation", meta = (ClampMin = "1.0", ClampMax = "6.0"))
	float RotationEaseExponent = 2.0f;

	/** Optional curve from 0..1 time to 0..1 rotation. Overrides the ease exponent when set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rotation")
	TObjectPtr<UCurveFloat> OpenCurve = nullptr;

	/** How close the rope end has to get to the attach point to count as caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rope", meta = (ClampMin = "10.0"))
	float RopeCatchRadius = 60.0f;

	/** Radius of the aiming target around the attach point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rope Handle|Rope", meta = (ClampMin = "5.0"))
	float RopeTargetRadius = 35.0f;

	// ---- Events ----

	/** Broadcast when the rope has caught the handle and the rotation begins. */
	UPROPERTY(BlueprintAssignable, Category = "Rope Handle")
	FRopeHandleEvent OnPullStarted;

	/** Broadcast once the rotation has finished. Use it to open a door, trigger a sequence, etc. */
	UPROPERTY(BlueprintAssignable, Category = "Rope Handle")
	FRopeHandleEvent OnOpened;

	UFUNCTION(BlueprintImplementableEvent, Category = "Rope Handle")
	void OnRopePullStarted(AActor* PullInstigator);

	UFUNCTION(BlueprintImplementableEvent, Category = "Rope Handle")
	void OnHandleOpened();

	// ---- Rope API ----

	/** True only while the handle is closed and enabled. An open handle never returns true again. */
	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	bool CanBeRoped() const { return bCanBeRoped && State == ERopeHandleState::Closed; }

	/** Starts the autonomous rotation. Returns false if the handle cannot be roped. */
	bool BeginRopePull(AActor* PullInstigator);

	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	FVector GetRopeAttachLocation() const;

	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	ERopeHandleState GetHandleState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	bool IsOpen() const { return State == ERopeHandleState::Open; }

	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	float GetPullDuration() const { return FMath::Max(0.1f, OpenDuration); }

	/** 0 = closed, 1 = fully open, smoothed. */
	UFUNCTION(BlueprintPure, Category = "Rope Handle")
	float GetOpenAlpha() const { return CurrentAlpha; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	ERopeHandleState State = ERopeHandleState::Closed;
	FQuat ClosedRelativeRotation = FQuat::Identity;
	float Elapsed = 0.0f;
	float CurrentAlpha = 0.0f;

	void ApplyOpenAlpha(float Alpha);
	float EvaluateEase(float LinearAlpha) const;
};
