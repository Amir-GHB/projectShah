#include "combat/PlayerInventoryWidget.h"
#include "combat/WeaponInventoryContainerWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
void UPlayerInventoryWidget::NativeOnInitialized(){Super::NativeOnInitialized();BuildDefaultLayout();}
void UPlayerInventoryWidget::BuildDefaultLayout()
{
 if(!WidgetTree||WidgetTree->RootWidget)return;
 UClass* ClassToCreate=ContainerWidgetClass?ContainerWidgetClass.Get():UWeaponInventoryContainerWidget::StaticClass();
 PlayerInventoryContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ClassToCreate,TEXT("PlayerInventoryContainer"));
 UTextBlock* Heading=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("InventoryHeading"));
 Heading->SetText(FText::FromString(TEXT("Player Inventory")));
 USizeBox* ContainerSize=WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("InventorySize"));
 ContainerSize->SetWidthOverride(480.0f);ContainerSize->SetHeightOverride(420.0f);ContainerSize->SetContent(PlayerInventoryContainer);
 UVerticalBox* Layout=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("InventoryLayout"));
 Layout->AddChildToVerticalBox(Heading);Layout->AddChildToVerticalBox(ContainerSize);WidgetTree->RootWidget=Layout;
}
void UPlayerInventoryWidget::BindAccessComponent(UHorseWeaponAccessComponent* Access){if(PlayerInventoryContainer)PlayerInventoryContainer->BindAccessComponent(Access,false);}
void UPlayerInventoryWidget::CloseInventory(){RemoveFromParent();if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}}