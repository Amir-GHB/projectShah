#include "combat/WeaponInventoryItemWidget.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"

void UWeaponInventoryItemWidget::NativeOnInitialized()
{
 Super::NativeOnInitialized();
 BuildDefaultVisual();
}
void UWeaponInventoryItemWidget::BuildDefaultVisual()
{
 if (!WidgetTree || WidgetTree->RootWidget) return;
 USizeBox* SizeBox=WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("ItemSize"));
 SizeBox->SetWidthOverride(ItemSize.X); SizeBox->SetHeightOverride(ItemSize.Y);
 UButton* Button=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("ItemButton"));
 UHorizontalBox* Row=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("ItemRow"));
 UImage* Image=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("WeaponIcon"));
 UTextBlock* Label=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("WeaponName"));
 Label->SetAutoWrapText(true);
 Row->AddChildToHorizontalBox(Image); Row->AddChildToHorizontalBox(Label);
 Button->AddChild(Row); SizeBox->AddChild(Button); WidgetTree->RootWidget=SizeBox;
 ItemButton=Button; WeaponIconImage=Image; WeaponNameText=Label;
}
FText UWeaponInventoryItemWidget::GetWeaponDisplayName(EWeaponType Type)
{
 switch(Type){
 case EWeaponType::Sword:return FText::FromString(TEXT("Sword"));
 case EWeaponType::Spear:return FText::FromString(TEXT("Spear"));
 case EWeaponType::BullHeadHammer:return FText::FromString(TEXT("Bullhead Hammer"));
 case EWeaponType::Bow:return FText::FromString(TEXT("Bow"));
 case EWeaponType::Rope:return FText::FromString(TEXT("Rope"));
 case EWeaponType::Unarmed:return FText::FromString(TEXT("Unarmed"));
 default:return FText::FromString(TEXT("Weapon"));
 }
}
void UWeaponInventoryItemWidget::SetWeapon(EWeaponType Type,UTexture2D* Icon,bool bFromHorseStash)
{
 WeaponType=Type; bHorseSource=bFromHorseStash;
 if(WeaponNameText) WeaponNameText->SetText(GetWeaponDisplayName(Type));
 if(WeaponIconImage){
  if(Icon){WeaponIconImage->SetBrushFromTexture(Icon,true);WeaponIconImage->SetVisibility(ESlateVisibility::Visible);}
  else WeaponIconImage->SetVisibility(ESlateVisibility::Collapsed);
 }
}
FReply UWeaponInventoryItemWidget::NativeOnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
 if(Event.GetEffectingButton()==EKeys::LeftMouseButton)
  return UWidgetBlueprintLibrary::DetectDragIfPressed(Event,this,EKeys::LeftMouseButton).NativeReply;
 return Super::NativeOnMouseButtonDown(Geometry,Event);
}
void UWeaponInventoryItemWidget::NativeOnDragDetected(const FGeometry& Geometry,const FPointerEvent& Event,UDragDropOperation*& OutOperation)
{
 Super::NativeOnDragDetected(Geometry,Event,OutOperation);
 UWeaponInventoryDragOperation* Drag=NewObject<UWeaponInventoryDragOperation>();
 Drag->WeaponType=WeaponType; Drag->bSourceHorseStash=bHorseSource;
 Drag->DefaultDragVisual=this; Drag->Pivot=EDragPivot::MouseDown;
 OutOperation=Drag;
}