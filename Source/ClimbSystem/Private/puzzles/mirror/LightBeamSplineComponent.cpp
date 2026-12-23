// Copyright Epic Games, Inc. All Rights Reserved.

#include "puzzles/mirror/LightBeamSplineComponent.h"

#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ULightBeamSplineComponent::ULightBeamSplineComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only ticks while animating

	// Engine cylinder: 100 cm tall along Z and 100 cm wide, so it works as a beam out of the box.
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		BeamMesh = CylinderFinder.Get();
	}
}

void ULightBeamSplineComponent::SetBeamSegments(const TArray<FLightBeamSegment>& InSegments)
{
	Segments = InSegments;

	TotalLength = 0.0;
	for (const FLightBeamSegment& Segment : Segments)
	{
		TotalLength += Segment.GetLength();
	}

	// A path that became shorter clamps the reveal; a longer one keeps travelling from where it was.
	RevealLength = FMath::Min(RevealLength, TotalLength);
	WakeUp();
}

void ULightBeamSplineComponent::SetBeamActive(const bool bNewActive)
{
	if (bActive == bNewActive)
	{
		return;
	}

	bActive = bNewActive;
	if (bActive && MasterAlpha <= KINDA_SMALL_NUMBER)
	{
		RevealLength = 0.0; // fresh activation travels from the source
	}
	WakeUp();
}

void ULightBeamSplineComponent::SetBeamColor(const FLinearColor& NewColor)
{
	BeamColor = NewColor;
	RefreshMaterials();
}

void ULightBeamSplineComponent::SetBeamWidth(const float NewWidth)
{
	Width = FMath::Max(NewWidth, 0.1f);
	WakeUp();
}

void ULightBeamSplineComponent::WakeUp()
{
	bGeometryDirty = true;
	if (IsRegistered())
	{
		SetComponentTickEnabled(true);
	}
}

void ULightBeamSplineComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Whole-beam fade
	const float TargetAlpha = bActive ? 1.0f : 0.0f;
	if (!FMath::IsNearlyEqual(MasterAlpha, TargetAlpha))
	{
		MasterAlpha = (FadeDuration <= KINDA_SMALL_NUMBER)
			? TargetAlpha
			: FMath::FInterpConstantTo(MasterAlpha, TargetAlpha, DeltaTime, 1.0f / FadeDuration);
		bGeometryDirty = true;
	}

	// Travelling reveal along the path
	if (bActive)
	{
		const double Previous = RevealLength;
		RevealLength = (ActivationSpeed <= KINDA_SMALL_NUMBER)
			? TotalLength
			: FMath::Min(TotalLength, RevealLength + static_cast<double>(ActivationSpeed) * DeltaTime);
		if (RevealLength != Previous)
		{
			bGeometryDirty = true;
		}
	}

	// Fully faded out: hide everything and go back to sleep
	if (!bActive && MasterAlpha <= KINDA_SMALL_NUMBER)
	{
		MasterAlpha = 0.0f;
		RevealLength = 0.0;
		bGeometryDirty = false;
		HideUnusedPieces(0);
		SetComponentTickEnabled(false);
		return;
	}

	if (bGeometryDirty)
	{
		RebuildGeometry();
	}

	const bool bStillRevealing = bActive && RevealLength < TotalLength;
	const bool bStillFading = !FMath::IsNearlyEqual(MasterAlpha, TargetAlpha);
	if (!bStillRevealing && !bStillFading)
	{
		SetComponentTickEnabled(false);
	}
}

void ULightBeamSplineComponent::RebuildGeometry()
{
	bGeometryDirty = false;

	int32 PieceIndex = 0;
	double Travelled = 0.0;

	for (const FLightBeamSegment& Segment : Segments)
	{
		const double SegmentLength = Segment.GetLength();
		if (SegmentLength <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		if (Travelled >= RevealLength)
		{
			break;
		}

		const double VisibleLength = FMath::Min(SegmentLength, RevealLength - Travelled);
		const FVector Direction = (Segment.End - Segment.Start) / SegmentLength;

		if (!Segment.bFadeOut)
		{
			ConfigurePiece(PieceIndex++, Segment.Start, Segment.Start + Direction * VisibleLength, 1.0f, 1.0f, 1.0f);
		}
		else
		{
			// Fade is measured against the full tail, so a partially revealed tail already looks right.
			const int32 PieceCount = FMath::Max(TailSubdivisions, 2);
			for (int32 i = 0; i < PieceCount; ++i)
			{
				const double T0 = static_cast<double>(i) / PieceCount;
				const double T1 = static_cast<double>(i + 1) / PieceCount;
				const double D0 = T0 * SegmentLength;
				if (D0 >= VisibleLength)
				{
					break;
				}
				const double D1 = FMath::Min(T1 * SegmentLength, VisibleLength);

				const float WidthStart = FMath::Lerp(1.0f, TailEndWidthScale, static_cast<float>(T0));
				const float WidthEnd = FMath::Lerp(1.0f, TailEndWidthScale, static_cast<float>(T1));
				const float TMid = static_cast<float>((T0 + T1) * 0.5);
				const float OpacityFactor = FMath::Pow(FMath::Clamp(1.0f - TMid, 0.0f, 1.0f), TailFalloffExponent);

				ConfigurePiece(PieceIndex++, Segment.Start + Direction * D0, Segment.Start + Direction * D1,
					WidthStart, WidthEnd, OpacityFactor);
			}
		}

		Travelled += SegmentLength;
	}

	HideUnusedPieces(PieceIndex);
}

void ULightBeamSplineComponent::ConfigurePiece(const int32 PieceIndex, const FVector& Start, const FVector& End,
	const float StartWidthScale, const float EndWidthScale, const float OpacityFactor)
{
	USplineMeshComponent* Mesh = EnsurePiece(PieceIndex);
	if (!Mesh)
	{
		return;
	}

	const FVector Delta = End - Start;
	const FVector Direction = Delta.GetSafeNormal();

	// The piece lives at its own start point; the spline runs in absolute (world-aligned) space.
	Mesh->SetWorldLocation(Start);
	Mesh->SetSplineUpDir(FMath::Abs(Direction.Z) > 0.99 ? FVector::ForwardVector : FVector::UpVector, false);
	Mesh->SetStartAndEnd(FVector::ZeroVector, Delta, Delta, Delta, false);

	const float BaseScale = Width / FMath::Max(MeshBaseWidth, 0.1f);
	Mesh->SetStartScale(FVector2D(BaseScale * StartWidthScale), false);
	Mesh->SetEndScale(FVector2D(BaseScale * EndWidthScale), false);
	Mesh->UpdateMesh();
	Mesh->SetVisibility(true);

	if (PieceMaterials.IsValidIndex(PieceIndex) && PieceMaterials[PieceIndex])
	{
		PieceMaterials[PieceIndex]->SetScalarParameterValue(OpacityParameterName,
			Opacity * MasterAlpha * OpacityFactor);
	}
}

USplineMeshComponent* ULightBeamSplineComponent::EnsurePiece(const int32 PieceIndex)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->GetRootComponent())
	{
		return nullptr;
	}

	while (PieceMeshes.Num() <= PieceIndex)
	{
		USplineMeshComponent* Mesh = NewObject<USplineMeshComponent>(Owner, NAME_None, RF_Transient);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetupAttachment(Owner->GetRootComponent());
		Mesh->SetAbsolute(true, true, true);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCastShadow(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetForwardAxis(MeshForwardAxis, false);
		Mesh->SetStaticMesh(BeamMesh);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();

		UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, BeamMaterial);
		if (Material)
		{
			Material->SetVectorParameterValue(ColorParameterName, BeamColor * ColorIntensity);
		}

		PieceMeshes.Add(Mesh);
		PieceMaterials.Add(Material);
	}

	return PieceMeshes[PieceIndex];
}

void ULightBeamSplineComponent::HideUnusedPieces(const int32 FirstUnusedIndex)
{
	for (int32 i = FirstUnusedIndex; i < PieceMeshes.Num(); ++i)
	{
		if (PieceMeshes[i])
		{
			PieceMeshes[i]->SetVisibility(false);
		}
	}
}

void ULightBeamSplineComponent::RefreshMaterials()
{
	for (UMaterialInstanceDynamic* Material : PieceMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(ColorParameterName, BeamColor * ColorIntensity);
		}
	}
	WakeUp();
}

void ULightBeamSplineComponent::DestroyPieces()
{
	for (USplineMeshComponent* Mesh : PieceMeshes)
	{
		if (IsValid(Mesh))
		{
			Mesh->DestroyComponent();
		}
	}
	PieceMeshes.Reset();
	PieceMaterials.Reset();
}

void ULightBeamSplineComponent::OnComponentDestroyed(const bool bDestroyingHierarchy)
{
	DestroyPieces();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

#if WITH_EDITOR
void ULightBeamSplineComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Mesh/material/axis are baked into pooled pieces; rebuild them on the next update
	DestroyPieces();
	RefreshMaterials();
}
#endif
