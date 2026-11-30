#include "combat/WeaponInventoryItemWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InputCoreTypes.h"
void UWeaponInventoryItemWidget::NativeOnInitialized(){Super::NativeOnInitialized();BuildDefaultVisual();}
void UWeaponInventoryItemWidget::BuildDefaultVisual()
{
 if(!WidgetTree||WidgetTree->RootWidget)return;
 USizeBox* SizeBox=WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("ItemSize"));SizeBox->SetWidthOverride(ItemSize.X);SizeBox->SetHeightOverride(ItemSize.Y);
 UHorizontalBox* Row=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("ItemRow"));
 UImage* Image=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("WeaponIcon"));
 UTextBlock* Label=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("WeaponName"));Label->SetAutoWrapText(true);
 Row->AddChildToHorizontalBox(Image);Row->AddChildToHorizontalBox(Label);
 Row->SetVisibility(ESlateVisibility::SelfHitTestInvisible);Image->SetVisibility(ESlateVisibility::SelfHitTestInvisible);Label->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
 SizeBox->SetContent(Row);WidgetTree->RootWidget=SizeBox;
 WeaponIconImage=Image;WeaponNameText=Label;
}
FText UWeaponInventoryItemWidget::GetWeaponDisplayName(EWeaponType Type)
{
 switch(Type){case EWeaponType::Sword:return FText::FromString(TEXT("Sword"));case EWeaponType::Spear:return FText::FromString(TEXT("Spear"));case EWeaponType::BullHeadHammer:return FText::FromString(TEXT("Bullhead Hammer"));case EWeaponType::Bow:return FText::FromString(TEXT("Bow"));case EWeaponType::Rope:return FText::FromString(TEXT("Rope"));case EWeaponType::Unarmed:return FText::FromString(TEXT("Unarmed"));default:return FText::FromString(TEXT("Weapon"));}
}
void UWeaponInventoryItemWidget::SetWeapon(EWeaponType Type,UTexture2D* Icon,bool bFromHorseStash)
{
 WeaponType=Type;bHorseSource=bFromHorseStash;CachedIcon=Icon;if(WeaponNameText)WeaponNameText->SetText(GetWeaponDisplayName(Type));
 if(WeaponIconImage){if(Icon){WeaponIconImage->SetBrushFromTexture(Icon,true);WeaponIconImage->SetVisibility(ESlateVisibility::Visible);}else WeaponIconImage->SetVisibility(ESlateVisibility::Collapsed);}
}
FReply UWeaponInventoryItemWidget::NativeOnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
 if(Event.GetEffectingButton()==EKeys::LeftMouseButton)return UWidgetBlueprintLibrary::DetectDragIfPressed(Event,this,EKeys::LeftMouseButton).NativeReply;
 return Super::NativeOnMouseButtonDown(Geometry,Event);
}
void UWeaponInventoryItemWidget::NativeOnDragDetected(const FGeometry& Geometry,const FPointerEvent& Event,UDragDropOperation*& OutOperation)
{
 Super::NativeOnDragDetected(Geometry,Event,OutOperation);
 UWeaponInventoryDragOperation* Drag=NewObject<UWeaponInventoryDragOperation>();Drag->WeaponType=WeaponType;Drag->bSourceHorseStash=bHorseSource;Drag->Pivot=EDragPivot::MouseDown;
 UWeaponInventoryItemWidget* Preview=CreateWidget<UWeaponInventoryItemWidget>(GetOwningPlayer(),GetClass());if(Preview){Preview->SetWeapon(WeaponType,CachedIcon,bHorseSource);Drag->DefaultDragVisual=Preview;}
 OutOperation=Drag;
}