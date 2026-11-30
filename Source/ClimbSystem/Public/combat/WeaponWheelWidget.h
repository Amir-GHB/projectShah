// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
#include "WeaponWheelWidget.generated.h"

class UCanvasPanel;
class UWeaponWheelItemWidget;
class UCombatComponent;
class UHorseWeaponAccessComponent;

UCLASS(Blueprintable)
class CLIMBSYSTEM_API UWeaponWheelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Weapon Wheel")
    void BindCombatComponent(UCombatComponent* Component);
    UFUNCTION(BlueprintCallable, Category="Weapon Wheel") void BindHorseWeaponAccess(UHorseWeaponAccessComponent* Access);

    UFUNCTION(BlueprintCallable, Category="Weapon Wheel")
    void ShowWheel();

    UFUNCTION(BlueprintCallable, Category="Weapon Wheel")
    void HideWheel();

protected:
    virtual void NativeConstruct() override;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UCanvasPanel> WheelCanvas = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel|Layout", meta=(ClampMin="0"))
    float Radius = 180.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel|Layout")
    float StartingAngleDegrees = -90.0f;

    /** 0 uses equal spacing based on item count; otherwise uses this angle increment. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel|Layout", meta=(ClampMin="0", ClampMax="360"))
    float AngleSpacingDegrees = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon Wheel|Layout")
    bool bRotateItemsTangentially = false;

private:
    TWeakObjectPtr<UCombatComponent> BoundCombatComponent;
    TWeakObjectPtr<UHorseWeaponAccessComponent> BoundHorseAccess;
    void ArrangeItems();
    UFUNCTION()
    void HandleItemSelected(EWeaponType WeaponType);
};
