// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#include "combat/WeaponInventoryComponent.h"
UWeaponInventoryComponent::UWeaponInventoryComponent(){PrimaryComponentTick.bCanEverTick=false;}
int32 UWeaponInventoryComponent::GetMeleeWeaponCount() const {int32 Count=0; for(EWeaponType T:Weapons) if(T==EWeaponType::Sword||T==EWeaponType::Spear||T==EWeaponType::BullHeadHammer)++Count; return Count;}
bool UWeaponInventoryComponent::ContainsWeapon(EWeaponType T) const{return Weapons.Contains(T);}
bool UWeaponInventoryComponent::CanAddWeapon(EWeaponType T) const{
 if(T==EWeaponType::Unarmed||T==EWeaponType::CustomWeapon||T==EWeaponType::Rope||ContainsWeapon(T))return false;
 if(T==EWeaponType::Bow)return true;
 return (T==EWeaponType::Sword||T==EWeaponType::Spear||T==EWeaponType::BullHeadHammer)&&GetMeleeWeaponCount()<2;
}
bool UWeaponInventoryComponent::AddWeapon(EWeaponType T){if(!CanAddWeapon(T))return false;Weapons.Add(T);OnInventoryChanged.Broadcast();return true;}
bool UWeaponInventoryComponent::RemoveWeapon(EWeaponType T){if(!Weapons.Remove(T))return false;OnInventoryChanged.Broadcast();return true;}