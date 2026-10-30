// Lunar Dust Co. - nastavení hry (menu Nastavení): rozlišení, režim okna, FOV, citlivost myši, ambientní zvuky, hudba, efekty, retro filtr.
// Ukládá se do GameUserSettings.ini, sekce [Lunar]; Apply() to hned použije (okno, kamera hráče, hlasitosti v LunarAudio).
#pragma once

#include "CoreMinimal.h"

namespace LunarSettings
{
	struct FValues
	{
		int32 Res = 2;          // index do Resolutions()
		bool bFullscreen = false;
		float Fov = 90.f;       // stupně
		float Sens = 1.f;       // násobek pohybu myši
		bool bAmbient = true;   // roboti, drony, stroje
		float Music = 0.8f;     // 0..1
		float Sfx = 1.f;        // 0..1
		bool bRetro = true;     // retro filtr obrazu (M_RetroPP)
		int32 Retro = 0;        // 0 VHS, 1 PSX, 2 černobílý
	};
	FValues& Get();
	const TArray<FIntPoint>& Resolutions();
	void Load();
	void Save();
	/** Použije hodnoty: okno, FOV kamery hráče (World může být null), hlasitosti. */
	void Apply(UWorld* World);
}
