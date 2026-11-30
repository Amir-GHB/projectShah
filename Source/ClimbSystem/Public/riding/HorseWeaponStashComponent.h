// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatTypes.h"
#include "HorseWeaponStashComponent.generated.h"
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorseStashChanged);
UCLASS(ClassGroup=(Riding), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UHorseWeaponStashComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UHorseWeaponStashComponent();
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash") TArray<EWeaponType> Weapons;
 UPROPERTY(BlueprintAssignable, Category="Horse|Stash") FOnHorseStashChanged OnStashChanged;
 UFUNCTION(BlueprintCallable, Category="Horse|Stash") bool AddWeapon(EWeaponType Type);
 UFUNCTION(BlueprintCallable, Category="Horse|Stash") bool RemoveWeapon(EWeaponType Type);
 UFUNCTION(BlueprintPure, Category="Horse|Stash") bool ContainsWeapon(EWeaponType Type) const;
};