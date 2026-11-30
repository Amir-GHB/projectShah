// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CombatTypes.h"
#include "CombatPlayerHUDWidget.generated.h"

class ACombatCharacterBase;
class AWeaponBase;
class UCombatComponent;
class UDamageHandlerComponent;
class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;
class UWeaponInventoryContainerWidget;
class UHorseWeaponAccessComponent;

/**
 * Lightweight player HUD: current health and the equipped weapon icon.
 * Create a Widget Blueprint derived from this class and add optional named
 * widgets: HealthBar (ProgressBar), HealthText (TextBlock), WeaponIcon (Image).
 */
UCLASS(Blueprintable)
class CLIMBSYSTEM_API UCombatPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void BindToPlayer(ACombatCharacterBase* Character);

	UFUNCTION(BlueprintCallable, Category = "Inventory|UI")
	void BindInventoryAccess(UHorseWeaponAccessComponent* Access);

	UFUNCTION(BlueprintCallable, Category = "Inventory|UI")
	void OpenPlayerInventory();

	UFUNCTION(BlueprintCallable, Category = "Inventory|UI")
	void OpenHorseStash();

	UFUNCTION(BlueprintCallable, Category = "Inventory|UI")
	void CloseInventoryOverlay();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthBar = nullptr;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HealthText = nullptr;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> WeaponIcon = nullptr;

	/** Designer-created overlay containing both inventory panels. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InventoryOverlay = nullptr;

	/** Designer-created player inventory container, inside the overlay. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWeaponInventoryContainerWidget> PlayerInventoryContainer = nullptr;

	/** Designer-created horse stash container, inside the overlay. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWeaponInventoryContainerWidget> HorseStashContainer = nullptr;

private:
	TWeakObjectPtr<ACombatCharacterBase> BoundCharacter;
	TWeakObjectPtr<UHorseWeaponAccessComponent> BoundInventoryAccess;
	bool bInventoryOverlayOpen = false;
	TWeakObjectPtr<UDamageHandlerComponent> BoundDamageHandler;
	TWeakObjectPtr<UCombatComponent> BoundCombatComponent;

	void UnbindFromPlayer();

	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float MaxHealth);

	UFUNCTION()
	void HandleWeaponSwitched(EWeaponType NewWeaponType, AWeaponBase* NewWeapon);

	void RefreshHealth();
	void RefreshWeaponIcon();
};
