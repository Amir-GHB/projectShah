#include "riding/HorseWeaponStashWidget.h"
#include "combat/WeaponInventoryContainerWidget.h"
#include "riding/HorseWeaponAccessComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/VerticalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/PlayerController.h"
void UHorseWeaponStashWidget::NativeOnInitialized(){Super::NativeOnInitialized();BuildDefaultLayout();}
void UHorseWeaponStashWidget::BuildDefaultLayout()
{
 if(!WidgetTree||WidgetTree->RootWidget)return;
 UClass* ClassToCreate=ContainerWidgetClass?ContainerWidgetClass.Get():UWeaponInventoryContainerWidget::StaticClass();
 PlayerInventoryContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ClassToCreate,TEXT("PlayerInventoryContainer"));
 HorseStashContainer=WidgetTree->ConstructWidget<UWeaponInventoryContainerWidget>(ClassToCreate,TEXT("HorseStashContainer"));
 UTextBlock* PlayerHeading=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("PlayerInventoryHeading"));
 UTextBlock* HorseHeading=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("HorseStashHeading"));
 PlayerHeading->SetText(FText::FromString(TEXT("Player Inventory")));HorseHeading->SetText(FText::FromString(TEXT("Horse Stash")));
 USizeBox* PlayerSize=WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("PlayerInventorySize"));
 USizeBox* HorseSize=WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("HorseStashSize"));
 PlayerSize->SetWidthOverride(460.0f);PlayerSize->SetHeightOverride(420.0f);PlayerSize->SetContent(PlayerInventoryContainer);
 HorseSize->SetWidthOverride(460.0f);HorseSize->SetHeightOverride(420.0f);HorseSize->SetContent(HorseStashContainer);
 UVerticalBox* PlayerColumn=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("PlayerInventoryColumn"));
 UVerticalBox* HorseColumn=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("HorseStashColumn"));
 PlayerColumn->AddChildToVerticalBox(PlayerHeading);PlayerColumn->AddChildToVerticalBox(PlayerSize);
 HorseColumn->AddChildToVerticalBox(HorseHeading);HorseColumn->AddChildToVerticalBox(HorseSize);
 UHorizontalBox* Row=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("InventoryAndStashRow"));
 Row->AddChildToHorizontalBox(PlayerColumn);Row->AddChildToHorizontalBox(HorseColumn);WidgetTree->RootWidget=Row;
}
void UHorseWeaponStashWidget::BindAccessComponent(UHorseWeaponAccessComponent* Access)
{
 AccessComponent=Access;if(PlayerInventoryContainer)PlayerInventoryContainer->BindAccessComponent(Access,false);if(HorseStashContainer)HorseStashContainer->BindAccessComponent(Access,true);RefreshView();
}
bool UHorseWeaponStashWidget::MovePlayerWeaponToHorse(EWeaponType Type)
{
 const bool bMoved=AccessComponent&&AccessComponent->TransferToHorse(Type);if(!bMoved)OnTransferRejected(Type);RefreshView();return bMoved;
}
bool UHorseWeaponStashWidget::MoveHorseWeaponToPlayer(EWeaponType Type)
{
 const bool bMoved=AccessComponent&&AccessComponent->TransferFromHorse(Type);if(!bMoved)OnTransferRejected(Type);RefreshView();return bMoved;
}
void UHorseWeaponStashWidget::RefreshView(){if(AccessComponent)OnStashDataChanged(AccessComponent->GetAvailableWeapons(),AccessComponent->GetHorseWeapons());}
void UHorseWeaponStashWidget::CloseStash(){RemoveFromParent();if(APlayerController* PC=GetOwningPlayer()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}}