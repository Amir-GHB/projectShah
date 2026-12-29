// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "HorseThreatAwarenessComponent.generated.h"

class USphereComponent;
class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorseThreatDetected, AActor*, ThreatActor);

UCLASS(ClassGroup=(Horse), Blueprintable, meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UHorseThreatAwarenessComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHorseThreatAwarenessComponent();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Horse|Awareness")
	TObjectPtr<USphereComponent> DetectionSphere;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Awareness", meta=(ClampMin="0.0"))
	float DetectionRadius = 1200.0f;

	/** An actor is a threat when it has at least one matching entry in its Actor Tags array. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Awareness")
	TArray<FName> ThreatActorTags = { TEXT("Threat.Horse") };

	/** Played on the owning horse's skeletal mesh when a new tagged threat enters the detection radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Awareness|Animation")
	TObjectPtr<UAnimMontage> AlertMontage;

	UPROPERTY(BlueprintAssignable, Category="Horse|Awareness")
	FHorseThreatDetected OnThreatDetected;

	UFUNCTION(BlueprintCallable, Category="Horse|Awareness")
	void ClearAlertHistory();

	UFUNCTION(BlueprintPure, Category="Horse|Awareness")
	bool HasAlertedActor(const AActor* Actor) const;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	bool IsConfiguredThreat(const AActor* Actor) const;
	void AlertForActor(AActor* ThreatActor);

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> AlertedActors;
};
