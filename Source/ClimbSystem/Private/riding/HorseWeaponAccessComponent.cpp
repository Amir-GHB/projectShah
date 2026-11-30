#include "riding/HorseWeaponAccessComponent.h"
#include "combat/CombatCharacterBase.h"
#include "combat/CombatComponent.h"
#include "combat/WeaponInventoryComponent.h"
#include "riding/HorseCharacter.h"
#include "riding/HorseWeaponStashComponent.h"
#include "riding/RidingComponent.h"
#include "EngineUtils.h"

UHorseWeaponAccessComponent::UHorseWeaponAccessComponent(){PrimaryComponentTick.bCanEverTick=false;}
void UHorseWeaponAccessComponent::BeginPlay()
{
 Super::BeginPlay();
 if(UWeaponInventoryComponent* I=GetInventory())I->OnInventoryChanged.AddUniqueDynamic(this,&UHorseWeaponAccessComponent::HandleInventoryChanged);
 RebuildAvailability();
}
UWeaponInventoryComponent* UHorseWeaponAccessComponent::GetInventory() const{const ACombatCharacterBase* C=Cast<ACombatCharacterBase>(GetOwner());return C?C->FindComponentByClass<UWeaponInventoryComponent>():nullptr;}
UHorseWeaponStashComponent* UHorseWeaponAccessComponent::GetStash() const{return IsValid(NearbyHorse)?NearbyHorse->FindComponentByClass<UHorseWeaponStashComponent>():nullptr;}
bool UHorseWeaponAccessComponent::IsMountedOnHorse() const{const ACombatCharacterBase* C=Cast<ACombatCharacterBase>(GetOwner());return C&&C->RidingComponent&&C->RidingComponent->IsMounted()&&C->RidingComponent->GetCurrentHorse()==NearbyHorse;}
bool UHorseWeaponAccessComponent::RefreshNearbyHorse()
{
 ACombatCharacterBase* C=Cast<ACombatCharacterBase>(GetOwner());if(!C||!GetWorld())return false;
 if(C->RidingComponent&&C->RidingComponent->IsMounted()){NearbyHorse=C->RidingComponent->GetCurrentHorse();BindStashEvents();RebuildAvailability();return IsValid(NearbyHorse);}
 AHorseCharacter* Best=nullptr;float BestSq=FMath::Square(InteractionRadius);
 for(TActorIterator<AHorseCharacter> It(GetWorld());It;++It){AHorseCharacter* H=*It;if(!IsValid(H)||!H->CanAcceptRider()||!H->FindComponentByClass<UHorseWeaponStashComponent>())continue;const float D=(H->GetActorLocation()-C->GetActorLocation()).SizeSquared();if(D<=BestSq){BestSq=D;Best=H;}}
 NearbyHorse=Best;BindStashEvents();RebuildAvailability();return IsValid(Best);
}
bool UHorseWeaponAccessComponent::TransferToHorse(EWeaponType T)
{
 if(!RefreshNearbyHorse()||IsMountedOnHorse())return false;
 UWeaponInventoryComponent* I=GetInventory();UHorseWeaponStashComponent* S=GetStash();ACombatCharacterBase* C=Cast<ACombatCharacterBase>(GetOwner());
 if(!I||!S||!C||!I->ContainsWeapon(T)||(C->CombatComponent&&C->CombatComponent->CurrentWeaponType==T))return false;
 if(!S->AddWeapon(T))return false;I->RemoveWeapon(T);RebuildAvailability();return true;
}
bool UHorseWeaponAccessComponent::TransferFromHorse(EWeaponType T)
{
 if(!RefreshNearbyHorse()||IsMountedOnHorse())return false;
 UWeaponInventoryComponent* I=GetInventory();UHorseWeaponStashComponent* S=GetStash();
 if(!I||!S||!S->ContainsWeapon(T)||!I->CanAddWeapon(T))return false;
 if(!I->AddWeapon(T))return false;S->RemoveWeapon(T);RebuildAvailability();return true;
}
bool UHorseWeaponAccessComponent::IsHorseSourced(EWeaponType T) const{return IsMountedOnHorse()&&HorseSourcedWeaponTypes.Contains(T);}
bool UHorseWeaponAccessComponent::IsWeaponAvailable(EWeaponType T) const{return AvailableWeaponTypes.Contains(T);}
TArray<EWeaponType> UHorseWeaponAccessComponent::GetAvailableWeapons() const{if(UWeaponInventoryComponent* I=GetInventory())return I->Weapons;return {};}
TArray<EWeaponType> UHorseWeaponAccessComponent::GetHorseWeapons() const{if(UHorseWeaponStashComponent* S=GetStash())return S->Weapons;return {};}
void UHorseWeaponAccessComponent::BindStashEvents()
{
 UHorseWeaponStashComponent* NewStash=GetStash();
 if(BoundStashComponent==NewStash)return;
 if(BoundStashComponent)BoundStashComponent->OnStashChanged.RemoveDynamic(this,&UHorseWeaponAccessComponent::HandleStashChanged);
 BoundStashComponent=NewStash;
 if(BoundStashComponent)BoundStashComponent->OnStashChanged.AddUniqueDynamic(this,&UHorseWeaponAccessComponent::HandleStashChanged);
}
void UHorseWeaponAccessComponent::HandleInventoryChanged(){RebuildAvailability();}
void UHorseWeaponAccessComponent::HandleStashChanged(){RebuildAvailability();}
void UHorseWeaponAccessComponent::RebuildAvailability()
{
 AvailableWeaponTypes.Reset();HorseSourcedWeaponTypes.Reset();
 if(UWeaponInventoryComponent* I=GetInventory())AvailableWeaponTypes.Append(I->Weapons);
 AvailableWeaponTypes.AddUnique(EWeaponType::Rope);
 if(IsMountedOnHorse())if(UHorseWeaponStashComponent* S=GetStash())for(EWeaponType T:S->Weapons){AvailableWeaponTypes.AddUnique(T);if(!GetInventory()||!GetInventory()->ContainsWeapon(T))HorseSourcedWeaponTypes.AddUnique(T);}
 OnWeaponAccessChanged.Broadcast();
}