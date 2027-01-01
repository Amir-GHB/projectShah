# Enemy Horse Riding and Mounted Rider Combat

## Enable riding per enemy

Each `AEnemyCharacter` has an **Enemy | Riding | bCanRide** property. It is disabled by default. Enable it on the enemy Blueprint or placed instance that should mount.

The enemy's `UEnemyRidingComponent` automatically:
- Searches for the nearest available `AHorseCharacter` within `HorseSearchRadius`.
- Atomically reserves the horse before pathing toward a mount point.
- Approaches the selected side and plays the optional left/right mount montage.
- Interpolates to the configured horse rider socket/offset and attaches the enemy.
- Releases the reservation if the horse becomes unavailable, pathing fails, the reservation times out, the enemy dies, or the component ends.

The reservation is exclusive during the approach, not just after mounting. Player mounting uses the same horse reservation, so an AI and player cannot claim the same horse concurrently.

Tune `HorseSearchRadius`, `MountStartDistance`, `MountTransitionDuration`, `HorseReservationTimeout`, `MountedWalkSpeed`, and `MountedTurnRate` on the EnemyRidingComponent. Assign `MountLeftMontage`, `MountRightMontage`, and `MountRearMontage` where suitable animations exist. A missing montage does not prevent mounting.

## Horse setup

The horse must be an `AHorseCharacter`. Set `RiderAttachSocketName` to a valid socket on the horse skeletal mesh. If the socket is missing, the rider attaches to the horse actor root as a fallback.

No separate AI controller or AI possession is required for the horse. The enemy remains possessed by its existing `AEnemyAIController`; mounted movement is forwarded to the horse by `UEnemyRidingComponent`. This preserves the enemy's existing Behavior Tree and combat target ownership.

## Mounted combat

Mounted enemies continue using the existing `UCombatComponent` and `BTTask_EnemyEngageTarget`:
- Against foot enemies, the horse approaches to the normal melee attack range and the weapon's configured mounted attack combo/individual montages are selected.
- Against mounted opponents, the horse approaches the opponent's near side and the attack uses the weapon's left/right mounted montage set.
- A foot attacker uses `MountedTargetAttackMontage` when attacking a mounted rider. This applies to both the player and enemy AI.
- Player and AI mounted attackers use the existing side-specific mounted montage fields (`MountedLeftAttackComboMontage`, `MountedRightAttackComboMontage`, and their individual-montage equivalents) according to the target's side.

Assign `MountedTargetAttackMontage` on each melee weapon that should have a dedicated foot-to-rider attack. Assign the side-specific mounted attack montages on weapons used by mounted attackers. Missing rider-target montages fall back to the ordinary configured attack path.

The rider capsule is disabled while mounted. Weapon hit resolution already maps a hit on a ridden horse back to its current rider, and player target acquisition now performs the same mapping so mounted riders can be selected and locked. `UCombatAnimInstance` reads the enemy riding state and uses the horse velocity for rider locomotion speed, so the enemy rider AnimBP should continue using its existing `RidingState`, `MountDirection`, and `GroundSpeed` variables.

## AI considerations

Enable `bCanRide` on melee enemy archetypes intended to use mounted melee combat. Ranged archetypes should remain unmounted unless their mounted ranged behavior and animations are configured separately. The AI pauses its Behavior Tree only while approaching a reserved horse, then resumes it after mounting or reservation cancellation.
