// Copyright Epic Games, Inc. All Rights Reserved.

#include "climb/ClimbRuntimeComponent.h"

#include "climb/ClimbRouteActor.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RotationMatrix.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UClimbRuntimeComponent::UClimbRuntimeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UClimbRuntimeComponent::BeginPlay()
{
    Super::BeginPlay();
    RefreshAvailableRoutes();
}

void UClimbRuntimeComponent::RefreshAvailableRoutes()
{
    AvailableRoutes.Reset();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    for (TActorIterator<AClimbRouteActor> It(World); It; ++It)
    {
        if (IsValid(*It))
        {
            AvailableRoutes.Add(*It);
        }
    }
}

bool UClimbRuntimeComponent::StartClimbing()
{
    if (IsClimbing())
    {
        return true;
    }

    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character) || !Character->GetCharacterMovement())
    {
        return false;
    }

    AClimbRouteActor* Route = nullptr;
    FGuid NodeId;
    FTransform NodeTransform;
    if (!FindClosestAttachNode(Route, NodeId, NodeTransform))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("Climbing: no usable authored node within %.1f units."), MaxAttachDistance);
        return false;
    }

    UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
    PreviousMovementMode = Movement->MovementMode;
    Movement->StopMovementImmediately();
    Movement->SetMovementMode(MOVE_None);

    FVector TargetLocation;
    FRotator TargetRotation;
    if (!GetCharacterLocationAtNode(Route, NodeId, TargetLocation, TargetRotation))
    {
        Movement->SetMovementMode(PreviousMovementMode.GetValue());
        return false;
    }

    NextAlternatingHand = EClimbHandSide::Right;
    CurrentRoute = Route;
    CurrentNodeId = NodeId;
    TargetRoute.Reset();
    TargetNodeId.Invalidate();
    ClimbInput = FVector2D::ZeroVector;

    // Entrance movement is deliberately held until the animation's movement
    // notify state opens its window. The notify duration defines the travel time.
    TraversalStartLocation = Character->GetActorLocation();
    TraversalEndLocation = TargetLocation;
    TraversalStartRotation = Character->GetActorRotation();
    TraversalEndRotation = TargetRotation;
    bAnimationMovementWindowActive = false;
    AnimationMovementWindowDuration = 0.0f;
    AnimationMovementWindowElapsed = 0.0f;

    SetAnimationState(EClimbMovementType::Enter,
        TargetLocation - Character->GetActorLocation(),
        Character->GetActorRightVector());
    SetRuntimeState(EClimbRuntimeState::Entering);

    UE_LOG(LogTemp, Log, TEXT("Climbing: attached to route '%s', node %s."),
        *GetNameSafe(Route), *NodeId.ToString());
    return true;
}

void UClimbRuntimeComponent::StopClimbing(const bool bRestoreMovementMode)
{
    if (!IsClimbing())
    {
        return;
    }

    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (bRestoreMovementMode && IsValid(Character))
    {
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
            EMovementMode RestoreMode = PreviousMovementMode.GetValue();
            if (RestoreMode == MOVE_None)
            {
                RestoreMode = MOVE_Walking;
            }
            Movement->SetMovementMode(RestoreMode);
        }
    }

    // A ledge top-out is an Exit animation, not a generic detach.
    // Preserve it after movement mode is restored; manual detach uses Leave.
    if (AnimationState.MovementType == EClimbMovementType::Exit)
    {
        AnimationStateRemainingTime = AnimationTransitionHoldTime;
    }
    else
    {
        SetAnimationState(EClimbMovementType::Leave, FVector::ZeroVector,
            Character ? Character->GetActorRightVector() : FVector::RightVector);
    }
    SetRuntimeState(EClimbRuntimeState::Inactive);
    bActiveDropCatch = false;
    bAnimationMovementWindowActive = false;
    AnimationMovementWindowDuration = 0.0f;
    AnimationMovementWindowElapsed = 0.0f;
    CurrentRoute.Reset();
    CurrentNodeId.Invalidate();
    TargetRoute.Reset();
    TargetNodeId.Invalidate();
    ClimbInput = FVector2D::ZeroVector;
    ActiveTraversalElapsed = 0.0f;
    ActiveTraversalDuration = 0.0f;
}

void UClimbRuntimeComponent::BeginAnimationMovementWindow(const float WindowDuration)
{
    const bool bCanOpenWindow =
        RuntimeState == EClimbRuntimeState::Entering
        || RuntimeState == EClimbRuntimeState::MovingAlongSection
        || RuntimeState == EClimbRuntimeState::ExecutingTraversal
        || RuntimeState == EClimbRuntimeState::DroppingToCatch;
    if (!bCanOpenWindow)
    {
        return;
    }

    bAnimationMovementWindowActive = true;
    AnimationMovementWindowDuration = FMath::Max(WindowDuration, KINDA_SMALL_NUMBER);
    AnimationMovementWindowElapsed = 0.0f;
}

void UClimbRuntimeComponent::EndAnimationMovementWindow()
{
    if (!bAnimationMovementWindowActive)
    {
        return;
    }

    const bool bWasEntering = RuntimeState == EClimbRuntimeState::Entering;
    const bool bWasTraversing =
        RuntimeState == EClimbRuntimeState::MovingAlongSection
        || RuntimeState == EClimbRuntimeState::ExecutingTraversal
        || RuntimeState == EClimbRuntimeState::DroppingToCatch;
    if (!bWasEntering && !bWasTraversing)
    {
        bAnimationMovementWindowActive = false;
        AnimationMovementWindowDuration = 0.0f;
        AnimationMovementWindowElapsed = 0.0f;
        return;
    }

    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (IsValid(Character))
    {
        const float RemainingDistance = FVector::Distance(
            Character->GetActorLocation(), TraversalEndLocation);
        if (RemainingDistance > 10.0f)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("Climbing movement notify ended %.1f units from its target; "
                    "adjust the notify window or easing duration."),
                RemainingDistance);
        }

        // The notify boundary is the authored arrival time. Correct any small
        // timing/tick-order discrepancy so the character lands exactly on target.
        Character->SetActorLocationAndRotation(TraversalEndLocation,
            TraversalEndRotation, false, nullptr, ETeleportType::TeleportPhysics);
    }

    bAnimationMovementWindowActive = false;
    AnimationMovementWindowDuration = 0.0f;
    AnimationMovementWindowElapsed = 0.0f;

    if (bWasEntering)
    {
        AnimationStateRemainingTime = AnimationTransitionHoldTime;
        SetRuntimeState(EClimbRuntimeState::Attached);
    }
    else
    {
        FinishConnection();
    }
}

void UClimbRuntimeComponent::SetClimbInput(const FVector2D Input)
{
    ClimbInput = Input.GetClampedToMaxSize(1.0f);
}

bool UClimbRuntimeComponent::FindClosestAttachNode(
    AClimbRouteActor*& OutRoute,
    FGuid& OutNodeId,
    FTransform& OutNodeTransform) const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character))
    {
        return false;
    }

    float BestDistanceSquared = FMath::Square(MaxAttachDistance);
    bool bFoundNode = false;

    for (const TWeakObjectPtr<AClimbRouteActor>& RoutePtr : AvailableRoutes)
    {
        AClimbRouteActor* Route = RoutePtr.Get();
        if (!IsValid(Route))
        {
            continue;
        }

        for (const FClimbRouteNode& Node : Route->Nodes)
        {
            if (!Node.bCanStartTraversal || Node.Type == EClimbRouteNodeType::Exit)
            {
                continue;
            }

            FTransform NodeTransform;
            FVector CandidateLocation;
            FRotator CandidateRotation;
            if (!Route->GetNodeWorldTransform(Node.NodeId, NodeTransform)
                || !GetCharacterLocationAtNode(Route, Node.NodeId,
                    CandidateLocation, CandidateRotation))
            {
                continue;
            }

            const float DistanceSquared = FVector::DistSquared(
                Character->GetActorLocation(), CandidateLocation);
            if (DistanceSquared < BestDistanceSquared)
            {
                BestDistanceSquared = DistanceSquared;
                OutRoute = Route;
                OutNodeId = Node.NodeId;
                OutNodeTransform = NodeTransform;
                bFoundNode = true;
            }
        }
    }

    return bFoundNode;
}

bool UClimbRuntimeComponent::GetCharacterLocationAtNode(
    AClimbRouteActor* Route,
    const FGuid& NodeId,
    FVector& OutLocation,
    FRotator& OutRotation) const
{
    if (!IsValid(Route))
    {
        return false;
    }

    FTransform NodeTransform;
    if (!Route->GetNodeWorldTransform(NodeId, NodeTransform))
    {
        return false;
    }

    const FClimbRouteNode* Node = Route->FindNode(NodeId);
    if (!Node)
    {
        return false;
    }

    float CapsuleRadius = 42.0f;
    float CapsuleHalfHeight = 96.0f;
    if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
        {
            CapsuleRadius = Capsule->GetScaledCapsuleRadius();
            CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        }
    }

    const FVector OutwardNormal = NodeTransform.GetUnitAxis(EAxis::X).GetSafeNormal();
    if (Node->Type == EClimbRouteNodeType::Exit)
    {
        // Exit nodes are authored on upward-facing, approximately horizontal surfaces.
        // GetNodeWorldTransform already includes SurfaceOffset, so recover the surface
        // contact point before placing the capsule upright on top of it.
        const FVector SurfacePoint = NodeTransform.GetLocation()
            - OutwardNormal * Node->SurfaceOffset;
        OutLocation = SurfacePoint + FVector::UpVector * CapsuleHalfHeight;

        FVector Forward = FVector::VectorPlaneProject(
            NodeTransform.GetUnitAxis(EAxis::Z), FVector::UpVector).GetSafeNormal();
        if (Forward.IsNearlyZero())
        {
            if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
            {
                Forward = FVector::VectorPlaneProject(
                    Character->GetActorForwardVector(), FVector::UpVector).GetSafeNormal();
            }
        }
        if (Forward.IsNearlyZero())
        {
            Forward = FVector::ForwardVector;
        }
        OutRotation = FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector).Rotator();
        return true;
    }

    OutLocation = NodeTransform.GetLocation()
        + OutwardNormal * (CapsuleRadius + AttachmentClearance);
    OutRotation = GetClimbingRotation(NodeTransform);
    return true;
}

FVector UClimbRuntimeComponent::GetSurfaceUp(const FTransform& NodeTransform) const
{
    const FVector OutwardNormal = NodeTransform.GetUnitAxis(EAxis::X).GetSafeNormal();
    FVector Up = FVector::VectorPlaneProject(
        NodeTransform.GetUnitAxis(EAxis::Z), OutwardNormal).GetSafeNormal();

    if (Up.IsNearlyZero())
    {
        Up = FVector::VectorPlaneProject(FVector::UpVector, OutwardNormal).GetSafeNormal();
    }
    if (Up.IsNearlyZero())
    {
        Up = FVector::VectorPlaneProject(FVector::RightVector, OutwardNormal).GetSafeNormal();
    }
    return Up;
}

FRotator UClimbRuntimeComponent::GetClimbingRotation(const FTransform& NodeTransform) const
{
    const FVector OutwardNormal = NodeTransform.GetUnitAxis(EAxis::X).GetSafeNormal();
    const FVector Forward = -OutwardNormal;
    FVector Up = GetSurfaceUp(NodeTransform);

    if (Forward.IsNearlyZero())
    {
        return GetOwner() ? GetOwner()->GetActorRotation() : FRotator::ZeroRotator;
    }
    if (Up.IsNearlyZero())
    {
        Up = FVector::UpVector;
    }

    return FRotationMatrix::MakeFromXZ(Forward, Up).Rotator();
}

bool UClimbRuntimeComponent::FindBestConnection(FRuntimeConnection& OutConnection) const
{
    AClimbRouteActor* Route = CurrentRoute.Get();
    if (!IsValid(Route) || !CurrentNodeId.IsValid() || ClimbInput.IsNearlyZero())
    {
        return false;
    }

    FTransform CurrentTransform;
    if (!Route->GetNodeWorldTransform(CurrentNodeId, CurrentTransform))
    {
        return false;
    }

    const FVector OutwardNormal = CurrentTransform.GetUnitAxis(EAxis::X).GetSafeNormal();
    const FVector SurfaceUp = GetSurfaceUp(CurrentTransform);
    const FVector Forward = -OutwardNormal;
    const FVector SurfaceRight = FVector::CrossProduct(SurfaceUp, Forward).GetSafeNormal();
    FVector DesiredDirection = SurfaceUp * ClimbInput.Y + SurfaceRight * ClimbInput.X;
    DesiredDirection = FVector::VectorPlaneProject(DesiredDirection, OutwardNormal).GetSafeNormal();

    if (DesiredDirection.IsNearlyZero())
    {
        return false;
    }

    float BestScore = InputDirectionThreshold;
    bool bFound = false;

    const auto ConsiderCandidate = [&](AClimbRouteActor* CandidateRoute,
        const FGuid& CandidateNodeId, const EClimbTraversalType Type,
        const bool bIsTraversalLink, const float Duration, const float ArcHeight)
    {
        if (!IsValid(CandidateRoute) || !CandidateNodeId.IsValid()
            || (CandidateRoute == Route && CandidateNodeId == CurrentNodeId))
        {
            return;
        }

        const FClimbRouteNode* CandidateNode = CandidateRoute->FindNode(CandidateNodeId);
        if (!CandidateNode || !CandidateNode->bCanEndTraversal)
        {
            return;
        }

        FTransform CandidateTransform;
        if (!CandidateRoute->GetNodeWorldTransform(CandidateNodeId, CandidateTransform))
        {
            return;
        }

        const FVector Delta = CandidateTransform.GetLocation()
            - CurrentTransform.GetLocation();
        const FVector Direction = FVector::VectorPlaneProject(
            Delta, OutwardNormal).GetSafeNormal();
        if (Direction.IsNearlyZero())
        {
            return;
        }

        const float Score = FVector::DotProduct(DesiredDirection, Direction);
        if (Score > BestScore)
        {
            BestScore = Score;
            OutConnection.Route = CandidateRoute;
            OutConnection.TargetNodeId = CandidateNodeId;
            OutConnection.Type = Type;
            OutConnection.bIsTraversalLink = bIsTraversalLink;
            OutConnection.Duration = Duration;
            OutConnection.ArcHeight = ArcHeight;
            const bool bDescending = FVector::DotProduct(
                Delta.GetSafeNormal(), SurfaceUp) < -0.55f;
            OutConnection.bDropCatch = Type == EClimbTraversalType::Drop
                || (!bIsTraversalLink && bDescending);
            bFound = true;
        }
    };

    for (const FClimbRouteSection& Section : Route->Sections)
    {
        if (Section.StartNodeId == CurrentNodeId)
        {
            ConsiderCandidate(Route, Section.EndNodeId,
                EClimbTraversalType::ClimbTransition, false, 0.0f, 0.0f);
        }
        if (Section.bBidirectional && Section.EndNodeId == CurrentNodeId)
        {
            ConsiderCandidate(Route, Section.StartNodeId,
                EClimbTraversalType::ClimbTransition, false, 0.0f, 0.0f);
        }
    }

    for (const FClimbRouteTraversalLink& Link : Route->TraversalLinks)
    {
        if (Link.FromNodeId == CurrentNodeId)
        {
            ConsiderCandidate(Route, Link.ToNodeId, Link.Type, true,
                FMath::Max(Link.Duration, 0.05f), Link.ArcHeight);
        }
        if (Link.bBidirectional && Link.ToNodeId == CurrentNodeId)
        {
            ConsiderCandidate(Route, Link.FromNodeId, Link.Type, true,
                FMath::Max(Link.Duration, 0.05f), Link.ArcHeight);
        }
    }

    return bFound;
}

void UClimbRuntimeComponent::BeginConnection(const FRuntimeConnection& Connection)
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    AClimbRouteActor* DestinationRoute = Connection.Route.Get();
    if (!IsValid(Character) || !IsValid(DestinationRoute))
    {
        return;
    }

    FVector DestinationLocation;
    FRotator DestinationRotation;
    if (!GetCharacterLocationAtNode(DestinationRoute, Connection.TargetNodeId,
        DestinationLocation, DestinationRotation))
    {
        return;
    }

    TraversalStartLocation = Character->GetActorLocation();
    TraversalEndLocation = DestinationLocation;
    TraversalStartRotation = Character->GetActorRotation();

    // Preserve the character's facing direction when climbing onto an exit.
    const FClimbRouteNode* DestinationNode =
        DestinationRoute->FindNode(Connection.TargetNodeId);

    TraversalEndRotation =
        (DestinationNode && DestinationNode->Type == EClimbRouteNodeType::Exit)
            ? TraversalStartRotation
            : DestinationRotation;

    TargetRoute = DestinationRoute;
    TargetNodeId = Connection.TargetNodeId;
    ActiveTraversalType = Connection.Type;
    bActiveConnectionIsTraversalLink = Connection.bIsTraversalLink;
    bActiveDropCatch = Connection.bDropCatch;
    ActiveTraversalArcHeight = Connection.ArcHeight;

    FTransform SourceTransform;
    FTransform DestinationTransform;
    if (CurrentRoute.IsValid())
    {
        CurrentRoute->GetNodeWorldTransform(CurrentNodeId, SourceTransform);
    }
    DestinationRoute->GetNodeWorldTransform(Connection.TargetNodeId, DestinationTransform);
    const FClimbRouteNode* TempDestinationNode = DestinationRoute->FindNode(Connection.TargetNodeId);
    const EClimbMovementType MovementType =
        TempDestinationNode && TempDestinationNode->Type == EClimbRouteNodeType::Exit
            ? EClimbMovementType::Exit
            : (Connection.Type == EClimbTraversalType::Jump
                ? EClimbMovementType::Jump
                : (Connection.Type == EClimbTraversalType::Mantle
                    ? EClimbMovementType::Mantle
                    : EClimbMovementType::Smooth));
    const FVector WorldDisplacement = TraversalEndLocation - TraversalStartLocation;
    AnimationWorldRightAxis = Character->GetActorRightVector();
    SetAnimationState(MovementType, WorldDisplacement, AnimationWorldRightAxis);

    const float Distance = FVector::Distance(TraversalStartLocation, TraversalEndLocation);
    if (bActiveDropCatch)
    {
        ActiveTraversalDuration = FMath::Clamp(
            FMath::Sqrt(FMath::Max(Distance, 1.0f) / 980.0f) * 2.0f,
            0.28f, 0.75f);
    }
    else
    {
        ActiveTraversalDuration = Connection.bIsTraversalLink
            ? FMath::Max(Connection.Duration, 0.05f)
            : FMath::Max(Distance / FMath::Max(ClimbSpeed, 1.0f), 0.05f);
    }

    ActiveTraversalElapsed = 0.0f;
    SetRuntimeState(bActiveDropCatch
        ? EClimbRuntimeState::DroppingToCatch
        : (Connection.bIsTraversalLink
            ? EClimbRuntimeState::ExecutingTraversal
            : EClimbRuntimeState::MovingAlongSection));
}

void UClimbRuntimeComponent::FinishConnection()
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    AClimbRouteActor* DestinationRoute = TargetRoute.Get();
    const FClimbRouteNode* DestinationNode = IsValid(DestinationRoute)
        ? DestinationRoute->FindNode(TargetNodeId) : nullptr;

    if (!IsValid(Character) || !IsValid(DestinationRoute) || !DestinationNode)
    {
        StopClimbing();
        return;
    }

    FVector DestinationLocation;
    FRotator DestinationRotation;
    if (GetCharacterLocationAtNode(DestinationRoute, TargetNodeId,
    DestinationLocation, DestinationRotation))
    {
        if (DestinationNode->Type == EClimbRouteNodeType::Exit)
        {
            // Preserve the rotation established during the exit animation.
            Character->SetActorLocation(DestinationLocation, false, nullptr,
                ETeleportType::TeleportPhysics);
        }
        else
        {
            Character->SetActorLocationAndRotation(DestinationLocation,
                DestinationRotation, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }

    if (DestinationNode->Type == EClimbRouteNodeType::Exit)
    {
        // Reaching an exit node returns control to ordinary character movement.
        StopClimbing();
        return;
    }

    CurrentRoute = DestinationRoute;
    CurrentNodeId = TargetNodeId;
    TargetRoute.Reset();
    TargetNodeId.Invalidate();
    ActiveTraversalElapsed = 0.0f;
    ActiveTraversalDuration = 0.0f;
    ActiveTraversalArcHeight = 0.0f;
    bActiveDropCatch = false;
    ClearAnimationState();
    SetRuntimeState(EClimbRuntimeState::Attached);
}

void UClimbRuntimeComponent::SetAnimationState(
    const EClimbMovementType MovementType,
    const FVector& WorldDisplacement,
    const FVector& WorldRightAxis)
{
    AnimationState.MovementType = MovementType;
    // Alternation is animation-only and applies to the Smooth and Mantle
    // families. Other traversal types retain the current hand selection.
    if (MovementType == EClimbMovementType::Smooth
        || MovementType == EClimbMovementType::Mantle)
    {
        AnimationState.HandSide = NextAlternatingHand;
        NextAlternatingHand = NextAlternatingHand == EClimbHandSide::Right
            ? EClimbHandSide::Left : EClimbHandSide::Right;
    }
    else
    {
        AnimationState.HandSide = NextAlternatingHand;
    }
    AnimationWorldRightAxis = WorldRightAxis.GetSafeNormal();
    if (AnimationWorldRightAxis.IsNearlyZero())
    {
        AnimationWorldRightAxis = FVector::RightVector;
    }

    const FVector Direction3D = WorldDisplacement.GetSafeNormal();
    AnimationState.Direction = FVector2D(
        FVector::DotProduct(Direction3D, AnimationWorldRightAxis),
        FVector::DotProduct(Direction3D, FVector::UpVector));
    AnimationState.Direction = AnimationState.Direction.GetClampedToMaxSize(1.0f);

    AnimationStateRemainingTime =
        (MovementType == EClimbMovementType::Enter
            || MovementType == EClimbMovementType::Leave)
        ? AnimationTransitionHoldTime : 0.0f;
}

void UClimbRuntimeComponent::ClearAnimationState()
{
    AnimationState.MovementType = EClimbMovementType::None;
    AnimationState.Direction = FVector2D::ZeroVector;
    AnimationStateRemainingTime = 0.0f;
}

void UClimbRuntimeComponent::UpdateSmoothedAnimationState(const float DeltaTime)
{
    FClimbAnimationState& Out = SmoothedAnimationState;

    if (AnimationState.MovementType != EClimbMovementType::None)
    {
        // A move is active: follow the raw state.
        const bool bStartingFromRest = Out.MovementType == EClimbMovementType::None;
        Out.MovementType = AnimationState.MovementType;
        Out.HandSide = AnimationState.HandSide;
        SmoothedReleaseTime = 0.0f;

        if (bStartingFromRest && bSnapDirectionOnMoveStart)
        {
            Out.Direction = AnimationState.Direction;
        }
        else
        {
            Out.Direction = FMath::Vector2DInterpTo(
                Out.Direction, AnimationState.Direction, DeltaTime, DirectionInterpSpeed);
        }
        return;
    }

    // Raw state has cleared. Ease the direction to zero and keep the last MovementType
    // alive until it gets there, so the AnimBP blends out instead of cutting to idle.
    if (Out.MovementType == EClimbMovementType::None)
    {
        Out.Direction = FVector2D::ZeroVector;
        return;
    }

    SmoothedReleaseTime += DeltaTime;

    // When the player is holding climb input and another traversal can follow,
    // shorten only this inter-move release. A doubled interp speed gives an
    // approximately half-duration exponential ease-out, while halving the
    // safety cap keeps the fallback consistent with that faster transition.
    const bool bPreparingConsecutiveMove =
        RuntimeState == EClimbRuntimeState::Attached && !ClimbInput.IsNearlyZero();
    const float ReleaseSpeed = DirectionReleaseInterpSpeed
        * (bPreparingConsecutiveMove ? 2.0f : 1.0f);
    const float ReleaseTimeLimit = MaxReleaseHoldTime
        * (bPreparingConsecutiveMove ? 0.5f : 1.0f);

    Out.Direction = FMath::Vector2DInterpTo(
        Out.Direction, FVector2D::ZeroVector, DeltaTime, ReleaseSpeed);

    if (Out.Direction.Size() <= DirectionReleaseThreshold || SmoothedReleaseTime >= ReleaseTimeLimit)
    {
        Out.MovementType = EClimbMovementType::None;
        Out.Direction = FVector2D::ZeroVector;
        SmoothedReleaseTime = 0.0f;
    }
}

void UClimbRuntimeComponent::SetRuntimeState(const EClimbRuntimeState NewState)
{
    if (RuntimeState == NewState)
    {
        return;
    }

    const EClimbRuntimeState PreviousState = RuntimeState;
    RuntimeState = NewState;
    OnRuntimeStateChanged.Broadcast(PreviousState, NewState);
}

void UClimbRuntimeComponent::TickComponent(
    const float DeltaTime,
    const ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    UpdateSmoothedAnimationState(DeltaTime);

    // Keep the Enter animation state alive through its anticipation and
    // movement window. Start the short transition hold only after NotifyEnd.
    if (AnimationStateRemainingTime > 0.0f
        && RuntimeState != EClimbRuntimeState::Entering)
    {
        AnimationStateRemainingTime = FMath::Max(
            0.0f, AnimationStateRemainingTime - DeltaTime);
        if (AnimationStateRemainingTime <= 0.0f)
        {
            ClearAnimationState();
        }
    }

    if (!IsClimbing())
    {
        return;
    }

    ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!IsValid(Character) || !CurrentRoute.IsValid())
    {
        StopClimbing();
        return;
    }

    const bool bIsEntering = RuntimeState == EClimbRuntimeState::Entering;
    const bool bIsTraversing =
        RuntimeState == EClimbRuntimeState::MovingAlongSection
        || RuntimeState == EClimbRuntimeState::ExecutingTraversal
        || RuntimeState == EClimbRuntimeState::DroppingToCatch;

    if (bIsEntering || bIsTraversing)
    {
        if (bIsTraversing && (!TargetRoute.IsValid() || !TargetNodeId.IsValid()))
        {
            StopClimbing();
            return;
        }

        // Every authored movement animation owns its travel timing through the
        // same notify state. Before NotifyBegin, the character holds its start pose.
        if (!bAnimationMovementWindowActive)
        {
            return;
        }

        AnimationMovementWindowElapsed += DeltaTime;
        const float WindowAlpha = FMath::Clamp(
            AnimationMovementWindowElapsed
                / FMath::Max(AnimationMovementWindowDuration, KINDA_SMALL_NUMBER),
            0.0f, 1.0f);
        const float Alpha = FMath::InterpEaseInOut(0.0f, 1.0f, WindowAlpha, 2.0f);

        FVector Location = FMath::Lerp(
            TraversalStartLocation, TraversalEndLocation, Alpha);

        if (bIsTraversing && bActiveDropCatch)
        {
            // Preserve the authored release/fall/catch profile, driven by the
            // eased notify progress so it still settles at the destination.
            float MovementAlpha = Alpha;
            if (Alpha < 0.12f)
            {
                MovementAlpha = 0.02f * (Alpha / 0.12f);
            }
            else if (Alpha < 0.78f)
            {
                const float FallAlpha = (Alpha - 0.12f) / 0.66f;
                MovementAlpha = 0.02f + 0.88f * FallAlpha * FallAlpha;
            }
            else
            {
                const float CatchAlpha = (Alpha - 0.78f) / 0.22f;
                MovementAlpha = 0.90f + 0.10f * (1.0f - FMath::Square(1.0f - CatchAlpha));
            }

            Location = FMath::Lerp(
                TraversalStartLocation, TraversalEndLocation, MovementAlpha);

            FTransform SourceTransform;
            if (CurrentRoute.IsValid()
                && CurrentRoute->GetNodeWorldTransform(CurrentNodeId, SourceTransform))
            {
                const FVector OutwardNormal =
                    SourceTransform.GetUnitAxis(EAxis::X).GetSafeNormal();
                Location += OutwardNormal * FMath::Sin(Alpha * PI)
                    * DropCatchOutwardDistance;
            }
        }
        else if (bIsTraversing && bActiveConnectionIsTraversalLink
            && ActiveTraversalType == EClimbTraversalType::Jump)
        {
            Location.Z += FMath::Sin(Alpha * PI) * ActiveTraversalArcHeight;
        }

        const FQuat Rotation = FQuat::Slerp(
            TraversalStartRotation.Quaternion(),
            TraversalEndRotation.Quaternion(), Alpha);
        Character->SetActorLocationAndRotation(Location, Rotation, false, nullptr,
            ETeleportType::TeleportPhysics);

        if (bDrawRuntimeDebug)
        {
            DrawDebugLine(GetWorld(), TraversalStartLocation, TraversalEndLocation,
                bIsEntering ? FColor::Green
                    : (RuntimeState == EClimbRuntimeState::ExecutingTraversal
                        ? FColor::Orange
                        : (RuntimeState == EClimbRuntimeState::DroppingToCatch
                            ? FColor::Yellow : FColor::Cyan)),
                false, 0.0f, 0, 2.0f);
        }
        return;
    }

    if (RuntimeState == EClimbRuntimeState::Attached)
    {
        if (ClimbInput.IsNearlyZero())
        {
            return;
        }

        // Do not start the next traversal while the previous movement's
        // animation is still blending out. Keeping this gate here allows the
        // direction to reach zero and MovementType to return to None even
        // when the player keeps the climb input held. The next move can then
        // publish its own MovementType and alternating HandSide as a distinct
        // animation selection instead of overwriting the previous move's tail.
        if (SmoothedAnimationState.MovementType != EClimbMovementType::None
            || !SmoothedAnimationState.Direction.IsNearlyZero())
        {
            return;
        }

        FRuntimeConnection Connection;
        if (FindBestConnection(Connection))
        {
            BeginConnection(Connection);
        }
        return;
    }


}