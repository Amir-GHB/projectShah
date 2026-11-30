#include "combat/WeaponInventoryContainerWidget.h"
#include "combat/WeaponInventoryItemWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "combat/CombatCharacterBase.h"
#include "combat/CombatComponent.h"
#include "combat/WeaponBase.h"
#include "Components/ScrollBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Input/DragAndDrop.h"
void UWeaponInventoryContainerWidget::NativeOnInitialized(){Super::NativeOnInitialized();}
void UWeaponInventoryContainerWidget::BuildDefaultContainer()
{
 if(!WidgetTree||WidgetTree->RootWidget)return;
 UScrollBox* Scroll=WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("InventoryScrollBox"));
 ItemsWrapBox=WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(),TEXT("ItemsWrapBox"));ItemsWrapBox->SetInnerSlotPadding(FVector2D(ItemSpacing,ItemSpacing));
 Scroll->AddChild(ItemsWrapBox);WidgetTree->RootWidget=Scroll;
}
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
 if(!ItemsWrapBox){UE_LOG(LogTemp,Warning,TEXT("Inventory container requires a Blueprint WrapBox named ItemsWrapBox"));return;}if(!AccessComponent)return;
 ItemsWrapBox->ClearChildren();const TArray<EWeaponType> Types=bHorseStash?AccessComponent->GetHorseWeapons():AccessComponent->GetAvailableWeapons();
 ACombatCharacterBase* Character=Cast<ACombatCharacterBase>(AccessComponent->GetOwner());
 for(EWeaponType Type:Types)
 {
  if(!ItemWidgetClass){UE_LOG(LogTemp,Warning,TEXT("Inventory container has no ItemWidgetClass assigned"));continue;}
  UWeaponInventoryItemWidget* Item=CreateWidget<UWeaponInventoryItemWidget>(GetOwningPlayer(),ItemWidgetClass);if(!Item)continue;
  UTexture2D* Icon=nullptr;if(Character&&Character->CombatComponent)if(AWeaponBase* Weapon=Character->CombatComponent->GetWeapon(Type))Icon=Weapon->GetWeaponIcon();
  Item->SetWeapon(Type,Icon,bHorseStash);if(UWrapBoxSlot* Slot=ItemsWrapBox->AddChildToWrapBox(Item))Slot->SetPadding(FMargin(ItemSpacing*0.5f));
 }
}
bool UWeaponInventoryContainerWidget::NativeOnDrop(const FGeometry& Geometry,const FDragDropEvent& Event,UDragDropOperation* Operation)
{
 UWeaponInventoryDragOperation* Drag=Cast<UWeaponInventoryDragOperation>(Operation);if(!Drag||!AccessComponent||Drag->bSourceHorseStash==bHorseStash)return false;
 const bool bMoved=bHorseStash?AccessComponent->TransferToHorse(Drag->WeaponType):AccessComponent->TransferFromHorse(Drag->WeaponType);
 if(bMoved){RefreshItems();return true;}return false;
}