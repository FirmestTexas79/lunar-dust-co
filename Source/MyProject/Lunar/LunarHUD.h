// Lunar Dust Co. - minimal HUD: credits, income, upgrade list. Replace with UMG when the UI gets real art.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LunarHUD.generated.h"

class UTexture2D;

/** Paleta HUDu HOLO-KRONIKA (viz ALunarHUD::HoloPanel). */
namespace LunarHolo
{
	inline const FLinearColor HCyan(0.36f, 0.92f, 0.86f), HCyanDim(0.17f, 0.46f, 0.45f), HBone(0.9f, 0.84f, 0.7f), HBoneDim(0.52f, 0.48f, 0.4f),
		HAmber(1.f, 0.64f, 0.2f), HDanger(1.f, 0.24f, 0.15f), HGlass(0.008f, 0.03f, 0.042f, 0.6f), HViolet(0.72f, 0.56f, 1.f);
	inline constexpr float LeftX = 24.f, LeftW = 360.f;   // levý sloupec hledí (720p)
}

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
	/** Písmo celé hry: VT323 (terminál, plná čeština) z UI/Fonts za běhu (30 px). Bez souboru záložní Roboto. */
	static class UFont* TermFont();
	// ---------- HOLO-KRONIKA (styl HUD od 15. 11.): Queen's Domain + hologram hledí ----------
	// Kostěné rohové závorky s nýty a kusové dílkové ukazatele (QD), pod nimi tyrkysové sklo projekce s řádkováním,
	// horní zářící hranou a jemným mihotáním (hledí skafandru). Souřadnice v 720p (kreslí se × výška/720).
	/** Skleněný panel s rohovými závorkami; Tag = malý štítek nad horní hranou (např. „ŽIVOTNÍ FUNKCE“). */
	void HoloPanel(float X, float Y, float W, float H, const FString& Tag = FString(), const FLinearColor& Acc = LunarHolo::HCyan, float A = 1.f);
	/** Dílkový ukazatel (QD): plné dílky v barvě C, prázdné tmavé, stopa (Trail) kostěná, ryska na čele. */
	void HoloBar(float X, float Y, float W, float H, float Fill, const FLinearColor& C, float Trail = 0.f, float Seg = 7.f);
	/** Klávesa v kostěném rámečku; vrací šířku. */
	float HoloKey(float X, float Y, const FString& Key, float Scale = 0.5f, bool bLit = false);
	/** Výzva [E] uprostřed pod zaměřovačem (holo pruh). */
	void HoloPrompt(const FString& Prompt, const FLinearColor& C = LunarHolo::HAmber);
	void HoloText(const FString& T, float X, float Y, const FLinearColor& C, float Scale);
	float HoloTextW(const FString& T, float Scale);
	/** Plátno pro cizí překryvy (konec hry, sklep): AHUD::Canvas je chráněné. */
	class UCanvas* GetCv() const { return Canvas; }

	// ---------- rozložení hledí (od 13. 12., po testování ve třídě: „nahňahňané, překrývá se“) ----------
	// levý horní sloupec: úkol (nápověda), zakázka, hlášení, protokol pod sebou; kdo kreslí, vezme si místo přes TakeLeft
	float LeftY = 24.f;
	float TakeLeft(float H) { const float Y = LeftY; LeftY += H + 12.f; return Y; }
	double HintsT0 = -1e12;       // kdy začala hra (ovládání vpravo jen první minutu, pak F1)
	bool bHints = false;         // F1: ovládání ukázat / schovat
	int32 Tab = 0;	// shop tab: 0-2 skill tree branches, 3 zones
	FName Selected;	// skill tree node shown in the description panel
	float ShownIncome = 0.f, ShownLimit = 0.f; // smoothed numbers in the credits panel
	int32 StSel = 0; // vybraný nástroj v menu stanic
	bool bInventory = false; // inventory panel (I)
	int32 ArmedDelete = 0; // main menu: slot whose SMAZAT was clicked once (second click deletes)
	// hlavní menu (CRT úvod: hudba, problesknutí, titulní obrázek, volby) a pauza (ESC / P)
	double MenuT0 = -1.0;        // reálný čas startu úvodu; < 0 = úvod neběží
	float LastMX = 0.f, LastMY = 0.f;   // hlavní menu: výběr myší jen když se pohnula
	int32 MenuPage = 0;          // hlavní menu: 0 volby, 1 pozice, 2 nastavení, 3 titulky, 4 archiv
	bool bPause = false;
	int32 PausePage = 0;         // pauza: 0 volby, 1 načíst, 2 nastavení
	double SavedMsgT = -10.0;    // kdy se naposledy uložilo z pauzy (krátká hláška)
	bool bFovApplied = false;    // nastavení (FOV) použité na hráče
	UPROPERTY() class UAudioComponent* MenuMusic = nullptr;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> UiCache;
};
