// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "puzzles/mirror/LightBeamRendererComponent.h"
#include "LinkedMirrorTypes.generated.h"

/** What a single interaction does to a mirror. */
UENUM(BlueprintType)
enum class ELinkedMirrorInteractionMode : uint8
{
	/** Interacting next to a rotation handle rotates one step; anywhere else pushes the mirror away from the player. */
	PushOrRotate,
	/** Every interaction rotates one step (direction comes from the nearest rotation handle). */
	RotateOnly,
	/** Every interaction pushes the mirror one step away from the player. */
	PushOnly
};

UENUM(BlueprintType)
enum class ELinkedMirrorAxis : uint8
{
	X,
	Y,
	Z
};

/** Space in which a mirror's movement / rotation axes are expressed. */
UENUM(BlueprintType)
enum class ELinkedMirrorAxisSpace : uint8
{
	World,
	/** The mirror's transform when the game started (so axes don't spin while the mirror rotates). */
	InitialLocal
};

/** Which axes a mirror may be pushed along. */
USTRUCT(BlueprintType)
struct FLinkedMirrorMovementAxes
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement Axes")
	bool bAllowX = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement Axes")
	bool bAllowY = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement Axes")
	bool bAllowZ = false;
};

/**
 * A spot on the mirror that rotates it when interacted with.
 * The player counts as "at the handle" when standing within ActivationRadius of it.
 */
USTRUCT(BlueprintType)
struct FLinkedMirrorRotationHandle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rotation Handle")
	FName HandleName = NAME_None;

	/** Handle position in the mirror's local space (it turns with the mirror). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rotation Handle", meta=(MakeEditWidget="true"))
	FVector LocalLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rotation Handle", meta=(ClampMin="1.0", Units="cm"))
	float ActivationRadius = 75.0f;

	/** Rotate by -RotationStepDegrees instead of +RotationStepDegrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rotation Handle")
	bool bReverseDirection = false;
};

/** Result of validating one mirror against its required pose. */
USTRUCT(BlueprintType)
struct FLinkedMirrorState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Mirror State")
	bool bPositionCorrect = false;

	UPROPERTY(BlueprintReadOnly, Category="Mirror State")
	bool bRotationCorrect = false;

	/** Distance between the current and required location. */
	UPROPERTY(BlueprintReadOnly, Category="Mirror State")
	float LocationError = 0.0f;

	/** Smallest angle between the current and required rotation. */
	UPROPERTY(BlueprintReadOnly, Category="Mirror State")
	float RotationErrorDegrees = 0.0f;

	bool IsCorrect() const { return bPositionCorrect && bRotationCorrect; }
};

/** Everything the light source computed in one evaluation of the mirror chain. */
USTRUCT(BlueprintType)
struct FLinkedMirrorBeamResult
{
	GENERATED_BODY()

	/** Beam path, ordered from the light source onward. */
	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	TArray<FLightBeamSegment> Segments;

	/** False for a missing FirstMirror, a circular NextMirror reference or an over-long chain. */
	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	bool bChainValid = false;

	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	bool bAllMirrorsCorrect = false;

	/** True while no mirror is mid-push / mid-rotation. */
	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	bool bMirrorsSettled = true;

	/** True when the beam's last segment ends at the configured target. */
	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	bool bReachesTarget = false;

	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	int32 NumCorrectMirrors = 0;

	UPROPERTY(BlueprintReadOnly, Category="Beam Result")
	int32 NumMirrors = 0;

	bool IsSolved() const { return bChainValid && bAllMirrorsCorrect && bMirrorsSettled && bReachesTarget; }
};
