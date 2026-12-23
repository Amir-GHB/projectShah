// Fill out your copyright notice in the Description page of Project Settings.



// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once



#include "CoreMinimal.h"

#include "Components/ActorComponent.h"

#include "InteractionComponent.generated.h"



class USceneComponent;



DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFocusedInteractableChangedSignature,

	AActor*, NewFocusedInteractable);



/**

 * Lets a character interact with nearby actors that implement ISideScrollingInteractable.

 * Interactables register themselves while the owner is inside their interaction range.

 * TryInteract() forwards one interaction to the nearest registered interactable.

 */

UCLASS(ClassGroup=(Interaction), meta=(BlueprintSpawnableComponent))

class CLIMBSYSTEM_API UInteractionComponent : public UActorComponent

{

	GENERATED_BODY()



public:

	UInteractionComponent();



	/** Sends one interaction to the nearest registered interactable. Returns true if one received it. */

	UFUNCTION(BlueprintCallable, Category="Interaction")

	bool TryInteract();



	/**

	 * Sends one secondary interaction (a second input, e.g. rotating a mirror) to the nearest

	 * registered interactable. Returns true if it implements ISecondaryInteractable and received it.

	 */

	UFUNCTION(BlueprintCallable, Category="Interaction")

	bool TrySecondaryInteract();



	/** Called by an interactable when this component's owner enters its range. */

	UFUNCTION(BlueprintCallable, Category="Interaction")

	void RegisterInteractable(AActor* Interactable, USceneComponent* FocusPoint = nullptr);



	/** Called by an interactable when this component's owner leaves its range or it is disabled. */

	UFUNCTION(BlueprintCallable, Category="Interaction")

	void UnregisterInteractable(AActor* Interactable);



	/** Nearest interactable currently in range (useful for interaction prompts). */

	UFUNCTION(BlueprintPure, Category="Interaction")

	AActor* GetFocusedInteractable() const { return FocusedInteractable.Get(); }



	UPROPERTY(BlueprintAssignable, Category="Interaction|Events")

	FOnFocusedInteractableChangedSignature OnFocusedInteractableChanged;



protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;



private:

	struct FCandidate

	{

		TWeakObjectPtr<AActor> Actor;

		TWeakObjectPtr<USceneComponent> FocusPoint;

	};



	void RefreshFocus();



	TArray<FCandidate> Candidates;

	TWeakObjectPtr<AActor> FocusedInteractable;

};
