# Searching Eye System (UE 5.8)

## Overview

The system consists of:
- `ASearchingEye`: sweeps its eye through a configurable horizontal arc, checks the local player against a vision cone, performs a Visibility-channel line trace, and updates a replaceable cone visualization.
- `USearchingEyeExposureComponent`: added automatically to `ACombatCharacterBase`; temporarily disables character movement and applies damage through the existing `UDamageHandlerComponent` pipeline.

## Add an eye

1. Compile the C++ project.
2. Place an `ASearchingEye` actor in the hall, or create a Blueprint child of it.
3. Assign the actual eye mesh to `EyeMesh` (the default sphere is only a placeholder).
4. Set the actor's rotation so its local +X axis points toward the center of its sweep.
5. Tune Scan Half Angle, Scan Speed Degrees Per Second, Endpoint Pause Duration, Vision Range, Vision Half Angle Degrees, and Detection Time.
6. Tune Capture Duration, Damage Per Tick, and Damage Interval.

## Temporary vision visualization

The actor includes a cone mesh using the engine's basic cone. Assign a translucent, unlit material to `Vision Material`. Recommended material setup:

- Material Domain: Surface
- Blend Mode: Translucent
- Shading Model: Unlit
- Vector parameter: `Tint`
- Scalar parameter: `Opacity`
- Scalar parameter: `DetectionAlpha`

The material is optional. If it is not assigned, the vision volume stays hidden while detection still works. The cone is driven by the same range, angle, pivot rotation, and detection progress used by gameplay. It transitions from Search Tint toward Detection Tint as the player is being detected.

The cone is a temporary stand-in and can later be replaced by a Niagara system or a custom volumetric material without changing detection logic.

## Cover and collision

Columns and other cover must block the `Visibility` trace channel. The trace targets the player's upper torso. A clear trace is considered visible; if the trace hits the player, that is also considered visible. Columns and other cover must block Visibility. If a column blocks that trace, detection progress resets immediately.

## Gameplay behavior

- Detection only advances while the local player remains inside the cone and has clear line of sight.
- Leaving the cone or breaking line of sight resets the detection buildup.
- After the detection delay, the player is caught once for that exposure.
- While caught, movement is disabled and damage pulses are applied through `UDamageHandlerComponent`.
- At the end of Capture Duration, damage stops and the previous character movement mode is restored.
- The eye can catch the player again after the player first leaves its visible area and then re-enters.

## Notes

- This first implementation targets local player index 0.
- The system uses the existing combat damage handler; no separate health system is introduced.
- No compile or PIE test has been performed as part of this source change.
