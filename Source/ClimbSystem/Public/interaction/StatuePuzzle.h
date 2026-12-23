#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StatuePuzzle.generated.h"

class ARotatingStatue;

/** Opens a door once every assigned statue faces its correct direction. */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API AStatuePuzzle : public AActor
{
	GENERATED_BODY()

public:
	AStatuePuzzle();

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Statue Puzzle")
	TArray<TObjectPtr<ARotatingStatue>> Statues;

	/** Its root component must be Movable. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Statue Puzzle")
	TObjectPtr<AActor> Door;

	/** World-space movement when opening. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Statue Puzzle")
	FVector DoorOpenOffset = FVector(0.0f, 0.0f, 300.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Statue Puzzle", meta=(ClampMin="0.01", Units="s"))
	float DoorOpenDuration = 2.0f;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void CheckSolved();

	FVector ClosedLocation = FVector::ZeroVector;
	float Elapsed = 0.0f;
	bool bSolved = false;
};
