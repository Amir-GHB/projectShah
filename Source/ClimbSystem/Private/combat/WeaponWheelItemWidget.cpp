// Copyright Epic Games, Inc. All Rights Reserved.
#include "combat/WeaponWheelItemWidget.h"
#include "Components/Button.h"

void UWeaponWheelItemWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (SelectButton)
    {
        SelectButton->OnClicked.RemoveDynamic(this, &UWeaponWheelItemWidget::HandleClicked);
        SelectButton->OnClicked.AddDynamic(this, &UWeaponWheelItemWidget::HandleClicked);
    }
}

void UWeaponWheelItemWidget::HandleClicked()
{
    OnSelected.Broadcast(WeaponType);
}
