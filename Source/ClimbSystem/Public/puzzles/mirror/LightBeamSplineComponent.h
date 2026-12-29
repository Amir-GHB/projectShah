// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/SplineMeshComponent.h"
#include "puzzles/mirror/LightBeamRendererComponent.h"
#include "LightBeamSplineComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/**
 * Temporary beam renderer built from pooled spline mesh components.
 *
 * - Every segment is one spline mesh; fading segments are split into a few tapering pieces
 *   whose width and opacity fall off toward the tip.
 * - Activation reveals the path from the source at ActivationSpeed; deactivation fades it out.
 * - Color and opacity are pushed into dynamic material instances by parameter name, so any
 *   translucent/additive material that exposes those parameters works.
 *
 * It only consumes FLightBeamSegment data and knows nothing about mirrors.
 */
UCLASS(ClassGroup=(Puzzles), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API ULightBeamSplineComponent : public ULightBeamRendererComponent
{
	GENERATED_BODY()

public:
	ULightBeamSplineComponent();

	// ~begin ULightBeamRendererComponent
	virtual void SetBeamSegments(const TArray<FLightBeamSegment>& InSegments) override;
	virtual void SetBeamActive(bool bNewActive) override;
	virtual bool IsBeamActive() const override { return bActive; }
	// ~end ULightBeamRendererComponent

	UFUNCTION(BlueprintCallable, Category="Light Beam")
	void SetBeamColor(const FLinearColor& NewColor);

	UFUNCTION(BlueprintCallable, Category="Light Beam")
	void SetBeamWidth(float NewWidth);

	// ---- Appearance ----

	/** Mesh stretched along each piece. Must be straight along MeshForwardAxis (default: engine cylinder). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	TObjectPtr<UStaticMesh> BeamMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	TEnumAsByte<ESplineMeshAxis::Type> MeshForwardAxis = ESplineMeshAxis::Z;

	/** Use a translucent / additive material exposing the parameters named below. Empty uses the mesh's material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	TObjectPtr<UMaterialInterface> BeamMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	FLinearColor BeamColor = FLinearColor(1.0f, 0.85f, 0.4f, 1.0f);

	/** Multiplier applied to the color's RGB (useful for emissive materials). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance", meta=(ClampMin="0.0"))
	float ColorIntensity = 1.0f;

	/** Beam diameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance", meta=(ClampMin="0.1", Units="cm"))
	float Width = 6.0f;

	/** Cross-section diameter of BeamMesh at scale 1 (the engine cylinder is 100 cm wide). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance", AdvancedDisplay, meta=(ClampMin="0.1", Units="cm"))
	float MeshBaseWidth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance", meta=(ClampMin="0.0", ClampMax="1.0"))
	float Opacity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	FName ColorParameterName = TEXT("Color");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Appearance")
	FName OpacityParameterName = TEXT("Opacity");

	// ---- Tapered / fading tails ----

	/** Number of pieces a fading segment is split into. More pieces give a smoother fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Fade", meta=(ClampMin="2", ClampMax="32"))
	int32 TailSubdivisions = 12;

	/** Width scale at the very tip of a fading segment (0 = pointed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Fade", meta=(ClampMin="0.0", ClampMax="1.0"))
	float TailEndWidthScale = 0.0f;

	/** Exponent of the opacity falloff along a fading segment (1 = linear, 2 = quadratic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Fade", meta=(ClampMin="0.5", ClampMax="6.0"))
	float TailFalloffExponent = 2.0f;

	// ---- Animation ----

	/** Speed at which a freshly activated beam travels along its path. 0 reveals it instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Animation", meta=(ClampMin="0.0", Units="cm/s"))
	float ActivationSpeed = 3000.0f;

	/** Time to fade the whole beam in or out when it is switched on or off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Beam|Animation", meta=(ClampMin="0.0", Units="s"))
	float FadeDuration = 0.3f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	void RebuildGeometry();
	void ConfigurePiece(int32 PieceIndex, const FVector& Start, const FVector& End,
		float StartWidthScale, float EndWidthScale, float OpacityFactor);
	USplineMeshComponent* EnsurePiece(int32 PieceIndex);
	void HideUnusedPieces(int32 FirstUnusedIndex);
	void DestroyPieces();
	void RefreshMaterials();
	void WakeUp();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> PieceMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PieceMaterials;

	TArray<FLightBeamSegment> Segments;
	double TotalLength = 0.0;
	double RevealLength = 0.0;
	float MasterAlpha = 0.0f;
	bool bActive = false;
	bool bGeometryDirty = false;
};
