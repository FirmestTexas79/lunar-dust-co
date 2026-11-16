// THE LAST SWEEP - vyskakovací okno „ACHIEVEMENT ODEMČEN“ jako UMG widget.
// Rozložení (kostěný rám, kámen, ikona, tři texty) i graf jsou v Blueprintu WBP_AchievementToast (/Game/UI), který staví commandlet
// LunarBuildBP (-only=ui) a dá se upravovat v editoru. C++ jen vytvoří widget a zavolá událost ShowToast; co se pak stane
// (texty, ikona, zvuk, po 5 s zmizí), rozhoduje graf. Bez Blueprintu HUD kreslí okno postaru plátnem.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LunarToastWidget.generated.h"

class UTextBlock;
class UImage;
class UTexture2D;

UCLASS()
class MYPROJECT_API ULunarToastWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Prvky z návrháře (jména musí sedět). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Toast") UTextBlock* Title = nullptr;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Toast") UTextBlock* Label = nullptr;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Toast") UTextBlock* Desc = nullptr;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Toast") UImage* Icon = nullptr;

	/** Graf Blueprintu: naplní texty a ikonu, zahraje zvuk, po chvíli okno zavře. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Toast") void ShowToast(const FText& InTitle, const FText& InName, const FText& InDesc, UTexture2D* InIcon);

	/** Třída WBP_AchievementToast, nebo nullptr (pak HUD kreslí okno plátnem). */
	static UClass* BlueprintClass();
};
