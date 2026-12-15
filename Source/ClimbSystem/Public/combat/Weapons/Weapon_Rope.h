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
class ARopePullHandle;

/**
 * Code-driven thrown rope weapon. The hand is a fixed simulation anchor while
 * a Verlet particle chain is paid out, thrown and simulated under gravity.
 *
 * While the weapon is in hand two purely visual ropes are shown:
 *  - a slack rope between the right (anchor) hand and the left hand, and
 *  - the swing rope, which dangles from the right hand when idle and blends
 *    into the overhead orbit while aiming, and back again afterwards.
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
	bool IsRopeLifecycleActive() const { return bSimulatingRope || bIsExtending || bIsPullingTarget || bIsPullingHandle || bIsRetracting; }
	/** Resets a previous missed/unattached throw so a new aim attempt can start. */
	bool PrepareForNewAim();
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
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Animation")
	TObjectPtr<UAnimMontage> CharacterSwingMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	TObjectPtr<UStaticMesh> RopeSegmentMesh = nullptr;

	/** Static mesh displayed at the currently simulated free end of the rope. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Visual")
	TObjectPtr<UStaticMesh> HookMesh = nullptr;

	/** Number of rope sections used for the held rope (dangling and overhead swing). More sections hang more naturally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Swing Visual", meta = (ClampMin = "2", ClampMax = "6"))
	int32 SwingVisualSegmentCount = 5;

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

	// ------------------------------------------------------------------
	// Held rope visuals (rope in hand and equipped)
	// ------------------------------------------------------------------

	/** Show the decorative slack rope between the right (anchor) hand and the left hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual")
	bool bShowHandRope = true;

	/** Bone or socket on the character mesh that the left end of the hand rope is attached to. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual")
	FName LeftHandSocketName = FName("hand_l");

	/** Offset from the left hand bone/socket, in that bone's local space. Use it to place the rope inside the palm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual")
	FVector LeftHandRopeOffset = FVector::ZeroVector;

	/** Number of sections of the hand-to-hand rope. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "2", ClampMax = "8"))
	int32 HandRopeSegmentCount = 6;

	/** Thickness of the hand-to-hand rope relative to the main rope mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float HandRopeThicknessScale = 1.0f;

	/** Extra rope length as a fraction of the distance between the hands. The rope extends and retracts with the hands; this is the sag it keeps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float HandRopeSlackRatio = 0.05f;

	/** Minimum extra rope length in centimeters, so the rope still hangs a little when the hands are touching. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.0", ClampMax = "50.0"))
	float HandRopeMinSlack = 1.5f;

	/** Length of the swing rope while it dangles from the hand. 0 = automatic (a bit more than half of the swing radius). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.0"))
	float HeldRopeDangleLength = 90.0f;

	/** Time the dangling rope takes to pay out of the hand after equipping or after the rope is reeled back in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float HeldRopeUnrollTime = 0.4f;

	/** Time to blend from the dangling pose into the overhead swing orbit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.01", ClampMax = "3.0"))
	float SwingBlendInTime = 0.3f;

	/** Time to blend from the overhead swing orbit back into the dangling pose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rope|Held Visual", meta = (ClampMin = "0.01", ClampMax = "3.0"))
	float SwingBlendOutTime = 0.35f;

	// ------------------------------------------------------------------
	// Ropeable handles / levers
	// ------------------------------------------------------------------

	/** Played on the character while the rope is attached to a handle. Fitted to the handle's open duration. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle")
	TObjectPtr<UAnimMontage> HandlePullMontage = nullptr;

	/** Optional mounted version. Without one, nothing is played while mounted. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle")
	TObjectPtr<UAnimMontage> MountedHandlePullMontage = nullptr;

	/** Speed the montage up or down so it lasts exactly as long as the handle takes to open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle")
	bool bFitHandlePullMontageToDuration = true;

	/** Limits for the fitted montage play rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinHandlePullPlayRate = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float MaxHandlePullPlayRate = 2.0f;

	/** Half-angle of the forgiving aiming cone for handles, in degrees. Makes small levers easy to target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle", meta = (ClampMin = "0.0", ClampMax = "45.0"))
	float HandleAimAssistHalfAngle = 6.0f;

	/** Hold the character in place while pulling a handle, so the stretched rope cannot be walked away from. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle")
	bool bLockMovementWhilePullingHandle = true;

	/** How fast the loose rope pulls straight and taut once it has caught a handle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle", meta = (ClampMin = "1.0"))
	float HandleRopeTautenSpeed = 14.0f;

	/** The rope lets go if the hand ends up further than MaxRopeLength times this from the handle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rope|Handle", meta = (ClampMin = "1.0"))
	float HandleRopeBreakDistanceScale = 1.15f;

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
	static constexpr int32 MaxHandRopeSegments = 8;
	static constexpr float SimulationStep = 1.0f / 60.0f;

	UPROPERTY(VisibleAnywhere, Category = "Rope|Components")
	TObjectPtr<USplineComponent> RopeSpline = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Rope|Components")
	TObjectPtr<UStaticMeshComponent> HookMeshComponent = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> RopeSegments;

	/** Segments of the decorative rope between the two hands. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> HandRopeSegments;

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
	FVector SwingHookPosition = FVector::ZeroVector;
	FVector SwingHookVelocity = FVector::ZeroVector;
	bool bSwingHookInitialized = false;
	bool bSimulatingRope = false;
	bool bHasThrowAimLocation = false;
	float TargetThrowDistance = 0.0f;

	TWeakObjectPtr<AEnemyCharacter> PullTarget;
	bool bIsPullingTarget = false;

	TWeakObjectPtr<ARopePullHandle> PullHandle;
	bool bIsPullingHandle = false;
	bool bHandleMovementLocked = false;
	TWeakObjectPtr<UAnimMontage> ActiveHandlePullMontage;
	bool bIsRetracting = false;
	float RetractionLength = 0.0f;
	FVector RetractionDirection = FVector::ForwardVector;

	// ---- Held rope state (visual only) ----
	bool bHeldInHand = false;
	bool bHeldRopeNeedsInit = true;
	bool bHandRopeNeedsInit = true;
	bool bWarnedMissingLeftHandSocket = false;

	/** 0 = dangling, 1 = full overhead orbit. */
	float HeldSwingBlend = 0.0f;
	float HeldUnrollElapsed = 0.0f;
	float HeldAccumulator = 0.0f;
	float HandRopeRestLength = 0.0f;
	FVector HeldLastRightHand = FVector::ZeroVector;
	FVector HeldLastLeftHand = FVector::ZeroVector;

	TArray<FVector> HeldPositions;
	TArray<FVector> HeldPrevious;
	TArray<FVector> HeldLastDisplay;
	TArray<FVector> HeldDisplayPoints;
	TArray<FVector> HeldPoseScratch;
	TArray<FVector> HandRopePositions;
	TArray<FVector> HandRopePrevious;

	void ResetRopeVisual();
	bool TryBeginTargetPull();
	void BeginTargetPull(AEnemyCharacter* Target);
	void UpdateTargetPull(float DeltaSeconds);
	void BeginRopeRetraction();
	ARopePullHandle* FindRopeHandleTarget(const FVector& ViewLocation, const FVector& ViewDirection, float MaxDistance) const;
	bool TryBeginHandlePull();
	void BeginHandlePull(ARopePullHandle* Handle);
	void UpdateHandlePull(float DeltaSeconds);
	void EndHandlePull(bool bStopMontage);
	void UpdateRopeRetraction(float DeltaSeconds);
	AActor* GetTargetingActor() const;
	void InitializeRopeSimulation(const FVector& Direction, const FVector& AimLocation, bool bHasAimLocation);
	void SimulateRopeStep(float StepSeconds);
	void SolveRopeConstraints();
	void ResolveParticleCollisions();
	void UpdateRopeVisual();
	void TickRopeLifecycle(float DeltaSeconds);
	void UpdateHeldRope(float DeltaSeconds);
	void InitializeHeldRope(const FVector& RightHand);
	void InitializeHandRope(const FVector& RightHand, const FVector& LeftHand);
	void StepHeldSwingRope(float StepSeconds, const FVector& Anchor, bool bBlendingOut);
	void StepHandRope(float StepSeconds, const FVector& RightHand, const FVector& LeftHand);
	void ComputeSwingPose(int32 SegmentCount, TArray<FVector>& OutPoints) const;
	void RenderHeldSwingRope();
	void RenderHandRope();
	void HideHandRope();
	void HideSwingRopeComponents();
	bool GetLeftHandRopeLocation(FVector& OutLocation);
	float GetHeldRopeDangleLength() const;
	bool ResolveThrowDirection(FVector& OutDirection, FVector& OutAimLocation, AEnemyCharacter*& OutTarget, ARopePullHandle*& OutHandle) const;
};
