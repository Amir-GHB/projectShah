#include "riding/HorseWeaponStashWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "GameFramework/PlayerController.h"
void UHorseWeaponStashWidget::BindAccessComponent(UHorseWeaponAccessComponent* A){AccessComponent=A;RefreshView();}
void UHorseWeaponStashWidget::CloseStash(){RemoveFromParent();if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}}
bool UHorseWeaponStashWidget::MovePlayerWeaponToHorse(EWeaponType T){if(!AccessComponent||!AccessComponent->TransferToHorse(T)){OnTransferRejected(T);RefreshView();return false;}RefreshView();return true;}
bool UHorseWeaponStashWidget::MoveHorseWeaponToPlayer(EWeaponType T){if(!AccessComponent||!AccessComponent->TransferFromHorse(T)){OnTransferRejected(T);RefreshView();return false;}RefreshView();return true;}
void UHorseWeaponStashWidget::RefreshView(){if(AccessComponent)OnStashDataChanged(AccessComponent->GetAvailableWeapons(),AccessComponent->GetHorseWeapons());}
