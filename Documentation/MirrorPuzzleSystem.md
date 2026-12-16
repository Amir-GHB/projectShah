# Linked Mirror and Light Reflection Puzzle

This system lives in `combat/Puzzles` and is independent of the combat, climbing, riding, and rope systems.

## Actors

- `AMirrorPuzzleLightSource` owns the puzzle root, light origin, authored first-mirror reference, final target, validation pass, beam segment pool, and completion event.
- `AMirrorPuzzleMirror` owns its mesh, incoming/outgoing beam-point arrows, authored next-mirror reference, required transform, tolerances, movement limits, and discrete rotation settings.

The controller follows only `FirstMirror -> NextMirror -> ...`. It does not search for mirrors, trace light, or simulate physical reflection.

## Coordinate space and repositioning

`RequiredLocation` and `RequiredRotation` are relative to the light source actor's `PuzzleRoot` component. The light source's `FinalTargetLocation` uses the same coordinate space.

For the whole puzzle to move as one assembly, attach each mirror actor beneath the light source actor (or beneath an actor that is itself attached beneath the light source's PuzzleRoot). The light source, mirrors, beam points, and location-based final target will then retain their relative arrangement.

Each mirror captures its initial puzzle-space transform when the controller initializes the linked chain. Its movement API clamps the total displacement from that initial position to `MaxTranslationDistance` (100 cm by default).

## Mirror controls

Call these functions from Blueprint input or another interaction system:

- `MoveMirror(LocalInput, DistanceCm)`: moves along enabled `TranslationAxes` in puzzle-root local space and clamps total displacement.
- `RotateMirrorSteps(StepCount)`: applies discrete increments using `RotationAxis` and `RotationStepDegrees`. Defaults are 12 steps and 30 degrees.
- `ResetMirrorTransform()`: restores the captured initial transform.
- `NotifyPuzzleOfTransformChange()`: call this after external Blueprint/C++ calls to `SetActorLocation`, `SetActorRotation`, or other direct transform edits. The provided movement and rotation functions call it automatically.

Mirrors do not run Tick-based validation. Transform changes notify the controller, which evaluates the chain once.

## Validation and beam behavior

The controller validates mirrors in sequence:

1. If a mirror's location is outside its tolerance, the beam is drawn from the previous beam origin toward that mirror's required world location. The path is divided into segments whose opacity fades toward zero. Validation stops there.
2. If location is correct but rotation is outside tolerance, the beam reaches the mirror's actual incoming point, crosses to its outgoing point, then continues along `IncorrectOutgoingDirectionLocal` transformed by the mirror's actual rotation. This preview fades at its end. Validation stops there.
3. If both transforms are correct, the beam connects to the mirror's incoming point and the next chain link is evaluated from its outgoing point.
4. When the final mirror is correct, the beam connects to the configured final target and `OnPuzzleCompleted` broadcasts once on the transition into the completed state.

A missing `FirstMirror` or missing actor final target (when `bUseFinalTargetActor` is enabled) leaves the puzzle incomplete. A circular chain is detected with a visited set and safely stops without completing.

## Beam mesh setup

Assign a beam mesh to `BeamMesh`. Its local X axis must run along the length of the beam. The controller creates and reuses independent static-mesh components for each visible beam section. Collision and shadow casting are disabled.

The beam material should expose:
- A scalar parameter matching `BeamOpacityParameter` (default `Opacity`).
- Optionally, a vector parameter matching `BeamColorParameter` (default `BeamColor`).

Use a translucent or additive material if the opacity parameter is expected to fade the beam. `BeamActivationSpeed` controls the interpolation speed for segment activation/deactivation. Incorrect-position and incorrect-rotation previews are split into `FadeSegmentCount` sections to create a progressive fade.

The beam presentation is separate from the transform validation logic. Replace the mesh/material presentation without changing the mirror-chain evaluation.

## Blueprint setup checklist

1. Create Blueprint children of `AMirrorPuzzleLightSource` and `AMirrorPuzzleMirror` if project-specific defaults are needed.
2. Place one light source and the required mirror actors.
3. Attach mirror actors beneath the light source actor in the Outliner so the assembly can be repositioned together.
4. Assign `FirstMirror` on the light source and configure each mirror's `NextMirror`. Leave `NextMirror` empty on the final mirror.
5. Set each mirror's `RequiredLocation` and `RequiredRotation` in puzzle-root local space.
6. Position each mirror's `IncomingBeamPoint` and `OutgoingBeamPoint` arrows on the reflective surface. Set `IncorrectOutgoingDirectionLocal` to the desired visible wrong-reflection direction when the mirror is misaligned.
7. Set the light source's `LightSourcePoint`, beam mesh/material, and either `FinalTarget` or `FinalTargetLocation`.
8. Bind `OnPuzzleCompleted` to the inscription or puzzle completion logic.
9. Connect player interaction input to `MoveMirror` and `RotateMirrorSteps`.

The controller's Tick updates only beam opacity interpolation. It does not reevaluate mirror transforms each frame.
