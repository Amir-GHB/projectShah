#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HorseWeaponStashWidget.generated.h"
class UHorseWeaponAccessComponent;
class UWeaponInventoryContainerWidget;
UCLASS(Blueprintable)
class CLIMBSYSTEM_API UHorseWeaponStashWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable,Category="Horse Stash UI") void BindAccessComponent(UHorseWeaponAccessComponent* Access);
 UFUNCTION(BlueprintCallable,Category="Horse Stash UI") void CloseStash();
protected:
 virtual void NativeOnInitialized() override;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWeaponInventoryContainerWidget> PlayerInventoryContainer=nullptr;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWeaponInventoryContainerWidget> HorseStashContainer=nullptr;
 UPROPERTY(EditDefaultsOnly,Category="Horse Stash UI") TSubclassOf<UWeaponInventoryContainerWidget> ContainerWidgetClass;
private:
 UPROPERTY(Transient) TObjectPtr<UHorseWeaponAccessComponent> AccessComponent=nullptr;
 void BuildDefaultLayout();
};