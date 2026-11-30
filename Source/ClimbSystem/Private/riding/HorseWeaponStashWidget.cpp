#include "riding/HorseWeaponStashWidget.h"
#include "combat/WeaponInventoryContainerWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Components/HorizontalBox.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/PlayerController.h"
void UHorseWeaponStashWidget::NativeOnInitialized(){Super::NativeOnInitialized();BuildDefaultLayout();}
void UHorseWeaponStashWidget::BuildDefaultLayout()
{
 if(!WidgetTree||WidgetTree->RootWidget)return;
 UClass* ClassToCreate=ContainerWidgetClass?ContainerWidgetClass.Get():UWeaponInventoryContainerWidget::StaticClass();
 UHorizontalBox* Row=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("InventoryAndStashRow"));
 PlayerInventoryContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ClassToCreate,TEXT("PlayerInventoryContainer"));
 HorseStashContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ClassToCreate,TEXT("HorseStashContainer"));
 Row->AddChildToHorizontalBox(PlayerInventoryContainer);Row->AddChildToHorizontalBox(HorseStashContainer);WidgetTree->RootWidget=Row;
}
void UHorseWeaponStashWidget::BindAccessComponent(UHorseWeaponAccessComponent* Access)
{
 AccessComponent=Access;if(PlayerInventoryContainer)PlayerInventoryContainer->BindAccessComponent(Access,false);if(HorseStashContainer)HorseStashContainer->BindAccessComponent(Access,true);
}
void UHorseWeaponStashWidget::CloseStash(){RemoveFromParent();if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}}