# Base Character Climbing Integration

## Integration

The shared `ACombatCharacterBase` owns a `UClimbRuntimeComponent` subobject. The character class only forwards input and exposes the component; route discovery, attachment, traversal timing, movement-mode ownership, and animation state remain inside the climbing component.

This is an intentional replacement boundary. A future climbing implementation can replace `UClimbRuntimeComponent` behind the same small character-facing calls:

- `StartClimbing()`
- `StopClimbing()`
- `IsClimbing()`
- `SetClimbInput(FVector2D)`
- `GetAnimationState()`

Avoid adding route traversal or node-selection logic to `ACombatCharacterBase`.

## Player setup

1. Open the player character Blueprint derived from `ACombatCharacterBase`.
2. Assign an Enhanced Input Action to the new **Climb Action** property.
3. Add that action to the character's existing **Default Mapping Context** and choose the desired key.
4. Keep the existing 2D **Move Action** mapping. While climbing, its X/Y values are forwarded as surface-relative left/right and up/down input.
5. Place and configure `AClimbRouteActor` instances in the level. The runtime component discovers them at BeginPlay.
6. Ensure the character AnimBP uses `UCombatAnimInstance` or reads the component directly.

**Controls**
- Climb Action: attach to the nearest valid authored start node, or detach when already climbing.
- Move Action: navigate between connected route nodes.
- Jump Action: detach safely and restore the previous movement mode.

## Animation

`UCombatAnimInstance` now exposes:

- `bIsClimbing`
- `ClimbRuntimeState`
- `ClimbMovementType`
- `ClimbHandSide`
- `ClimbDirection`

Use these values to drive the climbing state machine / blend spaces in the AnimBP. Add the existing **Climb Animation Movement Window** notify state to the authored enter, traversal, and exit animations. The notify window remains responsible for matching character movement to the animation timing.

## Compatibility and action arbitration

- Normal character movement is unchanged when not climbing.
- Move input is redirected to the climbing component only while it is active; Completed/Canceled input clears climb input.
- Jump detaches rather than invoking a normal jump while movement mode is disabled.
- Climbing is rejected while mounted, incapacitated, guarding, performing a rope action, or in a non-idle combat state.
- Attacks, guard, parry, weapon switching, interactions, and mounting are blocked while climbing.
- Combat state transitions such as stagger, attack, finisher, or death stop climbing so combat / damage reactions regain movement control.
- The legacy spline-based `UClimbingComponent` remains untouched and is not automatically instantiated. Existing legacy Blueprints are therefore not silently migrated.

## Scope

This integration uses the newer authored `AClimbRouteActor` graph and `UClimbRuntimeComponent`. It does not change route authoring, route data, animation assets, or input mapping assets. The Climb Action must be assigned in the character Blueprint and mapped in the existing Enhanced Input Mapping Context.
