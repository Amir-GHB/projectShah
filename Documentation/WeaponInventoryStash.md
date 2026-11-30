# Player Weapon Inventory and Horse Stash

## Storage rules
- Player inventory stores at most one Bow and up to two distinct melee weapon types: Sword, Spear, BullHeadHammer.
- Duplicate weapon types are rejected.
- Rope is always available and is never stored.
- Horse stash has no capacity limit but accepts each supported weapon type only once.
- Unarmed and CustomWeapon are excluded from both storage containers.

## Runtime UI
- `UWeaponInventoryItemWidget` represents one weapon. It displays the weapon icon when configured on the spawned weapon actor, otherwise its name, and supports drag detection.
- `UWeaponInventoryContainerWidget` is the reusable drop target. Its default layout is a ScrollBox containing a WrapBox, so items flow across rows before wrapping. This is a flow layout, not a cell/grid inventory.
- `UPlayerInventoryWidget` shows the player's stored weapons.
- `UHorseWeaponStashWidget` opens the player inventory and nearby horse stash side by side. Drag from player to horse to deposit, or horse to player to withdraw.
- A container only accepts drops from the opposite storage. The access component performs all capacity, duplicate, equipped-weapon, mounted-state, and ownership checks. Rejected drops leave the source item in place.
- Inventory and stash changes broadcast through the access component so both visible containers refresh automatically.

## Input and widget setup
1. Assign an Enhanced Input Action to `PlayerInventoryAction` on the player character. Pressing it toggles the player inventory while on foot.
2. Assign an Enhanced Input Action to `HorseStashInteractAction`. Pressing it near an eligible horse toggles the combined player-inventory/horse-stash screen.
3. Optionally assign Widget Blueprints to `PlayerInventoryWidgetClass` and `HorseStashWidgetClass` to customize appearance. The native base widgets have functional default layouts, so the class fields may be left unset.
4. To customize a container, create a Widget Blueprint based on `WeaponInventoryContainerWidget`, place a WrapBox named `ItemsWrapBox`, and set `ItemWidgetClass` to a Widget Blueprint based on `WeaponInventoryItemWidget`. If no WrapBox is provided, the native container creates a ScrollBox + WrapBox automatically.
5. For a custom item layout, add optional named widgets `WeaponIconImage` and `WeaponNameText` to the item Widget Blueprint. The native item widget creates a simple icon/name layout when no designer tree is supplied.
6. For a custom player inventory screen, place a `WeaponInventoryContainerWidget` named `PlayerInventoryContainer`. For a custom horse stash screen, place two containers named `PlayerInventoryContainer` and `HorseStashContainer`.
7. Keep the container's `ItemWidgetClass` configured on its Widget Blueprint if you want a custom item visual. The native base item widget is used when it is unset.

## Weapon holsters and combat
- `UCombatComponent` listens to `UWeaponInventoryComponent::OnInventoryChanged`. Only weapons present in the inventory list (plus the always-available Rope) remain visible on the player's holster sockets. Weapons moved to the horse stash are hidden from the player's holsters.
- Equipping a weapon attaches it to the hand. When switching away, the inventory-driven refresh restores it to the player holster only if it belongs to the player inventory.
- Horse holster meshes remain driven by the horse's `UHorseWeaponStashComponent.Weapons` list and its `HolsterVisuals` mapping. A horse-stashed weapon's horse holster mesh hides while that weapon is drawn and returns when another weapon is selected.
- Configure matching weapon classes in `CombatComponent.WeaponClasses`. Storage entries do not spawn weapon actors.
- Configure `HolsterVisuals` on each horse stash component with mesh, skeletal-mesh socket, and relative transform. No asset paths or socket names are assumed by C++.

## Interaction behavior
- On foot, the player inventory action opens only the player inventory.
- On foot, the horse stash interaction opens both containers together when an eligible horse is within `InteractionRadius`.
- The same player inventory container is used in both screens, so the drag/drop behavior is identical.
- The stash screen cannot be opened while mounted. Horse-sourced weapons remain mounted-only.
- If the rider requests a dismount while a horse-sourced weapon is equipped, the existing safe-dismount flow requests a swap to a carried weapon or Rope first.

## Validation checklist
- [ ] Open and close the player inventory using the configured input action.
- [ ] Verify the player inventory shows only stored weapon types, not Rope.
- [ ] Open a horse stash and verify both containers are visible side by side.
- [ ] Drag a player weapon to the horse container; verify the item moves and the horse holster appears.
- [ ] Drag a horse weapon to the player container; verify capacity and uniqueness rules are enforced.
- [ ] Attempt to deposit the currently equipped weapon; verify the drop is rejected and the item remains.
- [ ] Verify items flow across rows and the ScrollBox scrolls when content exceeds its height.
- [ ] Verify the player's holster visuals update from the inventory component list after transfers.
- [ ] Mount and verify the weapon wheel still exposes horse weapons with the horse-source indicator.
- [ ] Equip a horse weapon; verify its horse holster mesh hides and returns after switching away.
- [ ] Verify the stash interaction does nothing outside the configured radius.

This source change has not been compiled or PIE-tested in Unreal. Run a full editor build and the checklist above before treating the integration as production-ready.
