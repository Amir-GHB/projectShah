// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#include "riding/HorseWeaponStashComponent.h"
UHorseWeaponStashComponent::UHorseWeaponStashComponent(){PrimaryComponentTick.bCanEverTick=false;}
bool UHorseWeaponStashComponent::ContainsWeapon(EWeaponType T) const{return Weapons.Contains(T);}
bool UHorseWeaponStashComponent::AddWeapon(EWeaponType T){if(T==EWeaponType::Unarmed||T==EWeaponType::CustomWeapon||T==EWeaponType::Rope||ContainsWeapon(T))return false;Weapons.Add(T);OnStashChanged.Broadcast();return true;}
bool UHorseWeaponStashComponent::RemoveWeapon(EWeaponType T){if(!Weapons.Remove(T))return false;OnStashChanged.Broadcast();return true;}