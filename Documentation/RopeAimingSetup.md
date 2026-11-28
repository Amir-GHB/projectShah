# Rope Hold-to-Aim Setup

The rope now uses a hold-to-prepare flow. The rope's existing procedural overhead swing visualization is reused unchanged in its spline, hook, sag, trailing and mesh-orientation calculations. Only its timing model has changed: it can run continuously while the player is ready to throw.

## Input setup

In the `ACombatCharacterBase` child Blueprint defaults:

- Assign the existing right-mouse-button input action to `AimAction`.
- Keep the left-mouse-button input action assigned to `AttackAction`.

The same `AimAction` is forwarded to the horse pawn while mounted. Do not bind the aim action to `AttackAction` as well.

## Rope weapon animation settings

On the `AWeapon_Rope` Blueprint, assign:

- `EnterAimMontage`: character raises/prepares the rope.
- `ExitAimMontage`: returns from the ready stance without throwing.
- `ThrowMontage`: the actual throw animation.
- Optional mounted variants: `MountedEnterAimMontage`, `MountedExitAimMontage`, and `MountedThrowMontage`.

The mounted-specific montage is used when assigned; otherwise the regular montage is used. The old `CharacterSwingMontage` property remains only for compatibility with existing assets and is not used by the new player input flow.

All montages should use the character's normal combat montage slot and the same skeleton as the owning character.

## Animation Blueprint

The shared `UCombatAnimInstance` exposes `RopeActionState`:

- `None`: normal locomotion.
- `Entering`: enter montage is playing.
- `Ready`: transition into a dedicated looping rope-ready/swing state.
- `Throwing`: throw montage is playing.
- `Exiting`: exit montage is playing.

Create a looping state in the AnimBP for the ready/swing pose. Transition into it when `RopeActionState == Ready`, and return to locomotion whenever `RopeActionState != Ready` (including `Throwing`, `Exiting` and `None`). Enter, exit and throw animations are played as montages over the state machine, so they should not also be embedded in the ready loop.

## Throw release notify

Place the existing `Release Rope` notify in `ThrowMontage` at the exact frame when the rope leaves the character's hand. The notify validates that it came from the configured throw montage before deploying the rope simulation.

Do not place `Rope Swing Visual` notify states in the new ready loop or throw montage. The combat component starts the rope visual when the ready state begins and keeps it running until the release notify takes over.

## Tuning the existing rope swing visual

These properties are exposed on the rope weapon Blueprint:

- `SwingVisualTurns`: revolutions per second at full speed. This is the primary speed-matching control.
- `SwingVisualSpinUpDuration`: seconds to reach full angular speed.
- `SwingVisualSpinUpFraction`: preserves and tunes the original normalized acceleration window used by the radius/lift shaping.
- `SwingVisualDirection`: set to `1` or `-1` to reverse rotation.
- `SwingVisualRadius`: horizontal orbit radius.
- `SwingVisualStartRadiusFraction`: initial radius as a fraction of the full orbit radius.
- `SwingVisualRaiseFraction`: how quickly the orbit is lifted above the character.
- `SwingVisualOverheadClearance`: extra height above the capsule top, in centimeters.
- `SwingVisualTrailFraction`: maximum backward bow of the rope as a fraction of orbit radius.
- `SwingHookVerticalDrop`: vertical offset of the hook below the orbit plane.
- `SwingRopeSag`: amount of downward bow in the rope.
- `SwingVisualSegmentCount`: number of visible rope sections during the overhead swing.

Tune `SwingVisualTurns` against the cadence of the AnimBP's looping swing. The procedural visual still computes the orbit analytically and retains the existing overhead lift, radius expansion, rope trailing, sag reduction, spline rendering and hook alignment. The former `SwingHookMass`, `SwingHookSpringStrength`, `SwingHookDamping` and `SwingHookGravityScale` properties are legacy serialized settings and are deprecated because this analytic visual does not use a spring/physics hook simulation.

The current visualization remains hook-and-rope only. No hand-attached rope visualization has been added.

## Interruption behavior

Releasing aim before the throw starts plays the exit montage. Releasing aim after the throw has started does not cancel it. A hit reaction, stagger, death, finisher, weapon switch or component teardown cancels the pre-release state and stops its montage. If the release notify has already deployed the rope, interruption does not destroy or reset the in-flight rope simulation. If a throw has no selected target, starting aim again resets that unattached/missed rope visual and begins a fresh preparation sequence. Throws with a selected target, active target pull, or target-rope retraction are preserved.
