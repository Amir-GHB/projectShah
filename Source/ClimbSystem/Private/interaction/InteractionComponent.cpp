// Fill out your copyright notice in the Description page of Project Settings.





// Copyright Epic Games, Inc. All Rights Reserved.



#include "interaction/InteractionComponent.h"



#include "Components/SceneComponent.h"

#include "GameFramework/Actor.h"

#include "SideScrollingInteractable.h"

#include "interaction/SecondaryInteractable.h"



UInteractionComponent::UInteractionComponent()

{

	PrimaryComponentTick.bCanEverTick = false;

}



void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)

{

	Candidates.Reset();

	FocusedInteractable.Reset();

	Super::EndPlay(EndPlayReason);

}



bool UInteractionComponent::TryInteract()

{

	RefreshFocus();



	AActor* Target = FocusedInteractable.Get();

	if (!IsValid(Target))

	{

		return false;

	}



	if (ISideScrollingInteractable* Interactable = Cast<ISideScrollingInteractable>(Target))

	{

		Interactable->Interaction(GetOwner());

		return true;

	}

	return false;

}



bool UInteractionComponent::TrySecondaryInteract()

{

	RefreshFocus();



	AActor* Target = FocusedInteractable.Get();

	if (!IsValid(Target))

	{

		return false;

	}



	if (ISecondaryInteractable* Interactable = Cast<ISecondaryInteractable>(Target))

	{

		Interactable->SecondaryInteraction(GetOwner());

		return true;

	}

	return false;

}



void UInteractionComponent::RegisterInteractable(AActor* Interactable, USceneComponent* FocusPoint)

{

	if (!IsValid(Interactable) || !Cast<ISideScrollingInteractable>(Interactable))

	{

		return;

	}



	for (FCandidate& Existing : Candidates)

	{

		if (Existing.Actor == Interactable)

		{

			Existing.FocusPoint = FocusPoint;

			RefreshFocus();

			return;

		}

	}



	FCandidate NewCandidate;

	NewCandidate.Actor = Interactable;

	NewCandidate.FocusPoint = FocusPoint;

	Candidates.Add(NewCandidate);

	RefreshFocus();

}



void UInteractionComponent::UnregisterInteractable(AActor* Interactable)

{

	Candidates.RemoveAll([Interactable](const FCandidate& Candidate)

	{

		return Candidate.Actor == Interactable;

	});

	RefreshFocus();

}



void UInteractionComponent::RefreshFocus()

{

	Candidates.RemoveAll([](const FCandidate& Candidate)

	{

		return !Candidate.Actor.IsValid();

	});



	AActor* Owner = GetOwner();

	AActor* Best = nullptr;

	if (IsValid(Owner))

	{

		const FVector OwnerLocation = Owner->GetActorLocation();

		double BestDistanceSquared = TNumericLimits<double>::Max();



		for (const FCandidate& Candidate : Candidates)

		{

			const FVector PointLocation = Candidate.FocusPoint.IsValid()

				? Candidate.FocusPoint->GetComponentLocation()

				: Candidate.Actor->GetActorLocation();

			const double DistanceSquared = FVector::DistSquared(OwnerLocation, PointLocation);

			if (DistanceSquared < BestDistanceSquared)

			{

				BestDistanceSquared = DistanceSquared;

				Best = Candidate.Actor.Get();

			}

		}

	}



	if (FocusedInteractable.Get() != Best)

	{

		FocusedInteractable = Best;

		OnFocusedInteractableChanged.Broadcast(Best);

	}

}
