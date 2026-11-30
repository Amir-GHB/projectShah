# Player Weapon Inventory and Horse Stash

## Rules
- Player inventory stores at most one Bow and up to two distinct melee weapon types: Sword, Spear, BullHeadHammer.
- Duplicate weapon types are rejected.
- Rope is always available and is never stored.
- Horse stash has no capacity limit but accepts each supported weapon type only once.
- Unarmed and CustomWeapon are excluded from both storage containers.

## C++ integration
- `ACombatCharacterBase` owns `UWeaponInventoryComponent` and `UHorseWeaponAccessComponent`.
- Every `AHorseCharacter` owns `UHorseWeaponStashComponent`.
- `UHorseWeaponAccessComponent::RefreshNearbyHorse` finds the nearest horse within its configurable interaction radius, or binds to the currently mounted horse.
- Transfer functions validate storage rules. The currently equipped weapon cannot be transferred to the horse.
- `UCombatComponent::EquipWeapon` and `SwitchToNextWeapon` reject weapons outside the current access set.
- Mounted access combines carried weapons, horse-stashed weapons, and Rope. The wheel filters unavailable entries and can show a horse-source label.

## Blueprint setup
1. Add the supported weapon types to the player's `WeaponInventoryComponent.Weapons` defaults. Do not add Rope.
2. Assign a Horse Stash interaction Input Action to `HorseStashInteractAction` on the player character.
3. Create a Widget Blueprint based on `HorseWeaponStashWidget`, assign it to `HorseStashWidgetClass`, and build the two lists using `OnStashDataChanged(PlayerWeapons, HorseWeapons)`.
4. Bind the UI's transfer buttons to `MovePlayerWeaponToHorse` and `MoveHorseWeaponToPlayer`. Handle `OnTransferRejected` for full/invalid transfers. Bind a close button to `CloseStash`.
5. Add wheel item widgets for supported weapon types. Add an optional TextBlock named `HorseSourceLabel` to each item widget and style it as the small horse-source badge.
6. Configure `HolsterVisuals` on each horse stash component. Each entry maps one weapon type to a static mesh, horse skeletal-mesh socket, and relative transform. The mesh hides when that stashed weapon is drawn and returns when another weapon is selected or the rider dismounts.

## Interaction behavior
- On foot, press the configured stash interaction action within `InteractionRadius` to open the transfer widget for the nearest eligible horse.
- The widget's transfer API refuses interaction while mounted.
- While mounted, the weapon wheel exposes the horse's stash weapons and labels horse-sourced types.
- If the rider requests a dismount while a horse-sourced weapon is equipped, the system requests a swap to the first carried weapon (or Rope) and leaves the rider mounted. Request dismount again after the swap completes.
- If no valid fallback weapon is spawned, dismount remains blocked rather than leaving a horse weapon active on foot.

## Important setup notes
- Configure matching weapon classes in `CombatComponent.WeaponClasses`; storage entries do not spawn weapon actors.
- Holster meshes are presentation assets and must be assigned in the horse Blueprint. The component does not guess asset paths or socket names.
- Drag-and-drop is intentionally left to the Widget Blueprint. The C++ widget base exposes simple transfer methods and refresh/rejection events.

## Validation checklist
- [ ] Seed inventory with two different melee types and one Bow; verify a third melee and duplicate types are rejected.
- [ ] Verify Rope remains available with an empty inventory.
- [ ] Transfer a carried weapon to the nearest horse; verify it disappears from the player list and appears in horse list/holster.
- [ ] Attempt to transfer the currently equipped weapon; verify rejection.
- [ ] Transfer a horse weapon back; verify inventory capacity and uniqueness checks.
- [ ] Mount and verify the wheel includes horse weapons with source badges.
- [ ] Equip a horse weapon; verify its holster mesh hides. Switch away; verify it returns.
- [ ] Request dismount with a horse weapon equipped; verify a fallback swap occurs first and the rider remains mounted until a second dismount request.
- [ ] Verify the stash interaction does nothing outside the configured radius.

This change has not been compiled or PIE-tested in Unreal. Run a full editor build and the checklist above before treating the integration as production-ready.
