// Copyright Epic Games / Modular Combat System. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatTypes.h"
#include "WeaponBase.generated.h"

class UStaticMeshComponent;
class UTexture2D;
class UNiagaraComponent;
class ACharacter;

/**
 * Base weapon actor responsible for physical/skeletal attachment,
 * multi-point continuous swept rotational hit detection, and damage routing.
 */
UCLASS(Blueprintable, ClassGroup=(Combat))
class CLIMBSYSTEM_API AWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AWeaponBase();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// -----------------------------------------------------------
	// Components
	// -----------------------------------------------------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> RootSceneComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	// -----------------------------------------------------------
	// Weapon Configuration
	// -----------------------------------------------------------
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Config")
	FWeaponConfig WeaponConfig;

	/** HUD icon displayed while this weapon is equipped. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|UI")
	TObjectPtr<UTexture2D> WeaponIcon = nullptr;

	/** If enabled, the weapon is detached and hidden instead of being attached to a holster socket. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Equip")
	bool bNoHolster = false;

	/** When switching away from this weapon, play its unequip montage before equipping the next weapon. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Equip")
	bool bPlayUnequipMontageOnSwitch = true;

	// -----------------------------------------------------------
	// Attachment Controls
	// -----------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Weapon|Equip")
	virtual void AttachToHand(ACharacter* TargetCharacter);

	UFUNCTION(BlueprintCallable, Category = "Weapon|Equip")
	virtual void AttachToHolster(ACharacter* TargetCharacter);

	UFUNCTION(BlueprintCallable, Category = "Weapon|Equip")
	virtual void SetWeaponHidden(bool Hidden);

	// -----------------------------------------------------------
	// Melee Tracing Interface
	// -----------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Weapon|Trace")
	virtual void BeginTrace();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Trace")
	virtual void TickTrace();

	UFUNCTION(BlueprintCallable, Category = "Weapon|Trace")
	virtual void EndTrace();
	UFUNCTION(BlueprintCallable, Category = "Weapon|VFX")
	void PlaySwingEffects(bool bPlaySound = true, bool bPlayNiagara = true);

	/** Activates/deactivates the attached swing trail. Intended for an animation notify state. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|VFX")
	void SetSwingEffectsActive(bool bActive);
	void PlayHitEffects(const FHitResult& HitResult);

	UFUNCTION(BlueprintCallable, Category = "Weapon|Trace")
	virtual void CancelTrace();

	// Target Validation Filter
	virtual bool CanDamageActor(const AActor* TargetActor) const;

	// Active Section Multiplier
	UFUNCTION(BlueprintCallable, Category = "Weapon|Damage")
	void SetCurrentDamageMultiplier(float InMultiplier) { CurrentDamageMultiplier = FMath::Max(0.0f, InMultiplier); }

	/** Selects the per-combo-step damage profile. INDEX_NONE restores weapon-wide defaults. */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Damage")
	void SetActiveAttackIndex(int32 InAttackIndex) { ActiveAttackIndex = InAttackIndex; }

	UFUNCTION(BlueprintPure, Category = "Weapon|Damage")
	float GetCurrentDamageMultiplier() const { return CurrentDamageMultiplier; }

	// Getters
	FORCEINLINE bool IsTracing() const { return bIsTracing; }
	FORCEINLINE EWeaponType GetWeaponType() const { return WeaponConfig.WeaponType; }
	FORCEINLINE UTexture2D* GetWeaponIcon() const { return WeaponIcon; }
	FORCEINLINE UAnimMontage* GetComboMontage() const { return WeaponConfig.AttackComboMontage; }
	FORCEINLINE const FWeaponConfig& GetConfig() const { return WeaponConfig; }
	FORCEINLINE const TArray<FName>& GetValidatedTraceSockets() const { return ValidatedTraceSockets; }

protected:
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ActiveSwingEffect = nullptr;

	UPROPERTY(Transient)
	TWeakObjectPtr<ACharacter> OwningCharacter;

	/** Internal trace state */
	bool bIsTracing = false;

	/** Validated socket names confirmed on the active mesh */
	TArray<FName> ValidatedTraceSockets;

	/** Previous tick socket locations for continuous multi-point swept capsule volumes */
	TMap<FName, FVector> PreviousSocketLocations;

	/** Deduplication cache: actors already damaged during this single attack swing */
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> DamagedActorsThisSwing;

	/** Active section damage multiplier set by CombatComponent or Blueprint. */
	float CurrentDamageMultiplier = 1.0f;

	/** Combo step whose optional damage profile is currently active. */
	int32 ActiveAttackIndex = INDEX_NONE;

	/** Processes a validated hit and dispatches damage to the target */
	virtual void ProcessHit(const FHitResult& HitResult);

	/** Helper to sample current socket locations with NaN / validity checks */
	virtual void SampleSocketLocations(TMap<FName, FVector>& OutLocations) const;
};
