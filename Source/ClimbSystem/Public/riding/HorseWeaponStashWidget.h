#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "combat/CombatTypes.h"
#include "HorseWeaponStashWidget.generated.h"
class UHorseWeaponAccessComponent;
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
 UPROPERTY(Transient) TObjectPtr<UHorseWeaponAccessComponent> AccessComponent;
 void RefreshView();
};
