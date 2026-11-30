#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerInventoryWidget.generated.h"
class UWeaponInventoryContainerWidget;
class UHorseWeaponAccessComponent;
UCLASS(Blueprintable)
class CLIMBSYSTEM_API UPlayerInventoryWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable,Category="Inventory|UI") void BindAccessComponent(UHorseWeaponAccessComponent* Access);
 UFUNCTION(BlueprintCallable,Category="Inventory|UI") void CloseInventory();
protected:
 virtual void NativeOnInitialized() override;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWeaponInventoryContainerWidget> PlayerInventoryContainer=nullptr;
 UPROPERTY(EditDefaultsOnly,Category="Inventory|UI") TSubclassOf<UWeaponInventoryContainerWidget> ContainerWidgetClass;
private:
 void BuildDefaultLayout();
};