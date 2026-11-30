#include "combat/PlayerInventoryWidget.h"
#include "combat/WeaponInventoryContainerWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/PlayerController.h"
void UPlayerInventoryWidget::NativeOnInitialized(){Super::NativeOnInitialized();BuildDefaultLayout();}
void UPlayerInventoryWidget::BuildDefaultLayout()
{
 if(!WidgetTree||WidgetTree->RootWidget||!ContainerWidgetClass)return;
 PlayerInventoryContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ContainerWidgetClass,TEXT("PlayerInventoryContainer"));
 WidgetTree->RootWidget=PlayerInventoryContainer;
}
void UPlayerInventoryWidget::BindAccessComponent(UHorseWeaponAccessComponent* Access)
{
 if(PlayerInventoryContainer)PlayerInventoryContainer->BindAccessComponent(Access,false);
}
void UPlayerInventoryWidget::CloseInventory()
{
 RemoveFromParent();
 if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}
}