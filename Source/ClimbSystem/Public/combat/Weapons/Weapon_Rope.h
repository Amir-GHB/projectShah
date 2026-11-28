// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "combat/WeaponBase.h"
#include "Weapon_Rope.generated.h"

class USplineComponent;
class USplineMeshComponent;
class UAnimMontage;
class UAnimSequenceBase;
class UStaticMesh;
class UStaticMeshComponent;
class AEnemyCharacter;

/**
 * Code-driven thrown rope weapon. The hand is a fixed simulation anchor while
 * a Verlet particle chain is paid out, thrown and simulated under gravity.
 */
UCLASS(Blueprintable, ClassGroup=(Combat))
class CLIMBSYSTEM_API AWeapon_Rope : public AWeaponBase
{
	GENERATED_BODY()

public:
	AWeapon_Rope();

	virtual void AttachToHand(ACharacter* TargetCharacter) override;
	virtual void AttachToHolster(ACharacter* TargetCharacter) override;

	void BeginSwing();
	void BeginSwingVisual();
	/** Compatibility entry point for the legacy notify state. Duration is ignored. */
	void BeginSwingVisual(float TotalDuration);
	void EndSwingVisual();
	void CancelSwingBeforeRelease();
	bool IsRopeLifecycleActive() const { return bSimulatingRope || bIsExtending || bIsPullingTarget || bIsRetracting; }
	void ReleaseRope(const UAnimSequenceBase* SourceAnimation);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation")
	TObjectPtr<UAnimMontage> EnterAimMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation")
	TObjectPtr<UAnimMontage> ExitAimMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation")
	TObjectPtr<UAnimMontage> ThrowMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation|Mounted")
	TObjectPtr<UAnimMontage> MountedEnterAimMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation|Mounted")
	TObjectPtr<UAnimMontage> MountedExitAimMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation|Mounted")
	TObjectPtr<UAnimMontage> MountedThrowMontage = nullptr;

	/** Legacy combined swing/throw montage retained for existing Blueprint assets. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation", meta = (DeprecatedProperty, DeprecationMessage = "Use EnterAimMontage, ExitAimMontage and ThrowMontage."))
	TObjectPtr<UAnimMontage> CharacterSwingMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	TObjectPtr<UStaticMesh> RopeSegmentMesh = nullptr;

	/** Static mesh displayed at the currently simulated free end of the rope. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	TObjectPtr<UStaticMesh> HookMesh = nullptr;

	/** Number of rope sections shown during the ready/overhead swing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "1", ClampMax = "6"))
	int32 SwingVisualSegmentCount = 3;

	/** Radius of the hook's horizontal orbit around the hand, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "10.0"))
	float SwingVisualRadius = 150.0f;

	/** Horizontal revolutions per second at full speed. Tune to match the AnimBP swing loop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float SwingVisualTurns = 1.5f;

	/** Time taken to accelerate from rest to the configured full angular speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.01", ClampMax = "3.0"))
	float SwingVisualSpinUpDuration = 0.35f;

	/** Normalized ramp window used by the existing orbit-radius and overhead-lift shaping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.05", ClampMax = "0.95"))
	float SwingVisualSpinUpFraction = 0.35f;

	/** Starting orbit radius as a fraction of SwingVisualRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SwingVisualStartRadiusFraction = 0.30f;

	/** Normalized swing ramp fraction used to lift the orbit above the character. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float SwingVisualRaiseFraction = 0.25f;

	/** Extra clearance above the capsule top for the overhead orbit plane, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.0", ClampMax = "200.0"))
	float SwingVisualOverheadClearance = 25.0f;

	/** Maximum backward bow of the rope as a fraction of the orbit radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SwingVisualTrailFraction = 0.35f;

	/** Set to -1 for the opposite rotation direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float SwingVisualDirection = 1.0f;

	/** Vertical drop of the hook relative to the hand's horizontal orbit plane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.0", ClampMax = "150.0"))
	float SwingHookVerticalDrop = 12.0f;

	/** Maximum downward bow in the rope caused by gravity and the weighted hook. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float SwingRopeSag = 24.0f;

	/** Legacy serialized hook-mass setting; unused by the current analytic swing visual. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Physics", meta = (ClampMin = "0.1", ClampMax = "50.0", DeprecatedProperty, DeprecationMessage = "Unused legacy setting; the current analytic swing visual does not simulate hook mass."))
	float SwingHookMass = 8.0f;

	/** Legacy serialized spring setting; unused by the current analytic swing visual. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Physics", meta = (ClampMin = "1.0", ClampMax = "1000.0", DeprecatedProperty, DeprecationMessage = "Unused legacy setting; the current analytic swing visual does not simulate a spring."))
	float SwingHookSpringStrength = 180.0f;

	/** Legacy serialized damping setting; unused by the current analytic swing visual. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Physics", meta = (ClampMin = "0.0", ClampMax = "100.0", DeprecatedProperty, DeprecationMessage = "Unused legacy setting; the current analytic swing visual does not simulate hook damping."))
	float SwingHookDamping = 18.0f;

	/** Legacy serialized gravity setting; unused by the current analytic swing visual. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Physics", meta = (ClampMin = "0.0", ClampMax = "2.0", DeprecatedProperty, DeprecationMessage = "Unused legacy setting; the current analytic swing visual does not simulate hook gravity."))
	float SwingHookGravityScale = 0.2f;

	/** World-independent scale applied to the hook mesh component. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	FVector HookScale = FVector::OneVector;

	/** Rotation adjustment applied after aligning the hook's forward axis to the rope. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	FRotator HookRotationOffset = FRotator::ZeroRotator;

	/** Position adjustment in the hook's rotated local space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	FVector HookPositionOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual", meta = (ClampMin = "1", ClampMax = "24"))
	int32 RopeSegmentCount = 16;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Throw", meta = (ClampMin = "100.0"))
	float MaxRopeLength = 1400.0f;

	/** Rate at which rope is fed out after release. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Throw", meta = (ClampMin = "100.0"))
	float ExtensionSpeed = 1800.0f;

	/** Initial velocity imparted to newly deployed rope particles. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Throw", meta = (ClampMin = "100.0"))
	float ThrowSpeed = 2200.0f;

	/** Length deliberately left as loose rope at the end of the throw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Throw", meta = (ClampMin = "0.0"))
	float EndSlackLength = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Physics")
	float GravityScale = 1.0f;

	/** Damps particle velocity slightly each simulation step. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Physics", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VelocityDamping = 0.015f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Physics", meta = (ClampMin = "1", ClampMax = "20"))
	int32 ConstraintIterations = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Collision", meta = (ClampMin = "1.0"))
	float RopeCollisionRadius = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Collision")
	TEnumAsByte<ECollisionChannel> RopeTraceChannel = ECC_Visibility;

	/** Test mode: automatically selects the nearest enemy inside the view-direction cone instead of requiring precise aim/lock-on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Targeting")
	bool bUseNonAimTargeting = false;

	/** Half-angle of the automatic target selection cone, in degrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Targeting", meta = (ClampMin = "1.0", ClampMax = "60.0"))
	float NonAimTargetingHalfAngle = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Pull", meta = (ClampMin = "100.0"))
	float EnemyPullSpeed = 1250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Pull", meta = (ClampMin = "0.0"))
	float PullStopPadding = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Pull", meta = (ClampMin = "1.0"))
	float RopeContractionSpeed = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Pull", meta = (ClampMin = "100.0"))
	float RopeRetractSpeed = 1800.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rope|State")
	bool bIsExtending = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Collision", meta = (ClampMin = "0"))
	float CollisionSkin = 1.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Friction", meta = (ClampMin = "0"))
	float GroundStaticFriction = 1.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Friction", meta = (ClampMin = "0", ClampMax = "1"))
	float GroundTangentialDamping = 0.25f;
	
	TArray<FVector> StepStartPositions;   // last validated (collision-free) positions
	 TArray<int32>   GroundContactSteps; 
	
	bool SweepRope(FHitResult& OutHit, const FVector& From, const FVector& To) const;
	void SimulateRopeStep(float StepSeconds, const FVector& StepAnchor);   // signature changed
	void ApplyGroundFriction();
	void ResolveSegmentCollisions();
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	static constexpr int32 MaxRopeSegments = 24;
	static constexpr float SimulationStep = 1.0f / 60.0f;

	UPROPERTY(VisibleAnywhere, Category = "Rope|Components")
	TObjectPtr<USplineComponent> RopeSpline = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Rope|Components")
	TObjectPtr<UStaticMeshComponent> HookMeshComponent = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> RopeSegments;

	TArray<FVector> ParticlePositions;
	TArray<FVector> PreviousParticlePositions;
	TArray<bool> bParticleDeployed;
	TArray<FVector> ParticleDeploymentPositions;
	TArray<FVector> ParticleLaunchVelocities;

	FVector RopeStartLocation = FVector::ZeroVector;
	FVector LastAnchorLocation = FVector::ZeroVector;
	FVector AnchorVelocity = FVector::ZeroVector;
	FVector RopeDirection = FVector::ForwardVector;
	FVector RopeEndLocation = FVector::ZeroVector;
	FVector ThrowAimLocation = FVector::ZeroVector;

	float CurrentRopeLength = 0.0f;
	float SimulationAccumulator = 0.0f;
	bool bSwingActive = false;
	bool bSwingVisualActive = false;
	bool bRestoreAimCameraWhenRopeLifecycleEnds = false;
	float SwingVisualElapsed = 0.0f;
	float SwingVisualDuration = 0.0f;
	FVector SwingHookPosition = FVector::ZeroVector;
	FVector SwingHookVelocity = FVector::ZeroVector;
	bool bSwingHookInitialized = false;
	bool bSimulatingRope = false;
	bool bHasThrowAimLocation = false;
	float TargetThrowDistance = 0.0f;

	TWeakObjectPtr<AEnemyCharacter> PullTarget;
	bool bIsPullingTarget = false;
	bool bIsRetracting = false;
	float RetractionLength = 0.0f;
	FVector RetractionDirection = FVector::ForwardVector;

	void ResetRopeVisual();
	bool TryBeginTargetPull();
	void BeginTargetPull(AEnemyCharacter* Target);
	void UpdateTargetPull(float DeltaSeconds);
	void BeginRopeRetraction();
	void UpdateRopeRetraction(float DeltaSeconds);
	AActor* GetTargetingActor() const;
	void InitializeRopeSimulation(const FVector& Direction, const FVector& AimLocation, bool bHasAimLocation);
	void SimulateRopeStep(float StepSeconds);
	void SolveRopeConstraints();
	void ResolveParticleCollisions();
	void UpdateRopeVisual();
	void UpdateSwingVisual(float DeltaSeconds);
	bool ResolveThrowDirection(FVector& OutDirection, FVector& OutAimLocation, AEnemyCharacter*& OutTarget) const;
};
