#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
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
 UFUNCTION(BlueprintCallable,Category="Horse Stash UI") bool MovePlayerWeaponToHorse(EWeaponType Type);
 UFUNCTION(BlueprintCallable,Category="Horse Stash UI") bool MoveHorseWeaponToPlayer(EWeaponType Type);
 UFUNCTION(BlueprintImplementableEvent,Category="Horse Stash UI") void OnStashDataChanged(const TArray<EWeaponType>& PlayerWeapons,const TArray<EWeaponType>& HorseWeapons);
 UFUNCTION(BlueprintImplementableEvent,Category="Horse Stash UI") void OnTransferRejected(EWeaponType Type);
protected:
 virtual void NativeOnInitialized() override;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWeaponInventoryContainerWidget> PlayerInventoryContainer=nullptr;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWeaponInventoryContainerWidget> HorseStashContainer=nullptr;
 UPROPERTY(EditDefaultsOnly,Category="Horse Stash UI") TSubclassOf<UWeaponInventoryContainerWidget> ContainerWidgetClass;
private:
 UPROPERTY(Transient) TObjectPtr<UHorseWeaponAccessComponent> AccessComponent=nullptr;
 void BuildDefaultLayout();
 void RefreshView();
};