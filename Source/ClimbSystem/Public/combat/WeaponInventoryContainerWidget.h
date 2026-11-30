#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
#include "WeaponInventoryContainerWidget.generated.h"
class UUniformGridPanel;
class UWeaponInventoryAccessComponent;
class UHorseWeaponAccessComponent;
class UWeaponInventoryItemWidget;
class UDragDropOperation;
struct FDragDropEvent;

UCLASS(Blueprintable)
class CLIMBSYSTEM_API UWeaponInventoryContainerWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable,Category="Inventory|Container")
 void BindAccessComponent(UHorseWeaponAccessComponent* Access,bool bIsHorseStash);
 UFUNCTION(BlueprintCallable,Category="Inventory|Container")
 void RefreshItems();
 UFUNCTION(BlueprintPure,Category="Inventory|Container")
 bool IsHorseStashContainer() const { return bHorseStash; }
protected:
 virtual void NativeOnInitialized() override;
 virtual bool NativeOnDrop(const FGeometry& Geometry,const FDragDropEvent& Event,UDragDropOperation* Operation) override;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UUniformGridPanel> ItemsGrid=nullptr;
 UPROPERTY(EditDefaultsOnly,Category="Inventory|Container") TSubclassOf<UWeaponInventoryItemWidget> ItemWidgetClass;
 UPROPERTY(EditDefaultsOnly,Category="Inventory|Container",meta=(ClampMin="0.0")) float ItemSpacing=8.0f;
 static constexpr int32 GridColumnCount = 4;
private:
 UPROPERTY(Transient) TObjectPtr<UHorseWeaponAccessComponent> AccessComponent=nullptr;
 bool bHorseStash=false;

 UFUNCTION() void HandleAccessChanged();
};