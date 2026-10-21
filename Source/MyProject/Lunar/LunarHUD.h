// Lunar Dust Co. - minimal HUD: credits, income, upgrade list. Replace with UMG when the UI gets real art.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LunarHUD.generated.h"

UCLASS()
class MYPROJECT_API ALunarHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	int32 Tab = 0;	// shop tab: 0-2 skill tree branches, 3 zones
	FName Selected;	// skill tree node shown in the description panel
	bool bInventory = false; // inventory panel (I)
	int32 ArmedDelete = 0; // main menu: slot whose SMAZAT was clicked once (second click deletes)
};
