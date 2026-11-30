// Copyright Epic Games, Inc. All Rights Reserved.
#include "combat/WeaponWheelItemWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UWeaponWheelItemWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (SelectButton)
    {
        SelectButton->OnClicked.RemoveDynamic(this, &UWeaponWheelItemWidget::HandleClicked);
        SelectButton->OnClicked.AddDynamic(this, &UWeaponWheelItemWidget::HandleClicked);
    }
}

void UWeaponWheelItemWidget::SetWeaponAvailability(bool bAvailable, bool bHorseSource)
{
    SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (SelectButton) SelectButton->SetIsEnabled(bAvailable);
    if (HorseSourceLabel) HorseSourceLabel->SetVisibility(bAvailable && bHorseSource ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UWeaponWheelItemWidget::HandleClicked()
{
    OnSelected.Broadcast(WeaponType);
}
