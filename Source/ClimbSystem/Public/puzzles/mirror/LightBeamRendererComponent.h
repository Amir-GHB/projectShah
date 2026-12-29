// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LightBeamRendererComponent.generated.h"

/**
 * One straight piece of a light beam path. Contains no puzzle knowledge, so any renderer
 * (spline meshes today, Niagara or lights later) can consume it.
 */
USTRUCT(BlueprintType)
struct FLightBeamSegment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam")
	FVector Start = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam")
	FVector End = FVector::ZeroVector;

	/** When true the segment tapers and fades from full strength at Start to nothing at End. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam")
	bool bFadeOut = false;

	FLightBeamSegment() = default;

	FLightBeamSegment(const FVector& InStart, const FVector& InEnd, const bool bInFadeOut = false)
		: Start(InStart)
		, End(InEnd)
		, bFadeOut(bInFadeOut)
	{
	}

	double GetLength() const { return FVector::Dist(Start, End); }
};

/**
 * Renderer-agnostic interface for drawing a light beam path.
 * The puzzle only talks to this class. To replace the temporary spline beam with a final
 * Niagara or lighting solution, derive from this class and assign it with
 * ALinkedMirrorLightSource::SetBeamRenderer().
 */
UCLASS(Abstract, ClassGroup=(Puzzles), BlueprintType)
class CLIMBSYSTEM_API ULightBeamRendererComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULightBeamRendererComponent();

	/** Replaces the complete beam path. Segments are ordered from the light source onward. */
	UFUNCTION(BlueprintCallable, Category="Light Beam")
	virtual void SetBeamSegments(const TArray<FLightBeamSegment>& InSegments) {}

	/** Turns the beam on (animated reveal) or off (animated fade). */
	UFUNCTION(BlueprintCallable, Category="Light Beam")
	virtual void SetBeamActive(bool bNewActive) {}

	UFUNCTION(BlueprintPure, Category="Light Beam")
	virtual bool IsBeamActive() const { return false; }
};
