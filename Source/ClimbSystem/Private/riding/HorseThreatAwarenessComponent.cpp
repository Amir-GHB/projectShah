// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "riding/HorseThreatAwarenessComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Character.h"

UHorseThreatAwarenessComponent::UHorseThreatAwarenessComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ThreatDetectionSphere"));
	DetectionSphere->SetSphereRadius(DetectionRadius);
	DetectionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DetectionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	DetectionSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	DetectionSphere->SetGenerateOverlapEvents(true);
}

void UHorseThreatAwarenessComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!DetectionSphere) return;

	DetectionSphere->SetSphereRadius(FMath::Max(0.0f, DetectionRadius), false);
	DetectionSphere->OnComponentBeginOverlap.AddDynamic(this, &UHorseThreatAwarenessComponent::HandleDetectionBeginOverlap);

	TArray<AActor*> OverlappingActors;
	DetectionSphere->GetOverlappingActors(OverlappingActors);
	for (AActor* Actor : OverlappingActors)
	{
		AlertForActor(Actor);
	}
}

void UHorseThreatAwarenessComponent::HandleDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
	const FHitResult& SweepResult)
{
	AlertForActor(OtherActor);
}

bool UHorseThreatAwarenessComponent::IsConfiguredThreat(const AActor* Actor) const
{
	if (!IsValid(Actor) || Actor == GetOwner()) return false;

	for (const FName& ThreatTag : ThreatActorTags)
	{
		if (!ThreatTag.IsNone() && Actor->ActorHasTag(ThreatTag))
		{
			return true;
		}
	}
	return false;
}

void UHorseThreatAwarenessComponent::AlertForActor(AActor* ThreatActor)
{
	if (!IsConfiguredThreat(ThreatActor) || HasAlertedActor(ThreatActor)) return;

	AlertedActors.Add(ThreatActor);

	if (AlertMontage)
	{
		if (ACharacter* HorseCharacter = Cast<ACharacter>(GetOwner()))
		{
			if (USkeletalMeshComponent* HorseMesh = HorseCharacter->GetMesh())
			{
				if (UAnimInstance* AnimInstance = HorseMesh->GetAnimInstance())
				{
					AnimInstance->Montage_Play(AlertMontage);
				}
			}
		}
	}

	OnThreatDetected.Broadcast(ThreatActor);
}

bool UHorseThreatAwarenessComponent::HasAlertedActor(const AActor* Actor) const
{
	if (!IsValid(Actor)) return false;

	for (const TWeakObjectPtr<AActor>& AlertedActor : AlertedActors)
	{
		if (AlertedActor.Get() == Actor) return true;
	}
	return false;
}

void UHorseThreatAwarenessComponent::ClearAlertHistory()
{
	AlertedActors.Reset();
}
