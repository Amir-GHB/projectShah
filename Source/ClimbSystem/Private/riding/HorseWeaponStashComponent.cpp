// Copyright Epic Games / Modular Combat System. All Rights Reserved.
#include "riding/HorseWeaponStashComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
UHorseWeaponStashComponent::UHorseWeaponStashComponent(){PrimaryComponentTick.bCanEverTick=false;}
void UHorseWeaponStashComponent::BeginPlay()
{
 Super::BeginPlay();
 OnStashChanged.AddDynamic(this, &UHorseWeaponStashComponent::RefreshHolsterVisuals);
 RefreshHolsterVisuals();
}
void UHorseWeaponStashComponent::RefreshHolsterVisuals()
{
 AActor* Owner=GetOwner();
 USkeletalMeshComponent* Mesh=Owner?Owner->FindComponentByClass<USkeletalMeshComponent>():nullptr;
 if(!Owner||!Mesh) return;
 for(const FHorseHolsterVisual& Entry:HolsterVisuals)
 {
  if(!Entry.Mesh) continue;
  UStaticMeshComponent* Visual=HolsterComponents.FindRef(Entry.WeaponType);
  if(!IsValid(Visual))
  {
   Visual=NewObject<UStaticMeshComponent>(Owner);
   if(!Visual) continue;
   Visual->SetStaticMesh(Entry.Mesh);
   Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Visual->SetGenerateOverlapEvents(false);
   Visual->SetMobility(EComponentMobility::Movable);
   Visual->RegisterComponent();
   Visual->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Entry.SocketName);
   Visual->SetRelativeTransform(Entry.RelativeTransform);
   HolsterComponents.Add(Entry.WeaponType,Visual);
  }
  Visual->SetVisibility(Weapons.Contains(Entry.WeaponType),true);
 }
}
void UHorseWeaponStashComponent::SetWeaponDrawn(EWeaponType Type,bool bDrawn)
{
 if(UStaticMeshComponent* Visual=HolsterComponents.FindRef(Type))
  Visual->SetVisibility(!bDrawn&&Weapons.Contains(Type),true);
}
bool UHorseWeaponStashComponent::ContainsWeapon(EWeaponType T) const{return Weapons.Contains(T);}
bool UHorseWeaponStashComponent::AddWeapon(EWeaponType T){if(T==EWeaponType::Unarmed||T==EWeaponType::CustomWeapon||T==EWeaponType::Rope||ContainsWeapon(T))return false;Weapons.Add(T);OnStashChanged.Broadcast();return true;}
bool UHorseWeaponStashComponent::RemoveWeapon(EWeaponType T){if(!Weapons.Remove(T))return false;OnStashChanged.Broadcast();return true;}