# Horse Threat Awareness Setup

`UHorseThreatAwarenessComponent` is automatically created by `AHorseCharacter`. It detects nearby actors and plays the configured alert montage once per tagged actor.

## Configure a threat

1. Select the enemy (or another actor) Blueprint.
2. In **Actor > Tags**, add `Threat.Horse` (or another tag name).
3. On the horse Blueprint, select **Threat Awareness Component**.
4. Set **Detection Radius** and add the same tag name to **Threat Actor Tags**.
5. Assign **Alert Montage**. It is played on the horse's skeletal mesh.

An actor needs at least one matching Actor Tag. The component uses Unreal Actor Tags (`FName`), not the Gameplay Tags plugin.

## Behaviour

- Detection uses a sphere overlap and does not tick.
- Actors already inside the radius when play begins are checked too.
- Each actor triggers the alert only once, even if it leaves and re-enters the radius.
- The component stores weak actor references, so it does not keep destroyed threats alive.
- `ClearAlertHistory()` can be called from Blueprint if a level/gameplay reset should allow previously seen actors to trigger another alert.
- `OnThreatDetected` is a Blueprint-assignable event for optional audio, VFX, or additional reactions.

The component currently plays the montage whenever a new threat is detected. If several distinct threats enter in quick succession, the montage may be restarted for each one. Compile and test in UE 5.8, and tune the montage blend-in/out and detection sphere collision setup for the horse mesh and enemy collision.
