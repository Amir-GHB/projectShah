#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SideScrollingInteractable.h"
#include "RotatingStatue.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPrimitiveComponent;

DECLARE_MULTICAST_DELEGATE(FOnStatueTurned);

/** A statue that turns 90 degrees per interaction. */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API ARotatingStatue : public AActor, public ISideScrollingInteractable
{
	GENERATED_BODY()

public:
	ARotatingStatue();

	virtual void Interaction(AActor* Interactor) override;

	bool IsSolved() const { return !bRotating && CurrentStep == SolutionStep; }

	/** Permanently disables interaction. */
	void Lock();

	FOnStatueTurned OnTurned;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> StatueMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USphereComponent> InteractionRange;

	/** Quarter turns from the placed rotation that count as correct. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Statue", meta=(ClampMin="0", ClampMax="3"))
	int32 SolutionStep = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Statue", meta=(ClampMin="0.01", Units="s"))
	float RotationDuration = 0.6f;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void OnRangeBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	FQuat InitialRotation = FQuat::Identity;
	int32 CurrentStep = 0;
	float Elapsed = 0.0f;
	bool bRotating = false;
	bool bLocked = false;
};
