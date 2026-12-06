#include "combat/WeaponInventoryItemWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InputCoreTypes.h"
void UWeaponInventoryItemWidget::NativeOnInitialized(){Super::NativeOnInitialized();}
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
 UWeaponInventoryDragOperation* Drag=NewObject<UWeaponInventoryDragOperation>();
 Drag->WeaponType=WeaponType;Drag->bSourceHorseStash=bHorseSource;
 Drag->Pivot=EDragPivot::MouseDown;
 UWeaponInventoryItemWidget* Preview=CreateWidget<UWeaponInventoryItemWidget>(GetOwningPlayer(),GetClass());
 if(Preview){Preview->SetWeapon(WeaponType,CachedIcon,bHorseSource);
  Drag->DefaultDragVisual=Preview;}
 OutOperation=Drag;
}