#include "interaction/StatuePuzzle.h"

#include "interaction/RotatingStatue.h"

AStatuePuzzle::AStatuePuzzle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AStatuePuzzle::BeginPlay()
{
	Super::BeginPlay();

	for (ARotatingStatue* Statue : Statues)
	{
		if (Statue)
		{
			Statue->OnTurned.AddUObject(this, &AStatuePuzzle::CheckSolved);
		}
	}
}

void AStatuePuzzle::CheckSolved()
{
	if (bSolved || !Door || Statues.IsEmpty())
	{
		return;
	}
	for (const ARotatingStatue* Statue : Statues)
	{
		if (!Statue || !Statue->IsSolved())
		{
			return;
		}
	}

	bSolved = true;
	for (ARotatingStatue* Statue : Statues)
	{
		Statue->Lock();
	}
	ClosedLocation = Door->GetActorLocation();
	SetActorTickEnabled(true);
}

void AStatuePuzzle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(Elapsed / FMath::Max(DoorOpenDuration, 0.01f), 0.0f, 1.0f);
	if (Door)
	{
		Door->SetActorLocation(ClosedLocation + DoorOpenOffset * FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f));
	}
	if (Alpha >= 1.0f)
	{
		SetActorTickEnabled(false);
	}
}
