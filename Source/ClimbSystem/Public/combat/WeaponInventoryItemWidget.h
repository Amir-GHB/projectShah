#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/DragDropOperation.h"
#include "Input/Reply.h"
#include "combat/CombatTypes.h"
#include "WeaponInventoryItemWidget.generated.h"
class UImage; class UTextBlock; class UButton; class UTexture2D;
UCLASS()
class CLIMBSYSTEM_API UWeaponInventoryDragOperation : public UDragDropOperation
{
 GENERATED_BODY()
public:
 UPROPERTY(BlueprintReadWrite) EWeaponType WeaponType=EWeaponType::Sword;
 UPROPERTY(BlueprintReadWrite) bool bSourceHorseStash=false;
};
UCLASS(Blueprintable)
class CLIMBSYSTEM_API UWeaponInventoryItemWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable,Category="Inventory|Item") void SetWeapon(EWeaponType Type,UTexture2D* Icon,bool bFromHorseStash);
 UFUNCTION(BlueprintPure,Category="Inventory|Item") EWeaponType GetWeaponType() const{return WeaponType;}
 UFUNCTION(BlueprintPure,Category="Inventory|Item") bool IsFromHorseStash() const{return bHorseSource;}
protected:
 virtual void NativeOnInitialized() override;
 virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry,const FPointerEvent& InMouseEvent) override;
 virtual void NativeOnDragDetected(const FGeometry& InGeometry,const FPointerEvent& InMouseEvent,UDragDropOperation*& OutOperation) override;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> WeaponIconImage=nullptr;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> WeaponNameText=nullptr;
 UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> ItemButton=nullptr;
 UPROPERTY(EditDefaultsOnly,Category="Inventory|Item") FVector2D ItemSize=FVector2D(132.0f,76.0f);
private:
 UPROPERTY(Transient) TObjectPtr<UTexture2D> CachedIcon=nullptr;
 EWeaponType WeaponType=EWeaponType::Sword;
 bool bHorseSource=false;
 void BuildDefaultVisual();
 static FText GetWeaponDisplayName(EWeaponType Type);
};