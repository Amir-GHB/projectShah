#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "combat/CombatTypes.h"
#include "HorseWeaponAccessComponent.generated.h"

class UWeaponInventoryComponent;
class AHorseCharacter;
class UHorseWeaponStashComponent;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeaponAccessChanged);

UCLASS(ClassGroup=(Riding), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UHorseWeaponAccessComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UHorseWeaponAccessComponent();
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse Stash|Interaction", meta=(ClampMin="50.0")) float InteractionRadius=250.0f;
 UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Horse Stash") TObjectPtr<AHorseCharacter> NearbyHorse=nullptr;
 UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Horse Stash") TArray<EWeaponType> AvailableWeaponTypes;
 UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Horse Stash") TArray<EWeaponType> HorseSourcedWeaponTypes;
 UPROPERTY(BlueprintAssignable,Category="Inventory|Events") FOnWeaponAccessChanged OnWeaponAccessChanged;
 UFUNCTION(BlueprintCallable,Category="Horse Stash") bool RefreshNearbyHorse();
 UFUNCTION(BlueprintCallable,Category="Horse Stash") bool TransferToHorse(EWeaponType Type);
 UFUNCTION(BlueprintCallable,Category="Horse Stash") bool TransferFromHorse(EWeaponType Type);
 UFUNCTION(BlueprintPure,Category="Horse Stash") bool IsHorseSourced(EWeaponType Type) const;
 UFUNCTION(BlueprintPure,Category="Horse Stash") bool IsWeaponAvailable(EWeaponType Type) const;
 UFUNCTION(BlueprintPure,Category="Horse Stash") TArray<EWeaponType> GetAvailableWeapons() const;
 UFUNCTION(BlueprintPure,Category="Horse Stash") TArray<EWeaponType> GetHorseWeapons() const;
 UFUNCTION(BlueprintPure,Category="Horse Stash") bool IsMountedOnHorse() const;
protected:
 virtual void BeginPlay() override;
private:
 UWeaponInventoryComponent* GetInventory() const;
 UHorseWeaponStashComponent* GetStash() const;
 UPROPERTY(Transient) TObjectPtr<UHorseWeaponStashComponent> BoundStashComponent=nullptr;
 void BindStashEvents();
 UFUNCTION() void HandleInventoryChanged();
 UFUNCTION() void HandleStashChanged();
 void RebuildAvailability();
};