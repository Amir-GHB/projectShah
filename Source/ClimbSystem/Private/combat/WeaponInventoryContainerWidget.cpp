#include "combat/WeaponInventoryContainerWidget.h"
#include "combat/WeaponInventoryItemWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "combat/CombatCharacterBase.h"
#include "combat/CombatComponent.h"
#include "combat/WeaponBase.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Input/DragAndDrop.h"
void UWeaponInventoryContainerWidget::NativeOnInitialized(){Super::NativeOnInitialized();}
void UWeaponInventoryContainerWidget::BindAccessComponent(UHorseWeaponAccessComponent* Access,bool bIsHorseStash)
{
 if(AccessComponent)AccessComponent->OnWeaponAccessChanged.RemoveDynamic(this,&UWeaponInventoryContainerWidget::HandleAccessChanged);
 AccessComponent=Access;bHorseStash=bIsHorseStash;
 if(AccessComponent)AccessComponent->OnWeaponAccessChanged.AddUniqueDynamic(this,&UWeaponInventoryContainerWidget::HandleAccessChanged);
 RefreshItems();
}
void UWeaponInventoryContainerWidget::HandleAccessChanged(){RefreshItems();}
void UWeaponInventoryContainerWidget::RefreshItems()
{
 if(!ItemsGrid){UE_LOG(LogTemp,Warning,TEXT("Inventory container requires a Blueprint UniformGridPanel named ItemsGrid"));return;}if(!AccessComponent)return;
 ItemsGrid->ClearChildren();const TArray<EWeaponType> Types=bHorseStash?AccessComponent->GetHorseWeapons():AccessComponent->GetAvailableWeapons();
 ACombatCharacterBase* Character=Cast<ACombatCharacterBase>(AccessComponent->GetOwner());
 for(EWeaponType Type:Types)
 {
  if(!ItemWidgetClass){UE_LOG(LogTemp,Warning,TEXT("Inventory container has no ItemWidgetClass assigned"));continue;}
  UWeaponInventoryItemWidget* Item=CreateWidget<UWeaponInventoryItemWidget>(GetOwningPlayer(),ItemWidgetClass);if(!Item)continue;
  UTexture2D* Icon=nullptr;if(Character&&Character->CombatComponent)if(AWeaponBase* Weapon=Character->CombatComponent->GetWeapon(Type))Icon=Weapon->GetWeaponIcon();
  Item->SetWeapon(Type,Icon,bHorseStash);
  const int32 ItemIndex = ItemsGrid->GetChildrenCount();
  if(UUniformGridSlot* ItemSlot=ItemsGrid->AddChildToUniformGrid(Item,ItemIndex/GridColumnCount,ItemIndex%GridColumnCount))
  {
   //ItemSlot->SetPadding(FMargin(ItemSpacing*0.5f));
   ItemSlot->SetHorizontalAlignment(HAlign_Center);
   ItemSlot->SetVerticalAlignment(VAlign_Center);
  }
 }
}
bool UWeaponInventoryContainerWidget::NativeOnDrop(const FGeometry& Geometry,const FDragDropEvent& Event,UDragDropOperation* Operation)
{
 UWeaponInventoryDragOperation* Drag=Cast<UWeaponInventoryDragOperation>(Operation);if(!Drag||!AccessComponent||Drag->bSourceHorseStash==bHorseStash)return false;
 const bool bMoved=bHorseStash?AccessComponent->TransferToHorse(Drag->WeaponType):AccessComponent->TransferFromHorse(Drag->WeaponType);
 if(bMoved){RefreshItems();return true;}return false;
}