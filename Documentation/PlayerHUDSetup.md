# Player HUD Setup

The basic player HUD is a UMG widget backed by `UCombatPlayerHUDWidget`. It displays the current health value as a progress bar and the equipped weapon's icon.

## 1. Create the widget Blueprint

1. Create a Widget Blueprint named `WBP_PlayerHUD`.
2. Set its parent class to `CombatPlayerHUDWidget`.
3. Add a `Progress Bar` named exactly `HealthBar`.
4. Optionally add a `Text Block` named exactly `HealthText` to show the numeric health value.
5. Add an `Image` named exactly `WeaponIcon`.
6. Arrange and style the elements for the demo HUD. The health bar fills from 0 to 100 percent, and the icon is hidden when the equipped weapon has no icon assigned.

The three widget names are bound by the C++ base class. The numeric text is optional.

## 2. Assign the HUD to the player character

On the player character Blueprint derived from `ACombatCharacterBase`, set:

- `PlayerHUDWidgetClass` = `WBP_PlayerHUD`

The character creates the widget for its local player controller, binds it to its `DamageHandlerComponent` and `CombatComponent`, and adds it to the player screen. It is removed when the character ends play.

The HUD listens to `OnHealthChanged` and `OnWeaponSwitched`, so it updates on damage, healing, and completed weapon changes without polling every frame.

## 3. Assign weapon icons

On each weapon Blueprint derived from `AWeaponBase`, set its `WeaponIcon` texture under **Weapon | UI**.

Assign a square or near-square transparent texture for each weapon. The HUD reads the icon from the currently equipped weapon. No central icon map or per-weapon UI Blueprint logic is needed.

## 4. Health bar behavior

The bar uses `CurrentHealth / MaxHealth`, clamped to 0..1. If `HealthText` exists, it displays rounded current and maximum health values.

The existing world-space diagnostic health bars remain available for AI/enemy debugging. They are suppressed for player-controlled actors to avoid duplicating the screen-space player HUD.
