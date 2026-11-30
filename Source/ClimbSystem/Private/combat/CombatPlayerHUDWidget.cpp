// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#include "combat/CombatPlayerHUDWidget.h"

#include "combat/CombatCharacterBase.h"
#include "combat/CombatComponent.h"
#include "combat/DamageHandlerComponent.h"
#include "combat/WeaponBase.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "combat/WeaponInventoryContainerWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Components/Widget.h"
#include "GameFramework/PlayerController.h"

void UCombatPlayerHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshHealth();
	RefreshWeaponIcon();
	if (InventoryOverlay) InventoryOverlay->SetVisibility(ESlateVisibility::Collapsed);
}

void UCombatPlayerHUDWidget::BindToPlayer(ACombatCharacterBase* Character)
{
	UnbindFromPlayer();

	if (!IsValid(Character))
	{
		RefreshHealth();
		RefreshWeaponIcon();
		return;
	}

	BoundCharacter = Character;
	BoundDamageHandler = Character->DamageHandlerComponent;
	BoundCombatComponent = Character->CombatComponent;

	if (UDamageHandlerComponent* DamageHandler = BoundDamageHandler.Get())
	{
		DamageHandler->OnHealthChanged.AddDynamic(
			this, &UCombatPlayerHUDWidget::HandleHealthChanged);
	}
	if (UCombatComponent* Combat = BoundCombatComponent.Get())
	{
		Combat->OnWeaponSwitched.AddDynamic(
			this, &UCombatPlayerHUDWidget::HandleWeaponSwitched);
	}

	RefreshHealth();
	RefreshWeaponIcon();
}

void UCombatPlayerHUDWidget::BindInventoryAccess(UHorseWeaponAccessComponent* Access)
{
 BoundInventoryAccess=Access; if(PlayerInventoryContainer)PlayerInventoryContainer->BindAccessComponent(Access,false); if(HorseStashContainer)HorseStashContainer->BindAccessComponent(Access,true);
}
void UCombatPlayerHUDWidget::OpenPlayerInventory()
{
 if(!InventoryOverlay||!PlayerInventoryContainer)return; if(HorseStashContainer)HorseStashContainer->SetVisibility(ESlateVisibility::Collapsed); PlayerInventoryContainer->SetVisibility(ESlateVisibility::Visible); InventoryOverlay->SetVisibility(ESlateVisibility::Visible); bInventoryOverlayOpen=true;
 if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=true;FInputModeGameAndUI Mode;Mode.SetWidgetToFocus(TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);}
}
void UCombatPlayerHUDWidget::OpenHorseStash()
{
 if(!InventoryOverlay||!PlayerInventoryContainer||!HorseStashContainer)return;PlayerInventoryContainer->SetVisibility(ESlateVisibility::Visible);HorseStashContainer->SetVisibility(ESlateVisibility::Visible);InventoryOverlay->SetVisibility(ESlateVisibility::Visible);bInventoryOverlayOpen=true;
 if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=true;FInputModeGameAndUI Mode;Mode.SetWidgetToFocus(TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);}
}
void UCombatPlayerHUDWidget::CloseInventoryOverlay()
{
 if(InventoryOverlay)InventoryOverlay->SetVisibility(ESlateVisibility::Collapsed);bInventoryOverlayOpen=false;if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}
}

void UCombatPlayerHUDWidget::UnbindFromPlayer()
{
	if (UDamageHandlerComponent* DamageHandler = BoundDamageHandler.Get())
	{
		DamageHandler->OnHealthChanged.RemoveDynamic(
			this, &UCombatPlayerHUDWidget::HandleHealthChanged);
	}
	if (UCombatComponent* Combat = BoundCombatComponent.Get())
	{
		Combat->OnWeaponSwitched.RemoveDynamic(
			this, &UCombatPlayerHUDWidget::HandleWeaponSwitched);
	}

	BoundDamageHandler.Reset();
	BoundCombatComponent.Reset();
	BoundCharacter.Reset();
}

void UCombatPlayerHUDWidget::HandleHealthChanged(float NewHealth, float MaxHealth)
{
	if (HealthBar)
	{
		HealthBar->SetPercent(MaxHealth > 0.0f
			? FMath::Clamp(NewHealth / MaxHealth, 0.0f, 1.0f) : 0.0f);
	}

	if (HealthText)
	{
		HealthText->SetText(FText::FromString(FString::Printf(
			TEXT("%.0f / %.0f"), NewHealth, MaxHealth)));
	}
}

void UCombatPlayerHUDWidget::HandleWeaponSwitched(EWeaponType NewWeaponType, AWeaponBase* NewWeapon)
{
	(void)NewWeaponType;
	if (WeaponIcon)
	{
		UTexture2D* IconTexture = IsValid(NewWeapon) ? NewWeapon->GetWeaponIcon() : nullptr;
		WeaponIcon->SetBrushFromTexture(IconTexture, true);
		WeaponIcon->SetVisibility(IconTexture ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UCombatPlayerHUDWidget::RefreshHealth()
{
	if (UDamageHandlerComponent* DamageHandler = BoundDamageHandler.Get())
	{
		HandleHealthChanged(DamageHandler->CurrentHealth, DamageHandler->MaxHealth);
	}
	else
	{
		HandleHealthChanged(0.0f, 0.0f);
	}
}

void UCombatPlayerHUDWidget::RefreshWeaponIcon()
{
	if (UCombatComponent* Combat = BoundCombatComponent.Get())
	{
		HandleWeaponSwitched(Combat->CurrentWeaponType, Combat->CurrentWeapon);
	}
	else
	{
		HandleWeaponSwitched(EWeaponType::Unarmed, nullptr);
	}
}

void UCombatPlayerHUDWidget::NativeDestruct()
{
	UnbindFromPlayer();
	Super::NativeDestruct();
}
