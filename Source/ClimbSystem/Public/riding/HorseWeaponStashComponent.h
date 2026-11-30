// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "combat/CombatTypes.h"
#include "Engine/StaticMesh.h"
#include "HorseWeaponStashComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHorseStashChanged);

USTRUCT(BlueprintType)
struct FHorseHolsterVisual
{
 GENERATED_BODY()
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash|Holsters") EWeaponType WeaponType = EWeaponType::Sword;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash|Holsters") TObjectPtr<UStaticMesh> Mesh = nullptr;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash|Holsters") FName SocketName = NAME_None;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash|Holsters") FTransform RelativeTransform = FTransform::Identity;
};

UCLASS(ClassGroup=(Riding), meta=(BlueprintSpawnableComponent))
class CLIMBSYSTEM_API UHorseWeaponStashComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UHorseWeaponStashComponent();
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash") TArray<EWeaponType> Weapons;
 UPROPERTY(BlueprintAssignable, Category="Horse|Stash") FOnHorseStashChanged OnStashChanged;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Horse|Stash|Holsters") TArray<FHorseHolsterVisual> HolsterVisuals;
 UFUNCTION(BlueprintCallable, Category="Horse|Stash|Holsters") void SetWeaponDrawn(EWeaponType Type, bool bDrawn);
 UFUNCTION(BlueprintCallable, Category="Horse|Stash") bool AddWeapon(EWeaponType Type);
 UFUNCTION(BlueprintCallable, Category="Horse|Stash") bool RemoveWeapon(EWeaponType Type);
 UFUNCTION(BlueprintPure, Category="Horse|Stash") bool ContainsWeapon(EWeaponType Type) const;
protected:
 virtual void BeginPlay() override;
private:
 UPROPERTY(Transient) TMap<EWeaponType, TObjectPtr<class UStaticMeshComponent>> HolsterComponents;
 void RefreshHolsterVisuals();
};
