// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
#include "WeaponWheelItemWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponWheelItemSelected, EWeaponType, WeaponType);

UCLASS(Blueprintable)
class CLIMBSYSTEM_API UWeaponWheelItemWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel")
    EWeaponType WeaponType = EWeaponType::Sword;

    UFUNCTION(BlueprintCallable, Category="Weapon Wheel") void SetWeaponAvailability(bool bAvailable, bool bHorseSource);

    UPROPERTY(BlueprintAssignable, Category="Weapon Wheel")
    FOnWeaponWheelItemSelected OnSelected;

protected:
    virtual void NativeConstruct() override;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UButton> SelectButton = nullptr;

    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> HorseSourceLabel = nullptr;

private:
    UFUNCTION()
    void HandleClicked();
};
