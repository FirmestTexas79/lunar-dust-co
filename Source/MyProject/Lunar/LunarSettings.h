// Lunar Dust Co. - nastavení hry (menu Nastavení): rozlišení, režim okna, FOV, citlivost myši, ambientní zvuky, hudba, efekty, retro filtr.
// Ukládá se do GameUserSettings.ini, sekce [Lunar]; Apply() to hned použije (okno, kamera hráče, hlasitosti v LunarAudio).
#pragma once

#include "CoreMinimal.h"

namespace LunarSettings
{
	inline constexpr float NightMinEV = -1.5f;   // dolní mez automatické expozice (EV100); testeři: baterka v noci přepalovala obraz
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
		int32 Retro = 3;        // 0 VHS, 1 PSX, 2 černobílý, 3 KRONIKA (styl Queen's Domain, výchozí)
		float Ui = 1.f;         // velikost písma (0.8-1.3)
		float Bright = 0.f;     // jas (expozice, -1.5..+1.5)
	};
	FValues& Get();
	const TArray<FIntPoint>& Resolutions();
	void Load();
	void Save();
	/** Použije hodnoty: okno, FOV kamery hráče (World může být null), hlasitosti. */
	void Apply(UWorld* World);
	/** Totéž o snímek později: změna rozlišení uprostřed kreslení HUD shazovala hru. */
	void ApplyNextFrame(UWorld* World);
}
