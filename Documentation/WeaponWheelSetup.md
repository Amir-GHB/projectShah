# Weapon Wheel Setup

A lightweight hold-to-open weapon selection wheel. The C++ widget classes do not create visual assets; build the widget Blueprints and add item widgets manually.

## Widget Blueprints

1. Create `WBP_WeaponWheel`, parent class `UWeaponWheelWidget`.
2. Its root can be a Canvas Panel. Add a Canvas Panel named exactly `WheelCanvas` to contain the selection items.
3. Create one or more Widget Blueprints parented to `UWeaponWheelItemWidget` (for example `WBP_WeaponWheelItem`). Add a Button named `SelectButton`, plus your icon/label design inside it.
4. Place these item widget instances directly inside `WheelCanvas`. Set each item's `WeaponType` enum value in its child widget instance. Only the items you manually add are included.
5. The wheel arranges the direct child weapon-item widgets into a circle at runtime. Exposed settings: `Radius`, `StartingAngleDegrees`, optional `AngleSpacingDegrees` (0 means equal spacing based on child count), and `bRotateItemsTangentially`.

The wheel canvas should have enough space around its center for the chosen radius and item dimensions. Item positions are set relative to its center anchors. No collision/overlap solver is included, so tune the radius and widget sizes visually.

## Character/input setup

1. Assign `WBP_WeaponWheel` to `WeaponWheelWidgetClass` on your character Blueprint.
2. Create/assign an Enhanced Input Action for the wheel hold (typically a digital action).
3. Assign it to `WeaponWheelAction` on the character Blueprint and bind it in the mapping context to the desired hold key/button.
4. The action's Started event shows the wheel. Completed or Canceled hides it. Clicking an item calls `CombatComponent::EquipWeapon` with that item's enum and closes the wheel.
5. Equip requests go through the existing combat component weapon-switch flow, including its normal montage/swap handling.

The existing `NextWeaponAction` cycling input remains unchanged.

## Notes

- Item widget `WeaponType` is the enum selector; the C++ widget forwards its selection.
- Wheel layout is demo-oriented and intentionally simple. The wheel does not filter entries based on weapon classes configured in the CombatComponent; make sure each manually added item represents a weapon configured in the character's weapon map.
- Unreal compile and PIE testing are still required.
