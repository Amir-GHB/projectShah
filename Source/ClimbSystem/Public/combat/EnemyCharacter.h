// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "combat/CombatTypes.h"
#include "EnemyCharacter.generated.h"

class UCombatComponent;
class UCombatPositioningComponent;
class UDamageHandlerComponent;
class UDamageReactionComponent;
class UMotionWarpingComponent;
class UEnemyRidingComponent;
class ACombatProjectile;
class UAnimMontage;
class UBehaviorTree;

/** Phases of the optional ragdoll used while the rope drags this enemy. */
enum class ERopeRagdollPhase : uint8
{
	None,
	Ragdolling,
	Recovering
};

UCLASS()
class CLIMBSYSTEM_API AEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UCombatComponent> CombatComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UCombatPositioningComponent> CombatPositioningComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UDamageHandlerComponent> DamageHandlerComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	TObjectPtr<UDamageReactionComponent> DamageReactionComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat|Motion Warping")
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Riding")
	TObjectPtr<UEnemyRidingComponent> EnemyRidingComponent;

	/** Allows this enemy to reserve a nearby horse, approach it and mount automatically. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Riding")
	bool bCanRide = false;

	/** True while the rope weapon temporarily owns this enemy's movement and animation. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Rope")
	bool bIsBeingRopePulled = false;

	/** Starts a temporary animation-free root pull toward Puller. */
	bool BeginRopePull(AActor* Puller, float PullSpeed, float StopDistance);
	void EndRopePull();

	/** World location the rope should be tied to: the ragdoll's attach bone while dragged, otherwise the upper body. */
	FVector GetRopeAttachLocation() const;

	/** True while the enemy is limp on the rope or getting back up afterwards. */
	UFUNCTION(BlueprintPure, Category = "Enemy|Rope|Ragdoll")
	bool IsRopeRagdolled() const { return RopeRagdollPhase != ERopeRagdollPhase::None; }

	// ------------------------------------------------------------------
	// Rope ragdoll. While pulled the enemy goes limp, is dragged by the bone
	// the rope is tied to, and plays a get-up montage when the pull ends.
	// ------------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	bool bUseRopeRagdoll = true;

	/** Bone the rope is tied to and the ragdoll is dragged by. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollAttachBone = FName("spine_02");

	/** Used (with head and both upper arms) to decide whether the enemy ended up face up or face down. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollPelvisBone = FName("pelvis");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollHeadBone = FName("head");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollLeftArmBone = FName("upperarm_l");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollRightArmBone = FName("upperarm_r");

	/** Collision profile applied to the mesh while it is a ragdoll. It should ignore Pawn so it does not shove the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll")
	FName RopeRagdollCollisionProfile = FName("Ragdoll");

	/** Scale applied to the rope's pull speed while ragdolled. A limp body cannot be dragged as fast as a sliding capsule. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float RopeRagdollPullSpeedScale = 0.75f;

	/** How hard the attach bone is steered toward the tow point, per second. Higher = tighter, more rigid drag. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.0"))
	float RopeRagdollPullGain = 8.0f;

	/** Hard cap on the horizontal speed given to the attach bone, in cm/s. Keeps the ragdoll stable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "100.0"))
	float RopeRagdollMaxSpeed = 1200.0f;

	/** Initial jerk toward the player when the rope catches, as a fraction of the pull speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float RopeRagdollInitialYank = 0.35f;

	/** The pull ends when the attach bone is this close (beyond the stop distance) to the puller, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.0"))
	float RopeRagdollArriveTolerance = 60.0f;

	/** If the body has not arrived this long after the tow point stopped (stuck on geometry), the pull ends anyway. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.0"))
	float RopeRagdollSettleTimeout = 0.75f;

	/** Absolute safety limit for a ragdolled pull. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll", meta = (ClampMin = "0.5"))
	float RopeRagdollMaxDuration = 6.0f;

	/** Get-up played when the enemy ends up lying face down (belly toward the ground). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up")
	TObjectPtr<UAnimMontage> RopeGetUpFromFrontMontage = nullptr;

	/** Get-up played when the enemy ends up lying face up (on its back). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up")
	TObjectPtr<UAnimMontage> RopeGetUpFromBackMontage = nullptr;

	/** Extra yaw applied to the actor before the get-up, if your get-up montages are authored facing another way. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up")
	float RopeGetUpYawOffset = 0.0f;

	/** Name under which the ragdoll pose is saved. Use the same name in the AnimBP Pose Snapshot node. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up")
	FName RopeRagdollSnapshotName = FName("RopeRagdollPose");

	/** Seconds over which the saved ragdoll pose fades into the get-up animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up", meta = (ClampMin = "0.01", ClampMax = "2.0"))
	float RopeGetUpSnapshotBlendTime = 0.25f;

	/** 1 right after the ragdoll ends, fading to 0. Drive the Pose Snapshot blend alpha in the AnimBP with this. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Rope|Ragdoll|Get Up")
	float RopeRagdollSnapshotBlend = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset = nullptr;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol")
	bool bEnablePatrol = true;
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol")
	TArray<TObjectPtr<AActor>> PatrolPoints;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol", meta = (ClampMin = "10.0"))
	float PatrolAcceptanceRadius = 80.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol", meta = (ClampMin = "0.0"))
	float PatrolWaitTime = 2.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol")
	bool bUseRandomPatrolWhenNoPoints = true;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Movement", meta = (ClampMin = "0.0"))
	float PatrolWalkSpeed = 250.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Movement", meta = (ClampMin = "0.0"))
	float PursuitWalkSpeed = 600.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol|Animation")
	TArray<TObjectPtr<UAnimMontage>> PatrolMontages;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol|Animation", meta = (ClampMin = "0.1"))
	float PatrolMontageMinInterval = 4.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol|Animation", meta = (ClampMin = "0.1"))
	float PatrolMontageMaxInterval = 9.0f;
		UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|AI")
	bool bIsInDamageReaction = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Patrol", meta = (ClampMin = "100.0"))
	float RandomPatrolRadius = 900.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Perception", meta = (ClampMin = "100.0"))
	float SightRadius = 1800.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Perception", meta = (ClampMin = "100.0"))
	float LoseSightRadius = 2200.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Perception", meta = (ClampMin = "1.0", ClampMax = "179.0"))
	float SightPeripheralAngle = 75.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Perception", meta = (ClampMin = "100.0"))
	float HearingRange = 1200.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat", meta = (ClampMin = "50.0"))
	float AttackRange = 220.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat", meta = (ClampMin = "0.05"))
	float AttackRetryInterval = 0.35f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Perception", meta = (ClampMin = "0.1"))
	float InvestigateDuration = 5.0f;

	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;
	virtual void PerformAICombatAction(AActor* Target);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeavyAttackChance = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat")
	TObjectPtr<UAnimMontage> HeavyAttackTelegraphMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat", meta = (ClampMin = "0.0"))
	float HeavyAttackTelegraphDuration = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Combat", meta = (ClampMin = "1", ClampMax = "2"))
	int32 MaxAttackersPerTarget = 2;

	bool TryAcquireAttackSlot(AActor* Target);
	void ReleaseAICombatSlot();
	void QueueAICombatAction(AActor* Target, bool bHeavyAttack);
	void CancelPendingAICombatAction();
	bool HasPendingAICombatAction() const { return PendingAICombatTarget.IsValid(); }

protected:
	UFUNCTION()
	void HandleAICombatAttackEnded();

	UFUNCTION()
	void HandleAICombatDamageTaken(float ActualDamage, AActor* InstigatorActor,
		const FDamageInfo& DamageInfo, const FHitResult& HitResult);

private:
	FTimerHandle HeavyAttackTelegraphTimer;
		TWeakObjectPtr<AActor> AttackSlotTarget;
	TWeakObjectPtr<AActor> PendingAICombatTarget;
	bool bPendingAIHeavyAttack = false;

	TWeakObjectPtr<AActor> RopePuller;
	float RopePullSpeed = 1200.0f;
	float RopePullStopDistance = 160.0f;
	float PreviousRopePullWalkSpeed = 0.0f;
	TEnumAsByte<EMovementMode> PreviousRopePullMovementMode = MOVE_Walking;
	uint8 PreviousRopePullCustomMovementMode = 0;
	bool bPreviousRopePullPauseAnims = false;
	bool bWasRopePullBrainPaused = false;

	// ---- Rope ragdoll state ----
	ERopeRagdollPhase RopeRagdollPhase = ERopeRagdollPhase::None;
	bool bRopeTowArrived = false;
	float RopeTowArrivedTime = 0.0f;
	float RopeRagdollStartTime = 0.0f;
	float RopeRecoveryStartTime = 0.0f;
	FVector RopeTowLastLocation = FVector::ZeroVector;
	TWeakObjectPtr<UAnimMontage> ActiveRopeGetUpMontage;

	// Captured at BeginPlay so the mesh can be put back exactly where it belongs.
	FName DefaultMeshCollisionProfile = NAME_None;
	FVector DefaultMeshRelativeLocation = FVector::ZeroVector;
	FRotator DefaultMeshRelativeRotation = FRotator::ZeroRotator;

	bool BeginRopeRagdoll(AActor* Puller);
	void UpdateRopeRagdollDrive(float DeltaSeconds);
	void BeginRopeRecovery();
	void UpdateRopeRecovery();
	void FinishRopeRecovery(bool bResumeAI);
	void OnRopeGetUpMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	FVector GetRopeBoneLocation(FName BoneName, const FVector& Fallback) const;

	void ReleaseQueuedAICombatAction();
};

/** Defensive melee archetype that guards and attempts timed parries through CombatComponent. */
UCLASS()
class CLIMBSYSTEM_API AGuardEnemyCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	void UpdateDefensiveCombat(AActor* Target);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Defense", meta = (ClampMin = "50.0"))
	float GuardEngageRange = 340.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Defense", meta = (ClampMin = "0.05"))
	float ParryAttemptInterval = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|AI|Defense", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ParryAttemptChance = 0.7f;

private:
	double NextParryAttemptTime = 0.0;
};

UCLASS()
class CLIMBSYSTEM_API AMagicEnemyCharacter : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	virtual void PerformAICombatAction(AActor* Target) override;
	UFUNCTION(BlueprintCallable, Category = "Enemy|Magic")
	void ReleaseMagicProjectile();
	void CancelPendingMagicAttack();
	bool HasPendingMagicAttack() const { return PendingMagicTarget.IsValid(); }
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic|Animation")
	TObjectPtr<UAnimMontage> MagicAttackMontage = nullptr;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic|Projectile")
	TSubclassOf<ACombatProjectile> MagicProjectileClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic|Projectile")
	FProjectileConfig MagicProjectileConfig;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic")
	FName ProjectileSpawnSocket = FName("hand_r");
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic")
	FVector ProjectileSpawnOffset = FVector(35.0f, 0.0f, 20.0f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic", meta = (ClampMin = "0.1"))
	float MagicAttackCooldown = 1.8f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Magic|Projectile", meta = (ClampMin = "0.0"))
	float MagicProjectileFallbackDelay = 0.0f;
private:
	FTimerHandle MagicProjectileFallbackTimer;
	TWeakObjectPtr<AActor> PendingMagicTarget;
	float NextMagicAttackTime = 0.0f;
};

UCLASS()
class CLIMBSYSTEM_API ABowEnemyCharacter : public AEnemyCharacter
{
	GENERATED_BODY()
public:
	virtual void PerformAICombatAction(AActor* Target) override;
	void CancelPendingBowAttack();
	bool HasPendingBowAttack() const { return PendingBowTarget.IsValid(); }
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Bow", meta = (ClampMin = "0.05"))
	float BowDrawDuration = 0.8f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Bow", meta = (ClampMin = "0.1"))
	float BowAttackCooldown = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Bow|Movement", meta = (ClampMin = "1.0"))
	float PreferredCombatDistanceMultiplier = 3.0f;
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void ReleaseBowShot();
	FTimerHandle BowReleaseTimer;
	TWeakObjectPtr<AActor> PendingBowTarget;
	double NextBowAttackTime = 0.0;
};
