// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "climb/ClimbRouteTypes.h"
#include "ClimbRuntimeComponent.generated.h"

class AClimbRouteActor;
class ACharacter;

/** Runtime state exposed for animation and future gameplay-system coordination. */
UENUM(BlueprintType)
enum class EClimbRuntimeState : uint8
{
    Inactive,
    /** A climb movement animation is playing; movement is gated by its notify window. */
    Entering,
    Attached,
    MovingAlongSection,
    ExecutingTraversal,
    /** Descending from a ledge and catching the next authored node. */
    DroppingToCatch
};

/** High-level movement action currently being performed by the climbing system. */
UENUM(BlueprintType)
enum class EClimbMovementType : uint8
{
    None,
    Enter,
    Smooth,
    Jump,
    Mantle,
    Exit,
    Leave
};

/** Animation hand used for alternating movement variants. */
UENUM(BlueprintType)
enum class EClimbHandSide : uint8
{
    Right,
    Left
};

/**
 * Single animation-facing snapshot.
 * Direction is a normalized projection of world displacement onto the
 * character's world-space right axis (X) and global up axis (Y).
 */
USTRUCT(BlueprintType)
struct FClimbAnimationState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Climbing|Animation")
    EClimbMovementType MovementType = EClimbMovementType::None;

    UPROPERTY(BlueprintReadOnly, Category="Climbing|Animation")
    EClimbHandSide HandSide = EClimbHandSide::Right;

    UPROPERTY(BlueprintReadOnly, Category="Climbing|Animation")
    FVector2D Direction = FVector2D::ZeroVector;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnClimbRuntimeStateChanged,
    EClimbRuntimeState, PreviousState,
    EClimbRuntimeState, NewState);

/**
 * Runtime traversal for the new AClimbRouteActor graph.
 *
 * This component deliberately does not depend on the legacy AClimbRoute or
 * spline-based navigation. Add it to an ACharacter (or a derived character),
 * call SetClimbInput from the owning input layer, and call StartClimbing /
 * StopClimbing from gameplay input.
 */
UCLASS(ClassGroup=(Traversal), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UClimbRuntimeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UClimbRuntimeComponent();

    /** Attach to the closest usable authored node within MaxAttachDistance. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Runtime")
    bool StartClimbing();

    /** Leave the route and restore the character's previous movement mode. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Runtime")
    void StopClimbing(bool bRestoreMovementMode = true);

    /** Called by a climb movement animation notify state when its movement window opens. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Animation")
    void BeginAnimationMovementWindow(float WindowDuration);

    /** Called by a climb movement animation notify state when its movement window closes. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Animation")
    void EndAnimationMovementWindow();

    /** Surface-relative input: X = left/right, Y = up/down. Values are clamped. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Runtime")
    void SetClimbInput(FVector2D Input);

    UFUNCTION(BlueprintPure, Category="Climbing|Runtime")
    bool IsClimbing() const { return RuntimeState != EClimbRuntimeState::Inactive; }

    UFUNCTION(BlueprintPure, Category="Climbing|Runtime")
    EClimbRuntimeState GetRuntimeState() const { return RuntimeState; }

    /**
     * Animation-facing state for the AnimBP. Direction is smoothed (it eases to zero when a move
     * finishes instead of snapping), and MovementType is held until that ease-out has finished.
     * Use this in the AnimBP.
     */
    UFUNCTION(BlueprintPure, Category="Climbing|Animation")
    FClimbAnimationState GetAnimationState() const { return SmoothedAnimationState; }

    /** The unsmoothed state exactly as the climb logic sets it (snaps to None / zero). */
    UFUNCTION(BlueprintPure, Category="Climbing|Animation")
    FClimbAnimationState GetRawAnimationState() const { return AnimationState; }

    UFUNCTION(BlueprintPure, Category="Climbing|Runtime")
    FGuid GetCurrentNodeId() const { return CurrentNodeId; }

    UFUNCTION(BlueprintPure, Category="Climbing|Runtime")
    AClimbRouteActor* GetCurrentRoute() const { return CurrentRoute.Get(); }

    /** Re-scan route actors, useful after routes are spawned dynamically. */
    UFUNCTION(BlueprintCallable, Category="Climbing|Runtime")
    void RefreshAvailableRoutes();

protected:
    virtual void BeginPlay() override;

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Runtime",
        meta=(ClampMin="1.0"))
    float MaxAttachDistance = 220.0f;

    /** Additional clearance between the character capsule and authored node frame. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Runtime",
        meta=(ClampMin="0.0"))
    float AttachmentClearance = 2.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Movement",
        meta=(ClampMin="1.0"))
    float ClimbSpeed = 180.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Movement",
        meta=(ClampMin="0.0"))
    float InputDirectionThreshold = 0.2f;

    /** Maximum outward bow while releasing a ledge and catching a lower node. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Movement",
        meta=(ClampMin="0.0"))
    float DropCatchOutwardDistance = 24.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Debug")
    bool bDrawRuntimeDebug = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient,
        Category="Climbing|Runtime")
    EClimbRuntimeState RuntimeState = EClimbRuntimeState::Inactive;

    /** Broadcast when traversal starts, ends, or changes between runtime phases. */
    UPROPERTY(BlueprintAssignable, Category="Climbing|Events")
    FOnClimbRuntimeStateChanged OnRuntimeStateChanged;
    
    /** Raw, unsmoothed state (drives climb logic). */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient,
        Category="Climbing|Animation")
    FClimbAnimationState AnimationState;

    /** Smoothed state for animation (same as GetAnimationState()). */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient,
        Category="Climbing|Animation")
    FClimbAnimationState SmoothedAnimationState;

    /** Interp speed of Direction while a move is running and its direction changes. Higher = snappier. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Animation",
        meta=(ClampMin="0.0"))
    float DirectionInterpSpeed = 12.0f;

    /** Interp speed of Direction back to (0,0) when a move ends. Lower = longer, softer blend-out. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Animation",
        meta=(ClampMin="0.0"))
    float DirectionReleaseInterpSpeed = 7.0f;

    /** When a move starts from rest, jump straight to its direction so the AnimBP picks the right clip immediately. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Animation")
    bool bSnapDirectionOnMoveStart = true;

    /** The held MovementType is released once |Direction| falls below this. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Animation",
        meta=(ClampMin="0.0"))
    float DirectionReleaseThreshold = 0.05f;

    /** Safety cap: the MovementType is never held longer than this after the raw state clears (seconds). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Climbing|Animation",
        meta=(ClampMin="0.0"))
    float MaxReleaseHoldTime = 0.6f;

private:
    struct FRuntimeConnection
    {
        TWeakObjectPtr<AClimbRouteActor> Route;
        FGuid TargetNodeId;
        EClimbTraversalType Type = EClimbTraversalType::ClimbTransition;
        bool bIsTraversalLink = false;
        float Duration = 0.0f;
        float ArcHeight = 0.0f;
        bool bDropCatch = false;
    };

    void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    bool FindClosestAttachNode(AClimbRouteActor*& OutRoute,
        FGuid& OutNodeId, FTransform& OutNodeTransform) const;
    bool GetCharacterLocationAtNode(AClimbRouteActor* Route,
        const FGuid& NodeId, FVector& OutLocation,
        FRotator& OutRotation) const;
    bool FindBestConnection(FRuntimeConnection& OutConnection) const;
    void BeginConnection(const FRuntimeConnection& Connection);
    void FinishConnection();
    void SetRuntimeState(EClimbRuntimeState NewState);
    FVector GetSurfaceUp(const FTransform& NodeTransform) const;
    FRotator GetClimbingRotation(const FTransform& NodeTransform) const;
    void SetAnimationState(EClimbMovementType MovementType,
        const FVector& WorldDisplacement, const FVector& WorldRightAxis);
    void ClearAnimationState();
    void UpdateSmoothedAnimationState(float DeltaTime);
    float SmoothedReleaseTime = 0.0f;
    EClimbHandSide NextAlternatingHand = EClimbHandSide::Right;

    TArray<TWeakObjectPtr<AClimbRouteActor>> AvailableRoutes;
    TWeakObjectPtr<AClimbRouteActor> CurrentRoute;
    FGuid CurrentNodeId;

    TWeakObjectPtr<AClimbRouteActor> TargetRoute;
    FGuid TargetNodeId;
    EClimbTraversalType ActiveTraversalType = EClimbTraversalType::ClimbTransition;
    
    FVector AnimationWorldRightAxis = FVector::RightVector;
    float AnimationStateRemainingTime = 0.0f;
    static constexpr float AnimationTransitionHoldTime = 0.20f;
    bool bActiveDropCatch = false;
    bool bActiveConnectionIsTraversalLink = false;
    float ActiveTraversalDuration = 0.0f;
    float ActiveTraversalArcHeight = 0.0f;
    float ActiveTraversalElapsed = 0.0f;
    FVector TraversalStartLocation = FVector::ZeroVector;
    FVector TraversalEndLocation = FVector::ZeroVector;
    bool bAnimationMovementWindowActive = false;
    float AnimationMovementWindowDuration = 0.0f;
    float AnimationMovementWindowElapsed = 0.0f;
    FRotator TraversalStartRotation = FRotator::ZeroRotator;
    FRotator TraversalEndRotation = FRotator::ZeroRotator;

    FVector2D ClimbInput = FVector2D::ZeroVector;
    TEnumAsByte<EMovementMode> PreviousMovementMode = MOVE_Walking;
};