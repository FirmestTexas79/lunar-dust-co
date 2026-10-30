// Lunar Dust Co. - minimal HUD: credits, income, upgrade list. Replace with UMG when the UI gets real art.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LunarHUD.generated.h"

class UTexture2D;

UCLASS()
class MYPROJECT_API ALunarHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	/** Ikona nebo dlaždice panelu z UI/Icons/<Name>.png (načte se jednou za běhu; vytváří je Tools/make_ui_icons.py). */
	UTexture2D* UiTex(const TCHAR* Name);
	/** Achievement: 0 = konec hry (odlet s Muskem), 1 = objevena Lenka Blue. Pamatuje se v GameUserSettings.ini (přežije i reset savu), ukáže se jednou jako vyskakovací okno. */
	static void Achieve(int32 Id);
	/** Plátno pro cizí překryvy (konec hry, sklep): AHUD::Canvas je chráněné. */
	class UCanvas* GetCv() const { return Canvas; }

	int32 Tab = 0;	// shop tab: 0-2 skill tree branches, 3 zones
	FName Selected;	// skill tree node shown in the description panel
	float ShownIncome = 0.f, ShownLimit = 0.f; // smoothed numbers in the credits panel
	int32 StSel = 0; // vybraný nástroj v menu stanic
	bool bInventory = false; // inventory panel (I)
	int32 ArmedDelete = 0; // main menu: slot whose SMAZAT was clicked once (second click deletes)
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> UiCache;
};
