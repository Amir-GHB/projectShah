# Player Weapon Inventory and Horse Stash

## Storage rules
- Player inventory stores at most one Bow and up to two distinct melee weapon types: Sword, Spear, BullHeadHammer.
- Duplicate weapon types are rejected.
- Rope is always available and is never stored.
- Horse stash has no capacity limit but accepts each supported weapon type only once.
- Unarmed and CustomWeapon are excluded from both storage containers.

## Runtime UI and Blueprint ownership
- Inventory UI is hosted inside `UCombatPlayerHUDWidget`. Separate runtime inventory and stash widgets are no longer created by the character.
- `UWeaponInventoryContainerWidget` populates a designer-created UniformGridPanel named `ItemsGrid` with exactly four columns. There is no ScrollBox or WrapBox. The container creates item widgets in row-major order and applies only inter-item padding.
- `UWeaponInventoryItemWidget` handles weapon data and drag/drop behavior. The item visual tree is defined in its Widget Blueprint using optional `WeaponIconImage` and `WeaponNameText` named controls.
- `UCombatPlayerHUDWidget` toggles its designer-defined `InventoryOverlay` and the two containers named `PlayerInventoryContainer` and `HorseStashContainer`. The HUD code handles visibility, data binding, cursor and input mode.
- When the player opens inventory, only the player container is visible. Interacting with a horse opens both containers in the same HUD overlay.
- Both container widgets use the same transfer rules and refresh through the access component.

## Blueprint setup
1. Create `WBP_WeaponInventoryItem` based on `UWeaponInventoryItemWidget`. Define its visual elements, including named `WeaponIconImage` (Image) and `WeaponNameText` (TextBlock) if used. Control each item's dimensions in this Blueprint, preferably with a root SizeBox or fixed-size layout panel. There is no hard-coded C++ item size. Blueprint defines the widget objects only; C++ supplies their data and drag behavior.
2. Create `WBP_WeaponInventoryContainer` based on `UWeaponInventoryContainerWidget`. Place a UniformGridPanel named `ItemsGrid` in the designer. Set its horizontal and vertical alignment/layout as desired. The C++ container adds items in four columns; no ScrollBox or WrapBox is needed. Set the container's `ItemWidgetClass` to `WBP_WeaponInventoryItem` in class defaults.
3. Create or update `WBP_PlayerHUD` based on `UCombatPlayerHUDWidget`. Keep existing HUD health/weapon icon controls. Add a widget named `InventoryOverlay` and inside it create the two containers named `PlayerInventoryContainer` and `HorseStashContainer`, both based on the container class. Assign each container's `ItemWidgetClass` in its Blueprint class defaults. The overlay should be collapsed by default; C++ also collapses it on construct.
4. Assign `WBP_PlayerHUD` to `PlayerHUDWidgetClass` on the character. The `PlayerInventoryAction` and `HorseStashInteractAction` Enhanced Input Actions remain configured on the character.
5. Do not create standalone inventory or horse-stash widget classes for this flow. Their runtime visibility and binding are controlled by the existing HUD and character C++.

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
- The stash screen cannot be opened while mounted. Horse-sourced weapons remain mounted-only. The weapon-wheel action is forwarded to the possessed horse and opens the rider's existing wheel using the horse's local player controller.
- If the rider requests a dismount while a horse-sourced weapon is equipped, the existing safe-dismount flow requests a swap to a carried weapon or Rope first.

## Validation checklist
- [ ] Open and close the player inventory using the configured input action.
- [ ] Verify the player inventory shows only stored weapon types, not Rope.
- [ ] Open a horse stash and verify both containers are visible side by side.
- [ ] Drag a player weapon to the horse container; verify the item moves and the horse holster appears.
- [ ] Drag a horse weapon to the player container; verify capacity and uniqueness rules are enforced.
- [ ] Attempt to deposit the currently equipped weapon; verify the drop is rejected and the item remains.
- [ ] Verify items are added left-to-right in rows of four and each item uses the dimensions defined by its own Blueprint layout.
- [ ] Verify the player's holster visuals update from the inventory component list after transfers.
- [ ] Mount and verify the weapon wheel opens while the horse is possessed and still exposes horse weapons with the horse-source indicator.
- [ ] Equip a horse weapon; verify its horse holster mesh hides and returns after switching away.
- [ ] Verify the stash interaction does nothing outside the configured radius.

This source change has not been compiled or PIE-tested in Unreal. Run a full editor build and the checklist above before treating the integration as production-ready.
