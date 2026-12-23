#include "interaction/RotatingStatue.h"

#include "interaction/InteractionComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"

ARotatingStatue::ARotatingStatue()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	StatueMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatueMesh"));
	StatueMesh->SetupAttachment(SceneRoot);

	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(SceneRoot);
	InteractionRange->SetSphereRadius(200.0f);
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionRange->OnComponentBeginOverlap.AddDynamic(this, &ARotatingStatue::OnRangeBeginOverlap);
	InteractionRange->OnComponentEndOverlap.AddDynamic(this, &ARotatingStatue::OnRangeEndOverlap);
}

void ARotatingStatue::BeginPlay()
{
	Super::BeginPlay();
	InitialRotation = StatueMesh->GetRelativeRotation().Quaternion();

	TArray<AActor*> Actors;
	InteractionRange->GetOverlappingActors(Actors);
	for (AActor* Actor : Actors)
	{
		if (UInteractionComponent* InteractionComp = Actor->FindComponentByClass<UInteractionComponent>())
		{
			InteractionComp->RegisterInteractable(this, InteractionRange);
		}
	}
}

void ARotatingStatue::Interaction(AActor* Interactor)
{
	if (bLocked || bRotating)
	{
		return;
	}

	bRotating = true;
	Elapsed = 0.0f;
	SetActorTickEnabled(true);
}

void ARotatingStatue::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(Elapsed / FMath::Max(RotationDuration, 0.01f), 0.0f, 1.0f);
	const float Yaw = 90.0f * (CurrentStep + FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f));
	StatueMesh->SetRelativeRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)) * InitialRotation);

	if (Alpha >= 1.0f)
	{
		CurrentStep = (CurrentStep + 1) % 4;
		bRotating = false;
		SetActorTickEnabled(false);
		OnTurned.Broadcast();
	}
}

void ARotatingStatue::Lock()
{
	bLocked = true;

	TArray<AActor*> Actors;
	InteractionRange->GetOverlappingActors(Actors);
	for (AActor* Actor : Actors)
	{
		if (UInteractionComponent* InteractionComp = Actor->FindComponentByClass<UInteractionComponent>())
		{
			InteractionComp->UnregisterInteractable(this);
		}
	}
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ARotatingStatue::OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bLocked || !OtherActor)
	{
		return;
	}
	if (UInteractionComponent* InteractionComp = OtherActor->FindComponentByClass<UInteractionComponent>())
	{
		InteractionComp->RegisterInteractable(this, InteractionRange);
	}
}

void ARotatingStatue::OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (UInteractionComponent* InteractionComp = OtherActor ? OtherActor->FindComponentByClass<UInteractionComponent>() : nullptr)
	{
		InteractionComp->UnregisterInteractable(this);
	}
}
