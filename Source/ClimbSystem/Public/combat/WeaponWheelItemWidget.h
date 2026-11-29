// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
#include "WeaponWheelItemWidget.generated.h"

class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponWheelItemSelected, EWeaponType, WeaponType);

UCLASS(Blueprintable)
class CLIMBSYSTEM_API UWeaponWheelItemWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel")
    EWeaponType WeaponType = EWeaponType::Sword;

    UPROPERTY(BlueprintAssignable, Category="Weapon Wheel")
    FOnWeaponWheelItemSelected OnSelected;

protected:
    virtual void NativeConstruct() override;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UButton> SelectButton = nullptr;

private:
    UFUNCTION()
    void HandleClicked();
};
