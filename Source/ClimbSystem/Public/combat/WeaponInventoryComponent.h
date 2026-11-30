// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatTypes.h"
#include "WeaponInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeaponInventoryChanged);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UWeaponInventoryComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UWeaponInventoryComponent();
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Weapons") TArray<EWeaponType> Weapons;
 UPROPERTY(BlueprintAssignable, Category="Inventory|Weapons") FOnWeaponInventoryChanged OnInventoryChanged;
 UFUNCTION(BlueprintCallable, Category="Inventory|Weapons") bool AddWeapon(EWeaponType Type);
 UFUNCTION(BlueprintCallable, Category="Inventory|Weapons") bool RemoveWeapon(EWeaponType Type);
 UFUNCTION(BlueprintPure, Category="Inventory|Weapons") bool ContainsWeapon(EWeaponType Type) const;
 UFUNCTION(BlueprintPure, Category="Inventory|Weapons") bool CanAddWeapon(EWeaponType Type) const;
 UFUNCTION(BlueprintPure, Category="Inventory|Weapons") int32 GetMeleeWeaponCount() const;
};