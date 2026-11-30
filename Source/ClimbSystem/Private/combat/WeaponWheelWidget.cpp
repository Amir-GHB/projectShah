// Copyright Epic Games, Inc. All Rights Reserved.
#include "combat/WeaponWheelWidget.h"
#include "combat/WeaponWheelItemWidget.h"
#include "combat/CombatComponent.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/PlayerController.h"

void UWeaponWheelWidget::NativeConstruct()
{
    Super::NativeConstruct();
    ArrangeItems();
}

void UWeaponWheelWidget::BindCombatComponent(UCombatComponent* Component)
{
    BoundCombatComponent = Component;
    ArrangeItems();
}

void UWeaponWheelWidget::BindHorseWeaponAccess(UHorseWeaponAccessComponent* Access)
{
    BoundHorseAccess = Access;
    if (Access) Access->RefreshNearbyHorse();
    ArrangeItems();
}

void UWeaponWheelWidget::ShowWheel()
{
    ArrangeItems();
    SetVisibility(ESlateVisibility::Visible);
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI InputMode;
        InputMode.SetWidgetToFocus(TakeWidget());
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(InputMode);
    }
}

void UWeaponWheelWidget::HideWheel()
{
    SetVisibility(ESlateVisibility::Collapsed);
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->bShowMouseCursor = false;
        PC->SetInputMode(FInputModeGameOnly());
    }
}

void UWeaponWheelWidget::ArrangeItems()
{
    if (!WheelCanvas) return;
    TArray<UWeaponWheelItemWidget*> Items;
    TSet<EWeaponType> SeenWeaponTypes;
    for (UWidget* Child : WheelCanvas->GetAllChildren())
    {
        if (UWeaponWheelItemWidget* Item = Cast<UWeaponWheelItemWidget>(Child))
        {
            Item->OnSelected.RemoveDynamic(this, &UWeaponWheelWidget::HandleItemSelected);
            Item->OnSelected.AddDynamic(this, &UWeaponWheelWidget::HandleItemSelected);
            const bool bUnique = !SeenWeaponTypes.Contains(Item->WeaponType);
            SeenWeaponTypes.Add(Item->WeaponType);
            const bool bAvailable = bUnique && (!BoundHorseAccess.IsValid() || BoundHorseAccess->IsWeaponAvailable(Item->WeaponType));
            const bool bHorseSource = bAvailable && BoundHorseAccess.IsValid() && BoundHorseAccess->IsHorseSourced(Item->WeaponType);
            Item->SetWeaponAvailability(bAvailable, bHorseSource);
            if (bAvailable) Items.Add(Item);
        }
    }
    const int32 Count = Items.Num();
    if (Count == 0) return;
    const float Increment = AngleSpacingDegrees > 0.0f
        ? AngleSpacingDegrees : 360.0f / static_cast<float>(Count);
    for (int32 i = 0; i < Count; ++i)
    {
        if (UCanvasPanelSlot* ItemSlot = Cast<UCanvasPanelSlot>(Items[i]->Slot))
        {
            const float Angle = FMath::DegreesToRadians(StartingAngleDegrees + Increment * i);
            ItemSlot->SetAnchors(FAnchors(0.5f, 0.5f));
            ItemSlot->SetAlignment(FVector2D(0.5f, 0.5f));
            ItemSlot->SetPosition(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
            if (bRotateItemsTangentially)
            {
                Items[i]->SetRenderTransformAngle(StartingAngleDegrees + Increment * i + 90.0f);
            }
            else
            {
                Items[i]->SetRenderTransformAngle(0.0f);
            }
        }
    }
}

void UWeaponWheelWidget::HandleItemSelected(EWeaponType WeaponType)
{
    if (BoundCombatComponent.IsValid())
    {
        BoundCombatComponent->EquipWeapon(WeaponType);
    }
    HideWheel();
}
