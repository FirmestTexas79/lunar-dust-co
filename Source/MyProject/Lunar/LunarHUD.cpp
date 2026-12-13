#include "Lunar/LunarHUD.h"
#include "Lunar/LunarToastWidget.h"
#include "Blueprint/UserWidget.h"
#include "Lunar/LunarTrailer.h"
#include "Misc/FileHelper.h"
#include "Lunar/LunarSupply.h"
#include "Lunar/LunarVault.h"
#include "Lunar/LunarFault.h"
#include "Lunar/LunarGod.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarContract.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarAudio.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Lunar/LunarSettings.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarFinale.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarArmory.h"
#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarDiary.h"
#include "Lunar/LunarIntro.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/LunarVending.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarScribe.h"
#include "Lunar/LunarTerminal.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarDig.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Lunar/DustZone.h"
#include "Lunar/DustDepot.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarFactory.h"
#include "Lunar/AutomationUnit.h"
#include "MyProjectCharacter.h"
#include "Lunar/QuestGiver.h"
#include "Lunar/LunarTerrain.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/DayNightDirector.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "UObject/StrongObjectPtr.h"
#include "Containers/Ticker.h"

UTexture2D* ALunarHUD::UiTex(const TCHAR* Name)
{
	if (const TObjectPtr<UTexture2D>* Found = UiCache.Find(Name)) { return Found->Get(); }
	const FString File = FPaths::ProjectDir() / TEXT("UI/Icons") / FString(Name) + TEXT(".png");
	UTexture2D* T = FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr; // ponytail: PNG za běhu, ne asset; balení: přibalit složku UI
	UiCache.Add(Name, T);
	return T;
}

// ponytail: achievementy = bitová maska v ini + jedno vyskakovací okno; seznam/obrazovka achievementů až bude potřeba
namespace { double GAchT = -1.0, GAchUmgT = -1.0; int32 GAchId = 0; const TCHAR* const GAchIcon[12] = { TEXT("ach_musk"), TEXT("ach_lenka"), TEXT("ach_queen"), TEXT("ach_void"), TEXT("ach_mycel"), TEXT("ach_tapes"), TEXT("ach_tapes"), TEXT("ach_scribe"), TEXT("ach_burial"), TEXT("ach_elder"), TEXT("ach_lev"), TEXT("ach_horde") };
	const TCHAR* const GAchName[12] = { TEXT("Odlet s Elonem"), TEXT("Objevila jsi Lenku Blue"), TEXT("Královrah"), TEXT("Pohlcen"), TEXT("Rozpuštěn"), TEXT("Poslední píseň"), TEXT("Správce"), TEXT("Písař"), TEXT("Pohřeb"), TEXT("Čtenář"), TEXT("Spatřen"), TEXT("Konec pochodu") };
	const TCHAR* const GAchText[12] = { TEXT("Dokonči hru: odleť s Elonem."), TEXT("Najdi tajný sklep pod základnou."), TEXT("Zabij pavoučí královnu na odvrácené straně Měsíce."), TEXT("Skrytý konec: něco tě potřetí dostihlo."), TEXT("Skrytý konec: ochutnal jsi, co rostlo mezi hvězdami."), TEXT("Najdi Lenčiny tři kazety a vyslechni ji do konce."), TEXT("Skrytý konec: převzal jsi směnu na rádiu."), TEXT("Skrytý konec: vyfotil jsi, kdo píše do prachu."), TEXT("Konec: posádka odpočívá v Kráteru ticha."), TEXT("Otevři Kodex nekonečna pod Obrazcem a vyslechni Prastarého."), TEXT("Tajemství: posviť baterkou na to, co pluje oblohou."), TEXT("Zabij celou hordu do posledního pavouka, i světlušky.") };
	constexpr int32 GAchN = 12; }

UFont* ALunarHUD::TermFont()
{
	static TStrongObjectPtr<UFont> F;
	if (!F.IsValid())
	{
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("UI/Fonts/VT323-Regular.ttf"));
		if (!FPaths::FileExists(File)) { return GEngine ? GEngine->GetLargeFont() : nullptr; }
		UFont* Nf = NewObject<UFont>(GetTransientPackage());
		Nf->FontCacheType = EFontCacheType::Runtime;
		Nf->LegacyFontSize = 30;   // 44 bylo moc: přetékalo z oken
		Nf->CompositeFont.DefaultTypeface.Fonts.Add(FTypefaceEntry(TEXT("Regular"), File, EFontHinting::None, EFontLoadingPolicy::LazyLoad));
		F.Reset(Nf);
	}
	F->LegacyFontSize = FMath::RoundToInt(30.f * LunarSettings::Get().Ui);   // velikost písma z nastavení
	return F.Get();
}


using namespace LunarHolo;

void ALunarHUD::HoloText(const FString& T, float X, float Y, const FLinearColor& C, float Scale)
{
	const float S = Canvas->SizeY / 720.f;
	DrawText(T, FLinearColor(0.f, 0.f, 0.f, C.A * 0.7f), X * S + 1.5f * S, Y * S + 1.5f * S, TermFont(), Scale * S);
	DrawText(T, C, X * S, Y * S, TermFont(), Scale * S);
}

float ALunarHUD::HoloTextW(const FString& T, float Scale)
{
	const float S = Canvas->SizeY / 720.f; float TW = 0.f, TH = 0.f;
	GetTextSize(T, TW, TH, TermFont(), Scale * S);
	return TW / S;
}

void ALunarHUD::HoloPanel(float X, float Y, float W, float H, const FString& Tag, const FLinearColor& Acc, float A)
{
	const float S = Canvas->SizeY / 720.f, T = GetWorld()->GetRealTimeSeconds();
	const float Fl = A * (0.93f + 0.07f * FMath::Sin(T * 29.f + X * 0.37f) * (FMath::Fmod(T + X * 0.01f, 4.3f) < 0.1f ? 1.f : 0.2f)); // projekce občas zakmitá
	auto R = [&](const FLinearColor& C, float Rx, float Ry, float Rw, float Rh) { DrawRect(C, Rx * S, Ry * S, Rw * S, Rh * S); };
	R(FLinearColor(HGlass.R, HGlass.G, HGlass.B, HGlass.A * Fl), X, Y, W, H);
	R(FLinearColor(Acc.R, Acc.G, Acc.B, 0.05f * Fl), X, Y, W, FMath::Min(H, 18.f));                    // světlejší pás pod horní hranou
	for (float Yy = Y + 2.f; Yy < Y + H - 1.f; Yy += 3.f) { R(FLinearColor(0.f, 0.f, 0.f, 0.16f * Fl), X, Yy, W, 1.f); } // řádkování
	R(FLinearColor(Acc.R, Acc.G, Acc.B, 0.6f * Fl), X + 9.f, Y, W - 18.f, 1.5f);                        // zářící horní hrana
	R(FLinearColor(Acc.R, Acc.G, Acc.B, 0.22f * Fl), X + 9.f, Y + H - 1.f, W - 18.f, 1.f);
	const FLinearColor B(HBone.R, HBone.G, HBone.B, 0.85f * Fl);
	const float L = FMath::Min(12.f, FMath::Min(W, H) * 0.35f);
	for (int32 C = 0; C < 4; ++C) // kostěné rohové závorky a nýt (kosočtverec) v rohu
	{
		const float Cx = C % 2 ? X + W : X, Cy = C / 2 ? Y + H : Y, Sx = C % 2 ? -1.f : 1.f, Sy = C / 2 ? -1.f : 1.f;
		R(B, Sx > 0 ? Cx : Cx - L, Sy > 0 ? Cy : Cy - 2.f, L, 2.f);
		R(B, Sx > 0 ? Cx : Cx - 2.f, Sy > 0 ? Cy : Cy - L, 2.f, L);
		const float Dx = Cx + Sx * 5.f, Dy = Cy + Sy * 5.f;
		R(B, Dx - 1.f, Dy - 2.f, 2.f, 4.f); R(B, Dx - 2.f, Dy - 1.f, 4.f, 2.f);
	}
	if (!Tag.IsEmpty()) // štítek: kostěný proužek s textem nad horní hranou
	{
		const float Tw = HoloTextW(Tag, 0.36f);
		R(FLinearColor(0.f, 0.f, 0.f, 0.55f * Fl), X + 16.f, Y - 12.f, Tw + 12.f, 12.f);
		R(FLinearColor(Acc.R, Acc.G, Acc.B, 0.7f * Fl), X + 16.f, Y - 1.f, Tw + 12.f, 1.f);
		DrawText(Tag, FLinearColor(Acc.R, Acc.G, Acc.B, 0.9f * Fl), (X + 22.f) * S, (Y - 13.f) * S, TermFont(), 0.36f * S);
	}
}

void ALunarHUD::HoloBar(float X, float Y, float W, float H, float Fill, const FLinearColor& C, float Trail, float Seg)
{
	const float S = Canvas->SizeY / 720.f, Gap = 1.5f;
	Fill = FMath::Clamp(Fill, 0.f, 1.f); Trail = FMath::Clamp(Trail, 0.f, 1.f);
	auto R = [&](const FLinearColor& Cc, float Rx, float Ry, float Rw, float Rh) { DrawRect(Cc, Rx * S, Ry * S, Rw * S, Rh * S); };
	R(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 1.f, Y - 1.f, W + 2.f, H + 2.f);
	const int32 N = FMath::Max(1, FMath::FloorToInt((W + Gap) / (Seg + Gap)));
	const float Sw = (W + Gap) / N - Gap;
	for (int32 K = 0; K < N; ++K)
	{
		const float Sx = X + K * (Sw + Gap), A0 = static_cast<float>(K) / N, A1 = static_cast<float>(K + 1) / N;
		R(FLinearColor(C.R * 0.16f, C.G * 0.16f, C.B * 0.16f, 0.75f), Sx, Y, Sw, H);                      // prázdný dílek
		const float Tf = FMath::Clamp((Trail - A0) / (A1 - A0), 0.f, 1.f), Ff = FMath::Clamp((Fill - A0) / (A1 - A0), 0.f, 1.f);
		if (Tf > Ff) { R(FLinearColor(HBone.R, HBone.G, HBone.B, 0.7f), Sx, Y, Sw * Tf, H); }             // stopa (co ještě odteče)
		if (Ff > 0.f) { R(C, Sx, Y, Sw * Ff, H); R(FLinearColor(1.f, 1.f, 1.f, 0.22f), Sx, Y, Sw * Ff, FMath::Max(1.f, H * 0.3f)); } // dílek + lesk
	}
	if (Fill > 0.01f && Fill < 0.995f) { R(FLinearColor(1.f, 0.97f, 0.9f, 0.95f), X + W * Fill - 1.f, Y - 2.f, 2.f, H + 4.f); } // ryska na čele
	R(FLinearColor(C.R, C.G, C.B, 0.3f), X, Y + H + 1.f, W * Fill, 1.f);                                     // záře pod dílky
}

float ALunarHUD::HoloKey(float X, float Y, const FString& Key, float Scale, bool bLit)
{
	const float S = Canvas->SizeY / 720.f, Tw = HoloTextW(Key, Scale), W = FMath::Max(22.f, Tw + 12.f), H = 30.f * Scale + 6.f;
	const FLinearColor B = bLit ? HAmber : HBone;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X * S, Y * S, W * S, H * S);
	DrawRect(B, X * S, Y * S, W * S, 1.5f * S); DrawRect(B, X * S, (Y + H - 1.5f) * S, W * S, 1.5f * S);
	DrawRect(B, X * S, Y * S, 1.5f * S, H * S); DrawRect(B, (X + W - 1.5f) * S, Y * S, 1.5f * S, H * S);
	DrawText(Key, B, (X + (W - Tw) * 0.5f) * S, (Y + 2.f) * S, TermFont(), Scale * S);
	return W;
}

void ALunarHUD::HoloPrompt(const FString& Prompt, const FLinearColor& C)
{
	const float S = Canvas->SizeY / 720.f, W = Canvas->SizeX / S;
	FString P = Prompt, Key;
	if (P.StartsWith(TEXT("[")) && P.Contains(TEXT("]"))) { const int32 E = P.Find(TEXT("]")); Key = P.Mid(1, E - 1); P = P.Mid(E + 1).TrimStart(); }
	const float Tw = HoloTextW(P, 0.58f), Kw = Key.IsEmpty() ? 0.f : FMath::Max(22.f, HoloTextW(Key, 0.5f) + 12.f) + 10.f;
	const float Pw = Tw + Kw + 36.f, X = (W - Pw) * 0.5f, Y = 720.f * 0.62f - 6.f;
	HoloPanel(X, Y, Pw, 32.f, FString(), C);
	if (!Key.IsEmpty()) { HoloKey(X + 16.f, Y + 6.f, Key, 0.5f, true); }
	HoloText(P, X + 18.f + Kw, Y + 4.f, C, 0.58f);
}

void ALunarHUD::Achieve(int32 Id)
{
	int32 Mask = 0; GConfig->GetInt(TEXT("Lunar"), TEXT("Ach"), Mask, GGameUserSettingsIni);
	if (Id < 0 || Id >= GAchN || (Mask & (1 << Id))) { return; }
	GConfig->SetInt(TEXT("Lunar"), TEXT("Ach"), Mask | (1 << Id), GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni);
	GAchId = Id; GAchT = FPlatformTime::Seconds();
}

// lunar.toasttest [id]: ukáže okno achievementu (UMG) bez odemčení, za 1,5 s snímek Screenshots/toast.png a konec
static FAutoConsoleCommandWithWorldAndArgs GToastTest(TEXT("lunar.toasttest"), TEXT("Show the UMG achievement toast and take a screenshot"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld*)
	{
		static int32 Id = 2; Id = A.Num() ? FMath::Clamp(FCString::Atoi(*A[0]), 0, GAchN - 1) : 2;
		UE_LOG(LogTemp, Display, TEXT("Lunar: toasttest umg=%d"), ULunarToastWidget::BlueprintClass() ? 1 : 0);
		static float Tm = 0.f; Tm = 0.f;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt)
		{
			Tm += Dt;
			if (Tm > 6.f && Tm - Dt <= 6.f) { GAchId = Id; GAchT = FPlatformTime::Seconds(); }   // až po načtení hry
			if (Tm > 7.5f && Tm - Dt <= 7.5f) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/toast.png"), true, false); }
			if (Tm > 9.f) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return false; }
			return true;
		}));
	}));

static FAutoConsoleCommandWithWorldAndArgs GAchCmd(TEXT("lunar.ach"), TEXT("lunar.ach <0..5> unlock (test) | reset"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld*)
	{
		if (A.Num() && A[0] == TEXT("reset")) { GConfig->SetInt(TEXT("Lunar"), TEXT("Ach"), 0, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
		else if (A.Num()) { ALunarHUD::Achieve(FCString::Atoi(*A[0])); }
	}));

// Layout is authored for a 1280x720 canvas (see the shop UI design) and scaled by canvas height.
// ponytail: hand-drawn HUD with mouse hit-testing in DrawHUD; move to UMG when the UI needs art or animation.
void ALunarHUD::DrawHUD()
{
	Super::DrawHUD();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetOwningPlayerController();
	if (!Eco || !PC || !GEngine || !Canvas)
	{
		return;
	}
	LeftY = 24.f;   // levý sloupec hledí se skládá každý snímek znovu
	if (ALunarTrailer* Tr = ALunarTrailer::Get(GetWorld()); Tr && Tr->Draw(this)) { return; }   // trailer: žádný HUD, jen titulky a logo
	// CRT: velká okna (obchody, inventář, pauza) dostanou na konci snímku scanlines, jantarový nádech a běžící obnovovací pruh
	struct FCrtPass
	{
		ALunarHUD* H; double Tm; TArray<FVector4f> Rects;
		~FCrtPass()
		{
			if (!H || !H->GetCv()) { return; }
			const float Sc = H->GetCv()->SizeY / 720.f;
			for (const FVector4f& R : Rects) // styl QD: velká okna mají ztmavené okraje uvnitř rámu (vinětace), žádné CRT řádkování
			{
				for (int32 K = 1; K <= 5; ++K)
				{
					const float E = (6.f + K * 7.f) * Sc; const FLinearColor V(0.f, 0.f, 0.f, 0.045f);
					H->DrawRect(V, R.X + 6.f * Sc, R.Y + 6.f * Sc, E, R.W - 12.f * Sc); H->DrawRect(V, R.X + R.Z - 6.f * Sc - E, R.Y + 6.f * Sc, E, R.W - 12.f * Sc);
					H->DrawRect(V, R.X + 6.f * Sc, R.Y + 6.f * Sc, R.Z - 12.f * Sc, E * 0.6f); H->DrawRect(V, R.X + 6.f * Sc, R.Y + R.W - 6.f * Sc - E * 0.6f, R.Z - 12.f * Sc, E * 0.6f);
				}
				(void)Tm;
			}
		}
	} Crt{ this, GetWorld()->GetRealTimeSeconds(), {} };
	if (const AMyProjectCharacter* RP = Cast<AMyProjectCharacter>(PC->GetPawn()); RP && RP->RobotPickT > 0.f) // podržení PMB na robotovi: kroužek kolem kurzoru
	{
		const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f, Rr = 26.f * Canvas->SizeY / 720.f;
		for (int32 K = 0; K < 40; ++K)
		{
			const float A0 = 2.f * PI * K / 40.f - PI * 0.5f, A1 = 2.f * PI * (K + 1) / 40.f - PI * 0.5f;
			const bool bOn = K < RP->RobotPickT * 40.f;
			DrawLine(CX + Rr * FMath::Cos(A0), CY + Rr * FMath::Sin(A0), CX + Rr * FMath::Cos(A1), CY + Rr * FMath::Sin(A1), bOn ? FLinearColor(1.f, 0.55f, 0.1f) : FLinearColor(1.f, 1.f, 1.f, 0.25f), bOn ? 4.f : 2.f);
		}
	}
	// K: seznam achievementů (jako v Factoriu, ale se čtvercovými obrázky); odemčené zeleně, zamčené šedě
	static bool bAchList = false;
	if (PC->WasInputKeyJustPressed(EKeys::K)) { bAchList = !bAchList; } // J je deník
	if (bAchList)
	{
		int32 Mask = 0; GConfig->GetInt(TEXT("Lunar"), TEXT("Ach"), Mask, GGameUserSettingsIni);
		const float S = Canvas->SizeY / 720.f, W = 520.f * S, RowH = FMath::Min(92.f, 600.f / GAchN) * S, Hh = 100.f * S + RowH * GAchN, X = (Canvas->SizeX - W) * 0.5f, Y = (Canvas->SizeY - Hh) * 0.5f;
		UFont* F = ALunarHUD::TermFont();
		int32 Got = 0; for (int32 K = 0; K < GAchN; ++K) { Got += (Mask & (1 << K)) ? 1 : 0; }
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.96f), X - 4.f * S, Y - 4.f * S, W + 8.f * S, Hh + 8.f * S);
		DrawRect(FLinearColor(0.16f, 0.17f, 0.18f, 1.f), X, Y, W, Hh);
		DrawText(TEXT("Achievementy"), FLinearColor(1, 1, 1), X + 16.f * S, Y + 8.f * S, F, 0.85f * S);
		DrawText(TEXT("[K] zavřít"), FLinearColor(0.6f, 0.6f, 0.6f), X + W - 110.f * S, Y + 14.f * S, F, 0.45f * S);
		DrawText(FString::Printf(TEXT("Získáno %d z %d  %d %%"), Got, GAchN, Got * 100 / GAchN), FLinearColor(0.75f, 0.95f, 0.6f), X + W - 210.f * S, Y + 44.f * S, F, 0.5f * S);
		DrawRect(FLinearColor(0.05f, 0.05f, 0.06f), X + 16.f * S, Y + 72.f * S, W - 32.f * S, 14.f * S);
		DrawRect(FLinearColor(0.2f, 0.85f, 0.2f), X + 18.f * S, Y + 74.f * S, (W - 36.f * S) * Got / static_cast<float>(GAchN), 10.f * S);
		for (int32 I = 0; I < GAchN; ++I)
		{
			const bool bOwn = (Mask & (1 << I)) != 0;
			const float RY = Y + 100.f * S + RowH * I;
			DrawRect(bOwn ? FLinearColor(0.16f, 0.32f, 0.16f) : FLinearColor(0.1f, 0.1f, 0.11f), X + 10.f * S, RY, W - 20.f * S, RowH - 8.f * S);
			if (UTexture2D* T = UiTex(GAchIcon[I])) { DrawTexture(T, X + 18.f * S, RY + 5.f * S, RowH - 18.f * S, RowH - 18.f * S, 0.f, 0.f, 1.f, 1.f, bOwn ? FLinearColor(1, 1, 1) : FLinearColor(0.25f, 0.25f, 0.25f)); }
			DrawText(GAchName[I], bOwn ? FLinearColor(0.75f, 0.95f, 0.6f) : FLinearColor(0.55f, 0.55f, 0.55f), X + 128.f * S, RY + 14.f * S, F, 0.7f * S);
			DrawText(GAchText[I], bOwn ? FLinearColor(1, 1, 1) : FLinearColor(0.5f, 0.5f, 0.5f), X + 128.f * S, RY + RowH * 0.5f, F, 0.5f * S);
		}
		return; // zbytek HUDu (značky ve světě) nesmí prosvítat
	}
	if (GAchT > 0.0 && GAchT != GAchUmgT) // UMG: WBP_AchievementToast (graf v Blueprintu); bez něj se okno kreslí níže plátnem
	{
		GAchUmgT = GAchT;
		if (UClass* Cls = ULunarToastWidget::BlueprintClass())
		{
			if (ULunarToastWidget* Tw = CreateWidget<ULunarToastWidget>(PC, Cls))
			{
				Tw->AddToViewport(60);
				Tw->ShowToast(FText::FromString(TEXT("ACHIEVEMENT ODEMČEN")), FText::FromString(GAchName[GAchId]), FText::FromString(GAchText[GAchId]), UiTex(GAchIcon[GAchId]));
				GAchT = -1.0;
			}
		}
	}
	if (const double Age = FPlatformTime::Seconds() - GAchT; GAchT > 0.0 && Age < 6.0) // achievement vpravo nahoře, před ostatními překryvy
	{
		const float S = Canvas->SizeY / 720.f, A = FMath::Clamp(FMath::Min(Age, 6.0 - Age) * 3.0, 0.0, 1.0), W = 380.f * S, Hh = 96.f * S, X = Canvas->SizeX - W - 24.f * S, Y = 70.f * S - (1.f - A) * 40.f * S;
		UFont* F = ALunarHUD::TermFont();
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.92f * A), X - 3.f * S, Y - 3.f * S, W + 6.f * S, Hh + 6.f * S);
		DrawRect(FLinearColor(0.95f, 0.78f, 0.3f, A), X, Y, W, Hh);
		DrawRect(FLinearColor(0.06f, 0.06f, 0.08f, A), X + 3.f * S, Y + 3.f * S, W - 6.f * S, Hh - 6.f * S);
		if (UTexture2D* T = UiTex(GAchIcon[GAchId])) { DrawTexture(T, X + 8.f * S, Y + 8.f * S, 80.f * S, 80.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(1, 1, 1, A)); }
		DrawText(TEXT("ACHIEVEMENT ODEMČEN"), FLinearColor(0.95f, 0.78f, 0.3f, A), X + 100.f * S, Y + 10.f * S, F, 0.5f * S);
		DrawText(GAchName[GAchId], FLinearColor(1, 1, 1, A), X + 100.f * S, Y + 34.f * S, F, 0.62f * S);
		DrawText(GAchText[GAchId], FLinearColor(0.7f, 0.7f, 0.7f, A), X + 100.f * S, Y + 64.f * S, F, 0.45f * S);
	}

	const float S = Canvas->SizeY / 720.f;
	UFont* Font = ALunarHUD::TermFont();
	// paleta (stejná jako ikony v Tools/make_ui_icons.py): tmavé grafitové panely do modra, oranžová značky, zlatá pro kredity
	// (barvy jsou lineární, plátno je převádí do sRGB: 0.03 vypadá jako tmavě šedá 47/255)
	// HUD v2 (Tools/make_ui_crt.py): panely nesou barvu v textuře (Panel = bílý odstín), text v teplém fosforu, akcent jantar
	const FLinearColor Panel(1.f, 1.f, 1.f, 0.96f), PanelFlat(0.02f, 0.022f, 0.018f, 0.94f), Row(0.04f, 0.033f, 0.02f, 0.62f), Light(0.93f, 0.88f, 0.74f),
		Dim(0.62f, 0.57f, 0.47f), Orange(0.92f, 0.68f, 0.3f), Blue(0.3f, 0.6f, 0.9f), Green(0.45f, 0.95f, 0.5f),   // styl QD: akcent stařené zlato
		Dark(0.012f, 0.012f, 0.01f), Border(0.42f, 0.35f, 0.24f), Red(0.92f, 0.22f, 0.12f),
		Header(0.07f, 0.045f, 0.015f), Chip(0.008f, 0.008f, 0.006f, 0.9f), Cyan(0.4f, 0.78f, 0.96f);

	auto Rect = [&](const FLinearColor& C, float X, float Y, float W, float H) { DrawRect(C, X * S, Y * S, W * S, H * S); };
	// rozpad HUD: Písař blízko, klepání na komoru, kráter, dusíš se -> písmena se přehazují, ukazatele lžou, obraz se trhá
	float Gl = 0.f;
	if (const ALunarScribe* GSc = ALunarScribe::Get(GetWorld())) { Gl = GSc->HudGlitch(PC->GetPawn()); }
	if (const AMyProjectCharacter* GMe = Cast<AMyProjectCharacter>(PC->GetPawn()); GMe && GMe->O2 < 20.f && GMe->O2 > 0.f) { Gl = FMath::Max(Gl, 0.25f); }
	if (Eco->IsMenuOpen() || Eco->StationMenu != 0) { Gl = 0.f; }
	auto Text = [&](const FString& T0, float X, float Y, const FLinearColor& C, float Scale)   // stín pro čitelnost přes scénu
	{
		FString T = T0; float Jx = 0.f;
		if (Gl > 0.02f && FMath::FRand() < Gl * 0.6f)
		{
			static const TCHAR* Gc = TEXT("#%&@$*?/\\|");
			for (int32 K = 0; K < T.Len(); ++K) { if (T[K] != TEXT(' ') && FMath::FRand() < Gl * 0.35f) { T[K] = Gc[FMath::RandRange(0, 9)]; } }
			Jx = FMath::FRandRange(-5.f, 5.f) * Gl;
		}
		DrawText(T, FLinearColor(0.f, 0.f, 0.f, C.A * 0.75f), (X + Jx) * S + 1.5f * S, Y * S + 1.5f * S, Font, Scale * S); DrawText(T, C, (X + Jx) * S, Y * S, Font, Scale * S);
	};
	// zaoblené panely z dlaždice 96 px (rohy 24 px) roztažené na 9 dílů; bez textury záložně obyčejný obdélník
	auto Nine = [&](const TCHAR* Name, const FLinearColor& C, float X, float Y, float W, float H, float R) -> bool
	{
		UTexture2D* T = UiTex(Name);
		if (!T) { return false; }
		const float K = FMath::Min(R, FMath::Min(W, H) * 0.5f);
		const float Xs[4] = { X, X + K, X + W - K, X + W }, Ys[4] = { Y, Y + K, Y + H - K, Y + H }, Us[4] = { 0.f, 0.25f, 0.75f, 1.f };
		for (int32 I = 0; I < 3; ++I)
		{
			for (int32 J = 0; J < 3; ++J)
			{
				const float CW = Xs[I + 1] - Xs[I], CH = Ys[J + 1] - Ys[J];
				if (CW > 0.01f && CH > 0.01f) { DrawTexture(T, Xs[I] * S, Ys[J] * S, CW * S, CH * S, Us[I], Us[J], Us[I + 1] - Us[I], Us[J + 1] - Us[J], C); }
			}
		}
		return true;
	};
	// ---------- styl QD pro okna (menu, pauza, obchody, stanice, inventář): černý kámen, dvojitý kostěný rám, rohové kování ----------
	const FLinearColor QBone(0.8f, 0.74f, 0.6f, 0.92f), QBoneDim(0.8f, 0.74f, 0.6f, 0.32f), QStone(0.026f, 0.023f, 0.02f, 0.95f);
	auto QCorners = [&](const FLinearColor& C, float X, float Y, float W, float H, float K)   // kování v rozích: čtvereček s tmavým středem
	{
		for (int32 Cn = 0; Cn < 4; ++Cn)
		{
			const float Cx = Cn % 2 ? X + W - K + 2.f : X - 2.f, Cy = Cn / 2 ? Y + H - K + 2.f : Y - 2.f;
			Rect(C, Cx, Cy, K, K); Rect(Dark, Cx + K * 0.3f, Cy + K * 0.3f, K * 0.4f, K * 0.4f);
		}
	};
	auto Box = [&](const FLinearColor& C, float X, float Y, float W, float H, float R = 10.f)
	{
		(void)R; (void)Nine;
		if (C == Panel) // okno: kámen, vnější kostěná linka 2 px, vnitřní tenká, kování v rozích, ozdoba uprostřed horní hrany
		{
			Rect(QStone, X, Y, W, H);
			Rect(QBone, X, Y, W, 2); Rect(QBone, X, Y + H - 2, W, 2); Rect(QBone, X, Y, 2, H); Rect(QBone, X + W - 2, Y, 2, H);
			if (W > 40.f && H > 30.f) { Rect(QBoneDim, X + 5, Y + 5, W - 10, 1); Rect(QBoneDim, X + 5, Y + H - 6, W - 10, 1); Rect(QBoneDim, X + 5, Y + 5, 1, H - 10); Rect(QBoneDim, X + W - 6, Y + 5, 1, H - 10); }
			QCorners(QBone, X, Y, W, H, H > 60.f ? 9.f : 6.f);
			if (W >= 300.f && H >= 120.f) // kosočtverec s linkami uprostřed horní hrany
			{
				const float Mx = X + W * 0.5f;
				for (int32 K = 0; K < 5; ++K) { Rect(QBone, Mx - K, Y - 4 + K, 2 * K + 1, 1); Rect(QBone, Mx - K, Y + 4 - K, 2 * K + 1, 1); }
				Rect(QBone, Mx - 40, Y - 1, 30, 1); Rect(QBone, Mx + 10, Y - 1, 30, 1);
			}
			if (W >= 300.f && H >= 200.f) { Crt.Rects.Add(FVector4f(X * S, Y * S, W * S, H * S)); }
		}
		else { Rect(C, X, Y, W, H); if (C.A > 0.5f) { Rect(QBoneDim, X, Y, W, 1); Rect(QBoneDim, X, Y + H - 1, W, 1); } }   // dlaždice / čip
	};
	auto Frame = [&](const FLinearColor& C, float X, float Y, float W, float H, float R = 10.f)
	{
		(void)R;
		Rect(C, X, Y, W, 2); Rect(C, X, Y + H - 2, W, 2); Rect(C, X, Y, 2, H); Rect(C, X + W - 2, Y, 2, H);
		QCorners(C, X, Y, W, H, 5.f);
	};
	auto Shadow = [&](float X, float Y, float W, float H) { Nine(TEXT("shadow"), FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 16, Y - 10, W + 32, H + 32, 32.f); };
	const FLinearColor Phos(0.9f, 0.84f, 0.7f);   // ikony kostěné (styl QD)
	auto Icon = [&](const TCHAR* Name, float X, float Y, float Sz, const FLinearColor& C = FLinearColor(0.9f, 0.84f, 0.7f))
	{
		UTexture2D* T = UiTex(*(FString(Name) + TEXT("_m")));   // fosforová (šedá) verze z make_ui_crt.py, jinak barevná
		if (!T) { T = UiTex(Name); }
		if (T) { DrawTexture(T, X * S, Y * S, Sz * S, Sz * S, 0.f, 0.f, 1.f, 1.f, C); }
	};

	float MX = 0.f, MY = 0.f;
	PC->GetMousePosition(MX, MY);
	const bool bClick = (bPause || bInventory || Eco->IsShopOpen() || Eco->IsMenuOpen() || Eco->StationMenu != 0) && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	auto Button = [&](float X, float Y, float W, float H, const FString& Label, bool bOn, const FLinearColor& Fill) -> bool   // CRT tlačítko: černé sklo, rámeček v barvě, při najetí rozsvícené
	{
		const bool bHover = MX >= X * S && MX <= (X + W) * S && MY >= Y * S && MY <= (Y + H) * S;
		const FLinearColor Acc = bOn ? Fill : Dim;
		Box(Chip, X, Y, W, H, 6.f);
		if (bOn && bHover) { Box(FLinearColor(Acc.R, Acc.G, Acc.B, 0.9f), X + 2, Y + 2, W - 4, H - 4, 5.f); }
		else if (bOn) { Rect(FLinearColor(Acc.R, Acc.G, Acc.B, 0.12f), X + 3, Y + 3, W - 6, H - 6); }
		Frame(bOn ? Acc : Border, X, Y, W, H, 6.f);
		float TW = 0.f, TH = 0.f;
		const FString L = bOn && bHover ? TEXT("» ") + Label + TEXT(" «") : Label;
		GetTextSize(L, TW, TH, Font, 0.7f * S);
		DrawText(L, bOn ? (bHover ? Dark : Acc) : Dim, X * S + (W * S - TW) * 0.5f, Y * S + (H * S - TH) * 0.5f, Font, 0.7f * S);
		return bOn && bClick && bHover;
	};

	// ---------- menu: hlavní (při startu, CRT úvod), pauza (ESC nebo P) a společná stránka Nastavení ----------
	const float VW = Canvas->SizeX / S;                                  // šířka plátna v jednotkách 720p
	const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const double Now = GetWorld()->GetRealTimeSeconds();
	auto MTextW = [&](const FString& T, float Sc) { float W = 0.f, H = 0.f; GetTextSize(T, W, H, Font, Sc * S); return W / S; };
	auto Center = [&](const FString& T, float Y, const FLinearColor& C, float Sc) { Text(T, (VW - MTextW(T, Sc)) * 0.5f, Y, C, Sc); };
	auto Scanlines = [&](float A) { for (float Yp = 0.f; Yp < Canvas->SizeY; Yp += 3.f) { DrawRect(FLinearColor(0.f, 0.f, 0.f, A), 0.f, Yp, Canvas->SizeX, 1.f); } };
	auto Big = [&](float X, float Y, float W, const FString& Label) { return Button(X, Y, W, 46, Label, true, Orange); };
	auto Quit = [&]() { Eco->SaveToSlot(); UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false); };
	auto CloseMenus = [&]()
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
		LunarSettings::ApplyNextFrame(GetWorld());
	};
	// Nastavení (hlavní menu i pauza); vrací true, když se kliklo na ZPĚT
	auto SettingsPage = [&](float X0, float Y0) -> bool
	{
		LunarSettings::FValues& V = LunarSettings::Get();
		bool bChanged = false;
		static uint64 LastFrame = 0; static bool bArmed = false;                 // posuvníky reagují až na nový stisk (ne na klik, který stránku otevřel)
		if (GFrameCounter - LastFrame > 1) { bArmed = false; }
		LastFrame = GFrameCounter;
		if (!bDown) { bArmed = true; }
		Shadow(X0, Y0 - 30, 600, 650);
		Box(Panel, X0, Y0 - 30, 600, 650, 18.f);
		Text(FString(TEXT("> NASTAVENÍ")) + (FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.f) < 0.5f ? TEXT("_") : TEXT(" ")), X0 + 24, Y0 - 14, Orange, 1.0f);
		Rect(FLinearColor(0.55f, 0.42f, 0.2f), X0 + 24, Y0 + 26, 552, 2);
		auto Label = [&](int32 I, const TCHAR* L) { Text(L, X0 + 28, Y0 + 46 + I * 46, Light, 0.62f); return Y0 + 40 + I * 46; };
		auto Slider = [&](float Y, float& Val, float Lo, float Hi, const FString& Shown)   // CRT: řada dílků jako ukazatel úrovně
		{
			const float BX = X0 + 250, BW = 230;
			const float K = (Val - Lo) / (Hi - Lo);
			for (int32 Q = 0; Q < 20; ++Q) { const bool bOn = (Q + 0.5f) / 20.f <= K; Rect(bOn ? Orange : FLinearColor(0.12f, 0.09f, 0.05f), BX + Q * 11.5f, Y + 8, 9, 20); }
			Text(Shown, BX + BW + 14, Y + 6, Light, 0.6f);
			if (bArmed && bDown && MX >= (BX - 8) * S && MX <= (BX + BW + 8) * S && MY >= (Y - 2) * S && MY <= (Y + 34) * S)
			{
				const float NV = FMath::Lerp(Lo, Hi, FMath::Clamp((MX / S - BX) / BW, 0.f, 1.f));
				if (!FMath::IsNearlyEqual(NV, Val, 0.001f)) { Val = NV; bChanged = true; }
			}
		};
		auto Toggle = [&](float Y, bool& B, const TCHAR* On, const TCHAR* Off) { if (Button(X0 + 250, Y, 206, 36, B ? On : Off, true, B ? Orange : Dim)) { B = !B; bChanged = true; } };
		{
			const float Y = Label(0, TEXT("Rozlišení"));
			const FIntPoint R = LunarSettings::Resolutions()[V.Res];
			if (Button(X0 + 250, Y, 36, 36, TEXT("<"), true, Dim)) { V.Res = (V.Res + LunarSettings::Resolutions().Num() - 1) % LunarSettings::Resolutions().Num(); bChanged = true; }
			const FString Rs = FString::Printf(TEXT("%d × %d"), R.X, R.Y);
			Text(Rs, X0 + 286 + (134 - MTextW(Rs, 0.6f)) * 0.5f, Y + 6, Light, 0.6f);
			if (Button(X0 + 420, Y, 36, 36, TEXT(">"), true, Dim)) { V.Res = (V.Res + 1) % LunarSettings::Resolutions().Num(); bChanged = true; }
		}
		{ // po přepnutí okna 1,5 s nic: přepnutí posílá do hry znovu klik a režim se točil dokola
			static double WinLock = 0.0; bool B = V.bFullscreen;
			Toggle(Label(1, TEXT("Režim okna")), B, TEXT("CELÁ OBRAZOVKA"), TEXT("OKNO"));
			if (B != V.bFullscreen) { if (Now >= WinLock) { V.bFullscreen = B; WinLock = Now + 1.5; } }
		}
		Slider(Label(2, TEXT("Zorné pole (FOV)")), V.Fov, 60.f, 120.f, FString::Printf(TEXT("%.0f°"), V.Fov));
		Slider(Label(3, TEXT("Citlivost myši")), V.Sens, 0.2f, 3.f, FString::Printf(TEXT("%.1f×"), V.Sens));
		Slider(Label(4, TEXT("Jas")), V.Bright, -1.5f, 1.5f, FString::Printf(TEXT("%+.1f"), V.Bright));
		Slider(Label(5, TEXT("Velikost písma")), V.Ui, 0.8f, 1.3f, FString::Printf(TEXT("%.0f %%"), V.Ui * 100.f));
		Toggle(Label(6, TEXT("Ambientní zvuky")), V.bAmbient, TEXT("ZAPNUTO"), TEXT("VYPNUTO"));
		Slider(Label(7, TEXT("Hudba")), V.Music, 0.f, 1.f, FString::Printf(TEXT("%.0f %%"), V.Music * 100.f));
		Slider(Label(8, TEXT("Zvukové efekty")), V.Sfx, 0.f, 1.f, FString::Printf(TEXT("%.0f %%"), V.Sfx * 100.f));
		Toggle(Label(9, TEXT("Retro filtr")), V.bRetro, TEXT("ZAPNUTO"), TEXT("VYPNUTO"));
		{
			static const TCHAR* const Styles[4] = { TEXT("VHS"), TEXT("PSX"), TEXT("ČERNOBÍLÝ"), TEXT("KRONIKA") };
			const float Y = Label(10, TEXT("Styl filtru"));
			if (Button(X0 + 250, Y, 36, 36, TEXT("<"), true, Dim)) { V.Retro = (V.Retro + 3) % 4; bChanged = true; }
			const FString St = Styles[V.Retro];
			Text(St, X0 + 286 + (134 - MTextW(St, 0.6f)) * 0.5f, Y + 6, V.bRetro ? Light : Dim, 0.6f);
			if (Button(X0 + 420, Y, 36, 36, TEXT(">"), true, Dim)) { V.Retro = (V.Retro + 1) % 4; bChanged = true; }
		}
		if (GIsEditor) { Text(TEXT("rozlišení a režim okna platí až ve spuštěné hře"), X0 + 28, Y0 + 568, Dim, 0.45f); }
		if (bChanged) { LunarSettings::Save(); LunarSettings::ApplyNextFrame(GetWorld()); }   // ne uprostřed kreslení: změna okna shazovala hru
		return Button(X0 + 440, Y0 + 566, 136, 40, TEXT("ZPĚT"), true, Orange);
	};
	// tři pozice uložení; Load = jen načítání (pauza), jinak hlavní menu (nová hra, mazání)
	auto SlotsPage = [&](float X0, float Y0, bool bLoad) -> int32 // vrací zvolenou pozici, -1 = zpět, 0 = nic
	{
		Shadow(X0, Y0, 560, 440);
		Box(Panel, X0, Y0, 560, 440, 18.f);
		Rect(Orange, X0 + 20, Y0, 520, 4);
		Text(bLoad ? TEXT("NAČÍST HRU") : TEXT("HRÁT"), X0 + 24, Y0 + 18, Light, 1.1f);
		Text(bLoad ? TEXT("Neuložený postup od posledního uložení se ztratí.") : TEXT("Vyber pozici uložení (myš nebo klávesy 1-3)"), X0 + 24, Y0 + 62, Dim, 0.6f);
		static const FKey Num[3] = { EKeys::One, EKeys::Two, EKeys::Three };
		int32 Picked = 0;
		for (int32 I = 0; I < 3; ++I)
		{
			const float Y = Y0 + 96 + I * 98;
			const FString Info = Eco->GetSlotInfo(I + 1);
			Box(Row, X0 + 24, Y, 512, 86, 12.f);
			Frame(Border, X0 + 24, Y, 512, 86, 12.f);
			Text(FString::Printf(TEXT("POZICE %d%s"), I + 1, bLoad && Eco->GetSlot() == I + 1 ? TEXT("  (právě hraješ)") : TEXT("")), X0 + 40, Y + 12, Orange, 0.7f);
			Text(Info.IsEmpty() ? FString(TEXT("prázdná")) : Info, X0 + 40, Y + 46, Info.IsEmpty() ? Dim : Light, 0.65f);
			if (bLoad && Info.IsEmpty()) { continue; }
			if (Button(X0 + 290, Y + 23, 120, 40, FString::Printf(TEXT("%s [%d]"), bLoad ? TEXT("NAČÍST") : Info.IsEmpty() ? TEXT("NOVÁ HRA") : TEXT("HRÁT"), I + 1), true, Orange) || PC->WasInputKeyJustPressed(Num[I])) { Picked = I + 1; }
			if (!bLoad && !Info.IsEmpty() && Button(X0 + 420, Y + 23, 104, 40, ArmedDelete == I + 1 ? TEXT("POTVRDIT?") : TEXT("SMAZAT"), true, Red))
			{
				if (ArmedDelete == I + 1) { Eco->DeleteSlot(I + 1); ArmedDelete = 0; } else { ArmedDelete = I + 1; }
			}
		}
		if (Button(X0 + 400, Y0 + 392, 136, 40, TEXT("ZPĚT"), true, Dim) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) { return -1; }
		return Picked;
	};

	if (Eco->IsMenuOpen())
	{
		static int32 AutoSlot = -1; // testy a snímky: -lunarslot=9 přeskočí menu (vlastní pozice, hráčovy 1-3 nechá být)
		if (AutoSlot < 0) { AutoSlot = 0; FParse::Value(FCommandLine::Get(), TEXT("lunarslot="), AutoSlot); }
		if (AutoSlot > 0) { Eco->PlaySlot(AutoSlot); AutoSlot = 0; CloseMenus(); return; }
		if (!UGameplayStatics::IsGamePaused(GetWorld()))
		{
			UGameplayStatics::SetGamePaused(GetWorld(), true);
			PC->bShowMouseCursor = true;
			FInputModeGameAndUI Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		// úvod: hudba pomalu nabíhá, CRT problesknutí -> titulní obrázek, druhé problesknutí -> volby (klik/Enter úvod přeskočí)
		constexpr double TBanner = 2.6, TFlick = 4.9, TOptions = 5.25;
		if (MenuT0 < 0.0)
		{
			MenuT0 = Now; MenuPage = 0;
			USoundBase* MM = LunarAudio::Load(TEXT("music_menu"));                                // vlastní hudba menu (ElevenLabs), záložně hlavní téma
			if (USoundBase* M = MM ? MM : LunarAudio::Load(TEXT("music_main")))
			{
				MenuMusic = UGameplayStatics::CreateSound2D(this, M, 1.f, 1.f, 0.f, nullptr, true, false);
				if (MenuMusic) { MenuMusic->bIsUISound = true; LunarAudio::Track(MenuMusic, 0.6f, 0); MenuMusic->FadeIn(6.f, 1.f); }
			}
		}
		static double TL = 3.4;   // logo LUNAR DUST CO. (jen při prvním spuštění menu)
		double T = Now - MenuT0 - TL;
		if (T < 0.0) // logo: CRT čára, pak pruh „koštěte“ zleva doprava odkryje logo, chvíli drží a zhasne
		{
			const double LT = T + TL;
			static bool bLogoSnd = false;
			if (!bLogoSnd && LT > 0.35) { bLogoSnd = true; LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.35f, 0.6f); }
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0, 0, Canvas->SizeX, Canvas->SizeY);
			if (UTexture2D* Lg = UiTex(TEXT("logo_ldc")))
			{
				const float LW = 760.f, LH = 380.f, LX = (VW - LW) * 0.5f, LY = (720.f - LH) * 0.5f;
				const float Rev = FMath::Clamp(static_cast<float>((LT - 0.4) / 1.2), 0.f, 1.f);                   // odkryto zleva
				const float Fade = FMath::Clamp(static_cast<float>((TL - LT) / 0.5), 0.f, 1.f) * FMath::Clamp(static_cast<float>(LT / 0.3), 0.f, 1.f);
				const float Fl = 0.9f + 0.1f * FMath::FRand();
				DrawTexture(Lg, LX * S, LY * S, LW * Rev * S, LH * S, 0.f, 0.f, Rev, 1.f, FLinearColor(Fl, Fl * 0.92f, Fl * 0.8f, Fade));
				if (Rev > 0.f && Rev < 1.f) // jiskřivý pruh na čele odkrývání (jako zametač) a zvířený prach
				{
					Rect(FLinearColor(1.f, 0.85f, 0.55f, 0.9f), LX + LW * Rev - 3.f, LY - 20.f, 6.f, LH + 40.f);
					for (int32 K = 0; K < 14; ++K) { Rect(FLinearColor(1.f, 0.75f, 0.4f, FMath::FRand()), LX + LW * Rev - FMath::FRandRange(0.f, 60.f), LY + FMath::FRandRange(0.f, LH), 3.f, 3.f); }
				}
				if (LT > 1.8) { Center(TEXT("uvádí"), LY + LH + 18.f, FLinearColor(0.75f, 0.5f, 0.2f, Fade), 0.7f); }
			}
			if (bClick || PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) { MenuT0 = Now - TL; }
			Scanlines(0.25f);
			return;
		}
		if (TL > 0.0) { MenuT0 += TL; TL = 0.0; T = Now - MenuT0; }   // logo jen jednou za spuštění hry
		if (T < TOptions && (bClick || PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar))) { MenuT0 = Now - TOptions; T = TOptions; }
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0, 0, Canvas->SizeX, Canvas->SizeY);
		const FLinearColor MAm(1.f, 0.62f, 0.16f), MPh(0.95f, 0.86f, 0.62f), MDim(0.55f, 0.42f, 0.2f);
		if (T < TBanner) // zapnutí monitoru a bootovací výpis terminálu zametače
		{
			const float On = FMath::Clamp(static_cast<float>(T) / 0.3f, 0.f, 1.f);
			if (On < 1.f) { Rect(FLinearColor(1.f, 0.8f, 0.5f, 1.f - On), 0.f, 358.f - 2.f, VW, 4.f + On * 20.f); }
			static const TCHAR* Boot[7] = { TEXT("LUNAR DUST CO.  TERMINÁL ZAMETAČE  v2.12"), TEXT("KONTROLA PAMĚTI ........ 640 kB OK"), TEXT("SPOJENÍ SE ZÁKLADNOU JIŽNÍ PÓL ........ OK"),
				TEXT("TLAK V KOMOŘE ........ 0.97 atm"), TEXT("POSÁDKA: 4 ........ ODPOVÍDÁ: 0"), TEXT("SMĚNA 212 ........ PŘIDĚLENA"), TEXT("SPOUŠTÍM...") };
			const int32 Chars = static_cast<int32>((T - 0.3) * 150.0);
			int32 Used = 0;
			for (int32 I = 0; I < 7 && Chars > Used; ++I)
			{
				const FString L(Boot[I]);
				Text(L.Left(Chars - Used), 80.f, 120.f + I * 34.f, I == 4 ? FLinearColor(1.f, 0.3f, 0.15f) : I == 0 ? MAm : MPh, 0.75f);
				Used += L.Len() + 6;
			}
			Scanlines(0.25f);
		}
		float BH = 0.f;
		if (T >= TBanner)
		{
			UTexture2D* B = UiTex(TEXT("menu_bg"));   // snímek z enginu (lunar.trailer menubg), záložně starý banner
			if (!B) { B = UiTex(TEXT("title_banner")); }
			if (B)
			{
				const float Asp = static_cast<float>(B->GetSizeX()) / FMath::Max(1, B->GetSizeY());
				const float BW = FMath::Max(VW, 720.f * Asp);                                                 // přes celou obrazovku (přebytek se ořízne)
				BH = BW / Asp;
				const float BX = VW - BW, BY = (720.f - BH) * 0.5f;                                         // ořezává se zleva (scéna je vpravo)
				const float On = FMath::Clamp(static_cast<float>(T - TBanner) / 0.32f, 0.f, 1.f);       // CRT zapnutí: svislé rozevření ze svítící čáry
				const float Kh = FMath::Max(0.012f, On * On);
				const float Glitch = (T > TFlick && T < TFlick + 0.35) ? 1.f : 0.f;                          // druhé problesknutí
				const float Off = Glitch * FMath::FRandRange(-18.f, 18.f);
				const float Lum = 0.95f + 0.05f * FMath::FRand() - Glitch * FMath::FRandRange(0.f, 0.5f);
				DrawTexture(B, (BX + Off) * S, (BY + BH * 0.5f * (1.f - Kh)) * S, BW * S, BH * Kh * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum, Lum, Lum));
				if (On < 1.f) { Rect(FLinearColor(1.f, 1.f, 1.f, 1.f - On), BX, BY + BH * 0.5f - 2.f - BH * 0.5f * Kh, BW, 4.f + BH * Kh); }
				if (Glitch > 0.f)
				{
					for (int32 K = 0; K < 6; ++K) { Rect(FLinearColor(1.f, 1.f, 1.f, FMath::FRandRange(0.05f, 0.35f)), 0, FMath::FRandRange(0.f, 720.f), VW, FMath::FRandRange(2.f, 14.f)); }
					DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.25f * FMath::FRand()), 0, 0, Canvas->SizeX, Canvas->SizeY);
				}
			}
		}
		if (T >= TOptions)
		{
			// karty konců a tajemství (stránka ARCHIV, MenuPage 4): zamčené s otazníkem, po najetí nápověda
			int32 Mask = 0; GConfig->GetInt(TEXT("Lunar"), TEXT("Ach"), Mask, GGameUserSettingsIni);
			struct FCard { int32 Ach; const TCHAR* Hint; };
			static const FCard Ends[6] = { { 0, TEXT("Ukliď celý Měsíc a zavolej si odvoz.") }, { 3, TEXT("Něco zvoní v dálce. Nech ho přijít třikrát.") }, { 4, TEXT("Některé vzorky by se neměly jíst. Hlavně ne v noci.") }, { 6, TEXT("Rádio ti po týdnu řekne pravdu. Pak se tě na něco zeptá.") }, { 7, TEXT("Přečti, co píše do prachu. Pak ho vyfoť tam, kde je ticho.") }, { 8, TEXT("Najdi, co z nich zbylo. Kartáčkem, ne vysavačem.") } };
			static const FCard Secr[3] = { { 1, TEXT("Tlačítko ve skříňce jede jen dolů.") }, { 2, TEXT("Na odvrácené straně je trůn.") }, { 5, TEXT("Tři kazety. Jedna svítí modře.") } };
			int32 GotAll = 0; for (const FCard& Cd : Ends) { GotAll += (Mask & (1 << Cd.Ach)) ? 1 : 0; } for (const FCard& Cd : Secr) { GotAll += (Mask & (1 << Cd.Ach)) ? 1 : 0; }
			const float Fade = FMath::Clamp(static_cast<float>(T - TOptions) / 0.35f, 0.f, 1.f);
			auto Diamond = [&](float Cx, float Cy, int32 R, const FLinearColor& C) { for (int32 K = 0; K <= R; ++K) { Rect(C, Cx - K, Cy - R + K, 2 * K + 1, 1); Rect(C, Cx - K, Cy + R - K, 2 * K + 1, 1); } };
			if (MenuPage == 0) // styl QD: logo v kostěném rámu vlevo nahoře, volby pod ním, ARCHIV jako ikona vlevo dole, scéna vpravo
			{
				// ztmavení levé části (čitelnost přes obrázek)
				for (int32 K = 0; K < 24; ++K) { Rect(FLinearColor(0.f, 0.f, 0.f, 0.6f * (1.f - K / 24.f) * Fade), K * 22.f, 0.f, 22.f, 720.f); }
				// logo
				{
					const FString L = TEXT("THE LAST SWEEP"), Sub = TEXT("LUNAR DUST CO.  •  SMĚNA 212");
					const float LX = 56.f, LY = 58.f, Tw = HoloTextW(L, 2.3f), Pw = Tw + 96.f, Ph = 132.f;
					const FLinearColor B(QBone.R, QBone.G, QBone.B, 0.95f * Fade), Bd(QBone.R, QBone.G, QBone.B, 0.35f * Fade);
					Rect(FLinearColor(0.f, 0.f, 0.f, 0.5f * Fade), LX, LY, Pw, Ph);
					Rect(B, LX, LY, Pw, 2.f); Rect(B, LX, LY + Ph - 2.f, Pw, 2.f); Rect(B, LX, LY, 2.f, Ph); Rect(B, LX + Pw - 2.f, LY, 2.f, Ph);
					Rect(Bd, LX + 6.f, LY + 6.f, Pw - 12.f, 1.f); Rect(Bd, LX + 6.f, LY + Ph - 7.f, Pw - 12.f, 1.f); Rect(Bd, LX + 6.f, LY + 6.f, 1.f, Ph - 12.f); Rect(Bd, LX + Pw - 7.f, LY + 6.f, 1.f, Ph - 12.f);
					QCorners(B, LX, LY, Pw, Ph, 10.f);
					Diamond(LX + Pw * 0.5f, LY, 5, B);
					HoloText(L, LX + 48.f, LY + 14.f, FLinearColor(0.93f, 0.88f, 0.74f, Fade), 2.3f);
					Rect(Bd, LX + 30.f, LY + Ph - 40.f, Pw - 60.f, 1.f);
					Text(Sub, LX + (Pw - MTextW(Sub, 0.6f)) * 0.5f, LY + Ph - 33.f, FLinearColor(Orange.R, Orange.G, Orange.B, 0.9f * Fade), 0.6f);
				}
				// volby
				static const TCHAR* const Labels[4] = { TEXT("HRÁT"), TEXT("NASTAVENÍ"), TEXT("TITULKY"), TEXT("VYPNOUT") };
				static int32 MSel = 0;
				const float OX = 56.f, OY = 238.f, OW = 330.f, OH = 236.f;
				Box(Panel, OX, OY, OW, OH, 14.f);
				Text(TEXT("HLAVNÍ NABÍDKA"), OX + 26.f, OY + 16.f, FLinearColor(Orange.R, Orange.G, Orange.B, Fade), 0.7f);
				Rect(QBoneDim, OX + 22.f, OY + 44.f, OW - 44.f, 1.f);
				if (PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::S)) { MSel = (MSel + 1) % 4; }
				if (PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::W)) { MSel = (MSel + 3) % 4; }
				int32 Pick = -1;
				static const FKey NumK[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
				for (int32 I = 0; I < 4; ++I)
				{
					const float Y = OY + 56.f + I * 42.f;
					const bool bHover = MX >= OX * S && MX <= (OX + OW) * S && MY >= Y * S && MY <= (Y + 38.f) * S;
					if (bHover && (FMath::Abs(MX - LastMX) + FMath::Abs(MY - LastMY)) > 0.5f) { MSel = I; }
					if (bHover && bClick) { Pick = I; }
					if (PC->WasInputKeyJustPressed(NumK[I])) { Pick = I; }
					if (MSel == I) // vybraná: zlatý pruh s kosočtvercem a linkou
					{
						Rect(FLinearColor(Orange.R, Orange.G, Orange.B, 0.16f * Fade), OX + 16.f, Y, OW - 32.f, 38.f);
						Rect(FLinearColor(Orange.R, Orange.G, Orange.B, 0.9f * Fade), OX + 16.f, Y, 3.f, 38.f);
						Diamond(OX + 34.f, Y + 19.f, 5, FLinearColor(Orange.R, Orange.G, Orange.B, Fade));
					}
					Text(Labels[I], OX + 52.f, Y + 7.f, MSel == I ? FLinearColor(0.97f, 0.92f, 0.8f, Fade) : FLinearColor(Dim.R, Dim.G, Dim.B, Fade), 0.82f);
					Text(FString::Printf(TEXT("%d"), I + 1), OX + OW - 44.f, Y + 9.f, FLinearColor(QBone.R, QBone.G, QBone.B, 0.35f * Fade), 0.6f);
				}
				LastMX = MX; LastMY = MY;
				if (PC->WasInputKeyJustPressed(EKeys::Enter) && T > TOptions + 0.3) { Pick = MSel; }
				if (Pick >= 0) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 2.f); }
				if (Pick == 0) { MenuPage = 1; }
				else if (Pick == 1) { MenuPage = 2; }
				else if (Pick == 2) { MenuPage = 3; MenuT0 = Now - TOptions; }
				else if (Pick == 3) { Quit(); }
				if (ALunarDayOne::Unlocked() && Button(OX, OY + OH + 16.f, OW, 40.f, TEXT("DEN 1  /  O 212 DNÍ DŘÍV"), true, Red)) // kapitola po kterémkoli konci
				{
					ALunarDayOne::bPending = true;
					Eco->DeleteSlot(7); Eco->PlaySlot(7);
					ArmedDelete = 0; MenuT0 = -1.0;
					if (MenuMusic) { MenuMusic->FadeOut(1.5f, 0.f); MenuMusic = nullptr; }
					CloseMenus();
					return;
				}
				// ARCHIV: ikona vlevo dole (konce a tajemství se otevřou po kliknutí nebo klávesou A)
				{
					const float AX = 56.f, AY = 720.f - 112.f, AS = 64.f;
					const bool bHover = MX >= AX * S && MX <= (AX + AS + 190.f) * S && MY >= AY * S && MY <= (AY + AS) * S;
					Rect(FLinearColor(QStone.R, QStone.G, QStone.B, 0.95f * Fade), AX, AY, AS, AS);
					Frame(bHover ? FLinearColor(Orange.R, Orange.G, Orange.B, Fade) : FLinearColor(QBone.R, QBone.G, QBone.B, 0.9f * Fade), AX, AY, AS, AS);
					int32 Shown = -1; for (const FCard& Cd : Ends) { if (Shown < 0 && (Mask & (1 << Cd.Ach))) { Shown = Cd.Ach; } }
					if (UTexture2D* Tx = Shown >= 0 ? UiTex(GAchIcon[Shown]) : nullptr) { DrawTexture(Tx, (AX + 8.f) * S, (AY + 8.f) * S, 48.f * S, 48.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(1, 1, 1, Fade)); }
					else { Diamond(AX + AS * 0.5f, AY + AS * 0.5f, 16, FLinearColor(QBone.R, QBone.G, QBone.B, 0.5f * Fade)); Diamond(AX + AS * 0.5f, AY + AS * 0.5f, 9, FLinearColor(QStone.R, QStone.G, QStone.B, Fade)); }
					Text(TEXT("ARCHIV"), AX + AS + 16.f, AY + 8.f, bHover ? FLinearColor(Orange.R, Orange.G, Orange.B, Fade) : FLinearColor(0.93f, 0.88f, 0.74f, Fade), 0.8f);
					Text(FString::Printf(TEXT("konce a tajemství  %d / 9"), GotAll), AX + AS + 16.f, AY + 38.f, FLinearColor(Dim.R, Dim.G, Dim.B, Fade), 0.55f);
					if ((bHover && bClick) || PC->WasInputKeyJustPressed(EKeys::A)) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 2.f); MenuPage = 4; }
				}
				{ // stavový řádek vpravo dole
					const FDateTime Tm = FDateTime::Now();
					const FString St = FString::Printf(TEXT("SPOJENÍ: SLABÉ   •   -173 °C   •   %02d:%02d"), Tm.GetHour(), Tm.GetMinute());
					Text(St, VW - 48.f - MTextW(St, 0.55f), 720.f - 40.f, FLinearColor(QBone.R, QBone.G, QBone.B, 0.55f * Fade), 0.55f);
				}
			}
			else if (MenuPage == 4) // ARCHIV: konce a tajemství v okně QD
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0, 0, Canvas->SizeX, Canvas->SizeY);
				const float PW = 640.f, PH = 440.f, PX = (VW - PW) * 0.5f, PY = 120.f;
				Box(Panel, PX, PY, PW, PH, 14.f);
				Text(TEXT("ARCHIV ZAMETAČE"), PX + 28.f, PY + 20.f, Orange, 0.85f);
				Text(FString::Printf(TEXT("%d / 9"), GotAll), PX + PW - 28.f - MTextW(TEXT("0 / 9"), 0.7f), PY + 24.f, Dim, 0.7f);
				Rect(QBoneDim, PX + 24.f, PY + 56.f, PW - 48.f, 1.f);
				FString HintStr;
				auto CardRow = [&](const TCHAR* Title, const FCard* Cs, float Y, int32 Cn)
				{
					int32 Got = 0; for (int32 K = 0; K < Cn; ++K) { Got += (Mask & (1 << Cs[K].Ach)) ? 1 : 0; }
					Text(FString::Printf(TEXT("%s   %d / %d"), Title, Got, Cn), PX + 32.f, Y, Light, 0.75f);
					for (int32 K = 0; K < Cn; ++K)
					{
						const bool bOwn = (Mask & (1 << Cs[K].Ach)) != 0;
						const float X = PX + 32.f + K * 96.f, Yc = Y + 32.f;
						const bool bHover = MX >= X * S && MX <= (X + 80.f) * S && MY >= Yc * S && MY <= (Yc + 80.f) * S;
						Rect(FLinearColor(0.01f, 0.01f, 0.008f, 0.95f), X, Yc, 80.f, 80.f);
						Frame(bHover ? Orange : (bOwn ? QBone : QBoneDim), X, Yc, 80.f, 80.f);
						if (bOwn) { if (UTexture2D* Tx = UiTex(GAchIcon[Cs[K].Ach])) { DrawTexture(Tx, (X + 8.f) * S, (Yc + 8.f) * S, 64.f * S, 64.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor::White); } }
						else { Text(TEXT("?"), X + 31.f, Yc + 20.f, FLinearColor(0.42f, 0.4f, 0.36f), 1.1f); }
						if (bHover) { HintStr = bOwn ? FString(GAchName[Cs[K].Ach]) : FString(Cs[K].Hint); }
					}
				};
				CardRow(TEXT("KONCE"), Ends, PY + 76.f, 6);
				CardRow(TEXT("TAJEMSTVÍ"), Secr, PY + 210.f, 3);
				Rect(QBoneDim, PX + 24.f, PY + PH - 92.f, PW - 48.f, 1.f);
				Text(HintStr.IsEmpty() ? FString(TEXT("Najeď myší na kartu: nápověda, kde hledat.")) : HintStr, PX + 32.f, PY + PH - 78.f, HintStr.IsEmpty() ? Dim : Light, 0.65f);
				if (Button(PX + PW - 168.f, PY + PH - 50.f, 140.f, 36.f, TEXT("ZPĚT"), true, Orange) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace) || PC->WasInputKeyJustPressed(EKeys::A)) { MenuPage = 0; }
			}
			else if (MenuPage == 1)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0, 0, Canvas->SizeX, Canvas->SizeY);
				const int32 P = SlotsPage((VW - 560.f) * 0.5f, 140.f, false);
				if (P < 0) { MenuPage = 0; ArmedDelete = 0; }
				else if (P > 0)
				{
					Eco->PlaySlot(P);
					ArmedDelete = 0; MenuT0 = -1.0;
					if (MenuMusic) { MenuMusic->FadeOut(1.5f, 0.f); MenuMusic = nullptr; }
					CloseMenus();
					return;
				}
			}
			else if (MenuPage == 2)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0, 0, Canvas->SizeX, Canvas->SizeY);
				if (SettingsPage((VW - 600.f) * 0.5f, 60.f) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) { MenuPage = 0; }
			}
			else // titulky: pomalu jedou nahoru přes ztmavený titulní obrázek
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), 0, 0, Canvas->SizeX, Canvas->SizeY);
				static TArray<FString> Lines;
				if (Lines.Num() == 0) // tým se dá doplnit v UI/Tym.txt (jedno jméno a role na řádek), zbytek titulků je tady
				{
					auto Add = [&](std::initializer_list<const TCHAR*> L) { for (const TCHAR* X : L) { Lines.Add(X); } };
					Add({ TEXT("THE LAST SWEEP"), TEXT(""), TEXT("Semestrální projekt předmětu Teorie počítačových her"), TEXT("Univerzita Hradec Králové, 2026"), TEXT(""), TEXT("TÝM") });
					TArray<FString> Team;
					if (FFileHelper::LoadFileToStringArray(Team, *(FPaths::ProjectDir() / TEXT("UI/Tym.txt")))) { for (const FString& T2 : Team) { if (!T2.TrimStartAndEnd().IsEmpty() && !T2.StartsWith(TEXT("#"))) { Lines.Add(T2.TrimStartAndEnd()); } } }
					else { Lines.Add(TEXT("Samuel Matasovský")); }
					Add({ TEXT(""), TEXT("HUDBA, ZVUKY A HLASY"), TEXT("ElevenLabs"), TEXT(""), TEXT("ENGINE A NÁSTROJE"), TEXT("Unreal Engine 5.8, Blender, Python"), TEXT(""),
						TEXT("V HLAVNÍCH ROLÍCH"), TEXT("Zametač 212 (a 213, 214...)"), TEXT("Tomáš, Petr, Mirek a Lenka Blue"), TEXT("Písař"), TEXT("Bytost se svatozáří"), TEXT("Elon"), TEXT("pavouci z kráterů"), TEXT(""),
						TEXT("ZVLÁŠTNÍ PODĚKOVÁNÍ"), TEXT("Lunar Dust Co. za stabilní pracovní poměr"), TEXT("Zametači 211 za poznámky"), TEXT(""),
						TEXT("Žádný zametač nebyl při výrobě zraněn."), TEXT("Pokud ano, jeho prach leží tam, kde padl."), TEXT(""), TEXT("Děkujeme za hraní!") });
				}
				const float Scroll = static_cast<float>(Now - MenuT0 - TOptions) * 38.f;
				float Y = 720.f - Scroll;
				for (const FString& Sx : Lines)
				{
					const bool bHead = Sx.Equals(Sx.ToUpper(), ESearchCase::CaseSensitive) && !Sx.IsEmpty();
					if (Y > -40.f && Y < 740.f) { Center(Sx, Y, bHead ? Orange : Light, bHead ? 0.8f : 0.75f); }
					Y += 40.f;
				}
				if (Y < 0.f) { MenuT0 = Now - TOptions; }                                                   // dojelo: znovu od začátku
				if (Button(VW - 176.f, 660.f, 136, 40, TEXT("ZPĚT"), true, Orange) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) { MenuPage = 0; }
			}
		}
		Scanlines(0.07f);   // QD: jen jemné řádky
		return;
	}
	if (!bFovApplied && PC->GetPawn()) { bFovApplied = true; LunarSettings::ApplyNextFrame(GetWorld()); }

	// Bellwether: rušení, výpadky, dotyk; skrytý konec zakryje vše (před pauzou, ať ho ESC nepřebije)
	if (ALunarBellwether* Bw = ALunarBellwether::Get(GetWorld()); Bw && Bw->Draw(this)) { return; }
	if (ALunarMycelium* My = ALunarMycelium::Get(GetWorld()); My && My->Draw(this)) { return; }
	if (ALunarIntro* In = ALunarIntro::Get(GetWorld()); In && In->Draw(this)) { return; } // úvod nové hry (nápověda se kreslí přes HUD)
	if (ALunarTerminal* Tm = ALunarTerminal::Get(GetWorld()); Tm && Tm->Draw(this)) { return; } // terminál v hale přes celou obrazovku
	if (ALunarScribe* Sc = ALunarScribe::Get(GetWorld()); Sc && Sc->Draw(this)) { return; } // polaroid, konec PÍSAŘ
	if (ALunarVault* Vt = ALunarVault::Get(GetWorld()); Vt && Vt->Draw(this)) { return; }
	if (ALunarFault* Ft = ALunarFault::Get(GetWorld())) { Ft->Draw(this); }   // výzva k opravě noční poruchy   // při Kodexu a Prastarém zbytek HUD zmizí                       // trhlina, kostka, Kodex, Prastarý
	if (ALunarDig* Dg = ALunarDig::Get(GetWorld()); Dg && Dg->Draw(this)) { return; }       // detektor, výzvy u vraku, konec POHŘEB
	if (ALunarFear* Fr = ALunarFear::Get(GetWorld())) { Fr->Draw(this); }                       // nabíjecí sloupky
	if (ALunarPower* Pw = ALunarPower::Get(GetWorld())) { Pw->Draw(this); }                      // proud a kyslík základny, [E] ENERGIE
	if (ALunarSuit* Su = ALunarSuit::Get(GetWorld())) { Su->Draw(this); }                        // [E] SKAFANDR
	if (ALunarContract* Ct = ALunarContract::Get(GetWorld())) { Ct->Draw(this); }                // denní zakázka
	if (ALunarSupply* Sp = ALunarSupply::Get(GetWorld())) { Sp->Draw(this); }                    // [E] bedna se zásobami
	if (ALunarGod* Gd = ALunarGod::Get(GetWorld()); Gd && Gd->Draw(this)) { return; }            // režim tvůrce (F8)
	if (ALunarDayOne* D1 = ALunarDayOne::Get(GetWorld()); D1 && D1->Draw(this)) { return; } // kapitola DEN 1 (titulky na konci)
	if (ALunarRadio* Rd = ALunarRadio::Get(GetWorld()); Rd && Rd->Draw(this)) { return; }
	for (const ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3 && St->DrawLost(this)) { return; } } // ztráty a nálezy // rádio: titulky hovoru, záznamy
	if (ALunarDiary* Dy = ALunarDiary::Get(GetWorld()); Dy && Dy->Draw(this)) { return; } // deník (J) // konec ROZPUŠTĚN: zelená mlha, chodba, spis
	if (ALunarArmory* Arm = ALunarArmory::Get(GetWorld())) { Arm->Draw(this); } // [E] Vzít pistoli
	if (ALunarHideSpot* Hs = ALunarHideSpot::Occupied(GetWorld()); Hs && Hs->Draw(this)) { return; } // v úkrytu: štěrbiny, dech
	if (AMyProjectCharacter* VMe = Cast<AMyProjectCharacter>(PC->GetPawn()); VMe && !Eco->IsMenuOpen()) // HUD v2: panel stavu nad lištou nástrojů (životy, výdrž, kyslík, mysl, baterka, zásoby)
	{
		const float T = GetWorld()->GetRealTimeSeconds();
		const float PX = LeftX, PW = 300.f, PH = 88.f, PY = 720.f - 24.f - PH;   // vlevo dole (od 13. 12.): skafandr = životy, kyslík, prach, výdrž
		UTexture2D* TSeg = UiTex(TEXT("bar_seg")); UTexture2D* TGlass = UiTex(TEXT("bar_glass"));
		auto Bar = [&](float X, float Y, float W, float H, float Fill, const FLinearColor& C, float Trail) // dílkový holo ukazatel (styl QD)
		{
			if (Gl > 0.02f) { Fill += FMath::FRandRange(-0.25f, 0.25f) * Gl; }   // ukazatele lžou
			HoloBar(X, Y, W, H, Fill, C, Trail, H > 12.f ? 6.f : 7.f);
		};
		auto Chalk = [&](const TCHAR* N, float X, float Y, float Sz, const FLinearColor& C) { if (UTexture2D* Tx = UiTex(N)) { DrawTexture(Tx, X * S, Y * S, Sz * S, Sz * S, 0.f, 0.f, 1.f, 1.f, C); } };
		{ // hledí helmy: venku se usazuje prach (při vysávání rychle), při nedostatku kyslíku se zamlží; [V] otřít (stěrač zleva doprava)
			static float VDust = 0.f, VFog = 0.f, WipeT = -1.f;
			const float Dv = GetWorld()->GetDeltaSeconds();
			const ALunarPlanet* VPl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
			const bool bOut = Eco->bPlanetTools && !Eco->bDriving && VPl && !VPl->IsInBase(VMe->GetActorLocation()) && !ALunarDayOne::IsActive(GetWorld());
			const bool bSuck = bOut && VMe->GetTool() == 0 && PC->IsInputKeyDown(EKeys::LeftMouseButton) && Eco->StationMenu == 0;
			VDust = FMath::Clamp(VDust + Dv * (bSuck ? 0.012f : bOut ? 0.0012f : -0.08f) * (bOut ? LunarSuit::VisorMul(GetWorld()) : 1.f), 0.f, 1.f);   // antistatické hledí
			const float O2v = VMe->O2 + VMe->O2Lie;
			VFog = FMath::FInterpTo(VFog, bOut && O2v < 35.f ? (35.f - O2v) / 35.f * (0.7f + 0.3f * FMath::Sin(T * 1.6f)) : 0.f, Dv, 1.5f);
			if (PC->WasInputKeyJustPressed(EKeys::V) && Eco->StationMenu == 0 && WipeT < 0.f && VDust > 0.03f) { WipeT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Step_Dust_1"), 0.5f, 1.6f); }
			float From = 0.f;
			if (WipeT >= 0.f) { WipeT += Dv; From = FMath::Clamp(WipeT / 0.6f, 0.f, 1.f); if (WipeT > 0.6f) { WipeT = -1.f; VDust = 0.f; From = 0.f; } }
			if (VDust > 0.4f && Eco->GetLevel(TEXT("tip_visor")) == 0) { Eco->SetLevel(TEXT("tip_visor"), 1); Eco->ShowMessage(FText::FromString(TEXT("Na hledí se usazuje prach. [V] otřít.")), 4.f); }
			if (UTexture2D* VD = UiTex(TEXT("visor_dust")); VD && VDust > 0.01f && From < 1.f) { DrawTexture(VD, Canvas->SizeX * From, 0.f, Canvas->SizeX * (1.f - From), Canvas->SizeY, From, 0.f, 1.f - From, 1.f, FLinearColor(1.f, 1.f, 1.f, FMath::Min(1.f, VDust * 1.3f))); }
			if (WipeT >= 0.f) { DrawRect(FLinearColor(0.05f, 0.05f, 0.05f, 0.8f), Canvas->SizeX * From - 6.f * S, 0.f, 12.f * S, Canvas->SizeY); }   // stěrač
			if (UTexture2D* VF = UiTex(TEXT("visor_fog")); VF && VFog > 0.02f) { DrawTexture(VF, 0.f, 0.f, Canvas->SizeX, Canvas->SizeY, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, FMath::Min(0.85f, VFog))); }
		}
		{ // rám hledí: zakřivené okraje skla v rozích a kalibrační rysky po stranách (jemné, pod panely)
			const float CW = Canvas->SizeX, CH = Canvas->SizeY, Rr = CH * 0.2f, In = 14.f * S;
			const FLinearColor Rim(HCyan.R, HCyan.G, HCyan.B, 0.07f);
			for (int32 C = 0; C < 4; ++C)
			{
				const float Sx = C % 2 ? -1.f : 1.f, Sy = C / 2 ? -1.f : 1.f, Cx = C % 2 ? CW - In : In, Cy = C / 2 ? CH - In : In;
				for (int32 K = 0; K < 10; ++K)
				{
					const float A0 = PI * 0.5f * K / 10.f, A1 = PI * 0.5f * (K + 1) / 10.f;
					DrawLine(Cx + Sx * Rr * (1.f - FMath::Sin(A0)), Cy + Sy * Rr * (1.f - FMath::Cos(A0)), Cx + Sx * Rr * (1.f - FMath::Sin(A1)), Cy + Sy * Rr * (1.f - FMath::Cos(A1)), Rim, 1.5f * S);
				}
			}
			for (int32 K = -3; K <= 3; ++K)
			{
				const float Yt = CH * 0.5f + K * 18.f * S, Lt = (K == 0 ? 14.f : 7.f) * S;
				DrawRect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, K == 0 ? 0.3f : 0.16f), In, Yt, Lt, 1.5f * S);
				DrawRect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, K == 0 ? 0.3f : 0.16f), CW - In - Lt, Yt, Lt, 1.5f * S);
			}
		}
		HoloPanel(PX, PY, PW, PH, Eco->bDriving ? TEXT("SKAFANDR  /  VOZIDLO") : TEXT("SKAFANDR"));
		// životy: čtyři dílky po 25, bílá stopa = co ještě odteče
		const bool bHpLow = VMe->HP < 30.f && FMath::Fmod(T, 0.7f) < 0.35f;
		Chalk(TEXT("hud_hp"), PX + 10, PY + 6, 18, bHpLow ? Red : FLinearColor(0.95f, 0.45f, 0.35f));
		const int32 Webs = FMath::Min(VMe->WebDots.Num(), 4);
		const int32 Top = FMath::Clamp(FMath::CeilToInt(VMe->HP / 25.f) - 1, 0, 3);
		for (int32 K = 0; K < 4; ++K)
		{
			const float X = PX + 34 + K * 41.f, Y = PY + 9.f;
			Bar(X, Y, 37.f, 13.f, (VMe->HP - VMe->HPPending - K * 25.f) / 25.f, FLinearColor(0.88f, 0.12f, 0.06f), (VMe->HP - K * 25.f) / 25.f);
			if (Webs > 0 && K <= Top && K > Top - Webs) // pavučina přes zalepené dílky
			{
				for (int32 L = 0; L < 4; ++L) { const float Lx = (X + (L + 0.5f) * 37.f / 4.f) * S; DrawLine(Lx - 5.f * S, Y * S, Lx + 5.f * S, (Y + 13.f) * S, FLinearColor(0.95f, 0.95f, 1.f, 0.85f), 1.5f * S); DrawLine(Lx + 5.f * S, Y * S, Lx - 5.f * S, (Y + 13.f) * S, FLinearColor(0.95f, 0.95f, 1.f, 0.6f), 1.f * S); }
			}
		}
		Text(FString::Printf(TEXT("%d"), FMath::CeilToInt(VMe->HP)), PX + 206, PY + 5, bHpLow ? Red : HBone, 0.55f);
		// kyslík (HUD lže, když se dusíš: O2Lie)
		const float O2s = VMe->O2 + VMe->O2Lie;
		const bool bO2Low = O2s < 25.f && FMath::Fmod(T, 0.8f) < 0.4f;
		Chalk(TEXT("hud_o2"), PX + 10, PY + 29, 18, bO2Low ? Red : HCyan);
		Bar(PX + 34, PY + 33, 160.f, 10.f, O2s / 100.f, bO2Low ? Red : HCyan, 0.f);
		Text(FString::Printf(TEXT("O2 %d%%"), FMath::RoundToInt(O2s)), PX + 206, PY + 29, bO2Low ? Red : HCyan, 0.5f);
		{ // prach v nádrži (dřív velká nádrž vlevo dole); ve vozidle zásobník
			const double Cap = Eco->GetInventoryCapacity();
			const float Fill = Cap > 0.0 ? FMath::Clamp(static_cast<float>(Eco->GetInventory() / Cap), 0.f, 1.f) : 0.f;
			const bool bFull = Fill >= 1.f, bBlinkF = bFull && FMath::Fmod(T, 0.8f) < 0.45f;
			Chalk(TEXT("dust"), PX + 9, PY + 51, 20, bFull ? HAmber : HBone);
			Bar(PX + 34, PY + 56, 160.f, 10.f, Fill, bFull ? HAmber : FLinearColor(0.8f, 0.68f, 0.46f), 0.f);
			const FString Ks = bFull ? FString(TEXT("PLNÁ! vysyp")) : Eco->GetVacFlow() > 0.05 ? FString::Printf(TEXT("+%.2f kg/s"), Eco->GetVacFlow()) : FString::Printf(TEXT("%.1f/%.0f kg"), Eco->GetInventory(), Cap);
			Text(Ks, PX + 206, PY + 52, bFull ? (bBlinkF ? HAmber : HBone) : HBone, 0.5f);
		}
		// výdrž: tenká linka dole, jen když ubývá
		if (VMe->Stamina < 99.f || VMe->bExhausted) { Bar(PX + 34, PY + 74, 160.f, 5.f, VMe->Stamina / 100.f, VMe->bExhausted ? HAmber : HBone, 0.f); Text(TEXT("výdrž"), PX + 206, PY + 69, HBoneDim, 0.42f); }
		// nad panelem jen to, co je zrovna potřeba: mysl (po dotyku), baterka (svítí nebo není plná), zásoby a náboje
		float IX = PX + 4.f; const float IY = PY - 30.f;
		const int32 Mind = FMath::Clamp(3 - Eco->GetLevel(FName(TEXT("bell_contacts"))), 0, 3);
		if (Mind < 3) { for (int32 K = 0; K < 3; ++K) { Chalk(TEXT("hud_mind"), IX + K * 22.f, IY, 20, K < Mind ? FLinearColor(0.75f, 0.6f, 1.f) : FLinearColor(0.2f, 0.18f, 0.22f, 0.8f)); } IX += 76.f; }
		if (VMe->bFlash || VMe->Battery < 99.f)
		{
			const FLinearColor Bc = VMe->Battery < 15.f ? Red : VMe->bFlash ? FLinearColor(1.f, 0.88f, 0.55f) : HAmber;
			Chalk(TEXT("hud_bat"), IX, IY, 20, Bc); Bar(IX + 24, IY + 5, 60.f, 10.f, VMe->Battery / 100.f, Bc, 0.f); IX += 96.f;
		}
		auto Stock = [&](const TCHAR* Ic, const TCHAR* Key, int32 N) { Chalk(Ic, IX, IY, 20, HBone); Text(FString::Printf(TEXT("%s%d"), Key, N), IX + 23, IY + 2, HBone, 0.5f); IX += 64.f; };
		if (Eco->GetLevel(TEXT("medkit")) > 0) { Stock(TEXT("hud_med"), TEXT("5·"), Eco->GetLevel(TEXT("medkit"))); }
		if (Eco->GetLevel(TEXT("pills")) > 0) { Stock(TEXT("hud_pill"), TEXT("6·"), Eco->GetLevel(TEXT("pills"))); }
		if (Eco->GetLevel(TEXT("polaroid")) > 0) { Stock(TEXT("hud_cam"), TEXT("C·"), Eco->GetLevel(TEXT("film"))); }
		if (VMe->GetHand() == 2) { Stock(TEXT("hud_ammo"), TEXT(""), LunarWeapons::Equipped(Eco) == 2 ? Eco->GetLevel(TEXT("rivets")) : Eco->GetLevel(TEXT("ammo_init")) ? Eco->GetLevel(TEXT("ammo")) : LunarShop::StartAmmo); }
		if (VMe->O2 <= 0.f) { for (int32 K = 0; K < 6; ++K) { const float E = (0.04f + 0.03f * K) * Canvas->SizeX; DrawRect(FLinearColor(0, 0, 0.02f, 0.12f), 0, 0, E, Canvas->SizeY); DrawRect(FLinearColor(0, 0, 0.02f, 0.12f), Canvas->SizeX - E, 0, E, Canvas->SizeY); } } // dušení
		if (VMe->HP < 30.f && VMe->DeathT < 0.f) { const float A = 0.18f + 0.12f * FMath::Sin(T * 5.f); DrawRect(FLinearColor(0.5f, 0.f, 0.f, A * (1.f - VMe->HP / 30.f)), 0, 0, Canvas->SizeX, Canvas->SizeY); } // tepající rudá
		if (VMe->DeathT >= 0.f) { DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(FMath::Min(VMe->DeathT / 0.8f, (4.f - VMe->DeathT) / 1.2f), 0.f, 1.f)), 0, 0, Canvas->SizeX, Canvas->SizeY); }
	}
	if (ALunarDread* Dr = ALunarDread::Get(GetWorld())) { Dr->Draw(this); }   // ladicí panel režie (lunar.dread)
	if (Gl > 0.02f) // trhání obrazu: vodorovné pruhy, občas celý řádek posunutý
	{
		for (int32 K = 0; K < FMath::CeilToInt(Gl * 8.f); ++K)
		{
			const float Yb = FMath::FRandRange(0.f, Canvas->SizeY), Hb = FMath::FRandRange(2.f, 14.f) * S;
			DrawRect(FMath::RandBool() ? FLinearColor(1.f, 0.6f, 0.15f, 0.12f * Gl) : FLinearColor(0.f, 0.f, 0.f, 0.35f * Gl), 0.f, Yb, Canvas->SizeX, Hb);
		}
		if (FMath::FRand() < Gl * 0.1f) { DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.06f), 0.f, 0.f, Canvas->SizeX, Canvas->SizeY); }
	}
	for (AEnemyUnit* Boss : TActorRange<AEnemyUnit>(GetWorld())) // souboj s královnou: lišta životů dole nad lištou nástrojů
	{
		if (!Boss->IsBossEngaged()) { continue; }
		static float Trail = 1.f; static double Seen = 0.0;
		const double NowB = GetWorld()->GetRealTimeSeconds();
		const float Fr = Boss->BossHealthFrac(), DtB = static_cast<float>(FMath::Min(NowB - Seen, 0.1)); Seen = NowB;
		Trail = Fr > Trail ? Fr : FMath::FInterpTo(Trail, Fr, DtB, 1.6f);                                     // bledá stopa ubraných životů
		const float Sb = Canvas->SizeY / 720.f, W = 560.f * Sb, Hb = 9.f * Sb, X = (Canvas->SizeX - W) * 0.5f, Y = 512.f * Sb;
		HoloPanel(X / Sb - 14.f, Y / Sb - 34.f, W / Sb + 28.f, Hb / Sb + 44.f, TEXT("BOSS"), HDanger);
		UFont* F = ALunarHUD::TermFont();
		const FString Name = TEXT("K R Á L O V N A   S N O V A Č Ů");
		float Tw = 0.f, Th = 0.f; GetTextSize(Name, Tw, Th, F, 0.55f * Sb);
		DrawText(Name, FLinearColor(0, 0, 0, 0.8f), X + 2.f * Sb, Y - Th - 4.f * Sb + 2.f * Sb, F, 0.55f * Sb);
		DrawText(Name, FLinearColor(0.92f, 0.86f, 0.78f), X, Y - Th - 4.f * Sb, F, 0.55f * Sb);
		static const TCHAR* Ph[] = { TEXT(""), TEXT("I"), TEXT("II"), TEXT("III") };
		GetTextSize(Ph[Boss->BossPhase()], Tw, Th, F, 0.55f * Sb);
		DrawText(Ph[Boss->BossPhase()], FLinearColor(0.85f, 0.15f, 0.1f), X + W - Tw, Y - Th - 4.f * Sb, F, 0.55f * Sb);
		HoloBar(X / Sb, Y / Sb, W / Sb, Hb / Sb, Fr, FLinearColor(0.75f, 0.06f, 0.04f), Trail, 8.f);
		for (const float M : { 0.66f, 0.33f }) { DrawRect(FLinearColor(0.75f, 0.7f, 0.62f, 0.9f), X + W * M - Sb, Y, 2.f * Sb, Hb); } // hranice fází
		break;
	}
	{ // souboj zblízka (styl QD): lišty útočících pavouků dole uprostřed, nejvýš 3, nad každou jméno druhu; při nápřahu rám bliká
		TArray<AEnemyUnit*> Att; AEnemyUnit::Attackers(GetWorld(), Att);
		bool bBoss = false; for (const AEnemyUnit* B : TActorRange<AEnemyUnit>(GetWorld())) { bBoss |= B->IsBossEngaged(); }
		const float Sb = Canvas->SizeY / 720.f, W = 300.f * Sb, Hb = 6.f * Sb, X = (Canvas->SizeX - W) * 0.5f;
		UFont* F = ALunarHUD::TermFont();
		float Y = (bBoss ? 440.f : 505.f) * Sb;
		for (int32 I = 0; I < FMath::Min(Att.Num(), AEnemyUnit::MaxAttackers); ++I)
		{
			const AEnemyUnit* E = Att[I];
			const bool bWarn = E->IsWindingUp() && FMath::Frac(GetWorld()->GetRealTimeSeconds() * 8.f) < 0.5f;
			const FString Nm = E->CombatName();
			float Tw = 0.f, Th = 0.f; GetTextSize(Nm, Tw, Th, F, 0.46f * Sb);
			HoloPanel(X / Sb - 10.f, (Y - Th - 6.f * Sb) / Sb, W / Sb + 20.f, (Th + Hb + 12.f * Sb) / Sb, FString(), bWarn ? HAmber : HDanger, 0.7f);
			DrawText(Nm, FLinearColor(0, 0, 0, 0.8f), X + 1.5f * Sb, Y - Th - 2.f * Sb + 1.5f * Sb, F, 0.46f * Sb);
			DrawText(Nm, bWarn ? HAmber : HBone, X, Y - Th - 2.f * Sb, F, 0.46f * Sb);
			if (bWarn) { DrawText(TEXT("! ÚTOK"), HAmber, X + W - 70.f * Sb, Y - Th - 2.f * Sb, F, 0.46f * Sb); }
			HoloBar(X / Sb, Y / Sb, W / Sb, Hb / Sb, E->HealthFrac(), FLinearColor(0.85f, 0.12f, 0.07f), 0.f, 6.f);
			Y -= 40.f * Sb;
		}
	}
	// pauza: ESC (v editoru ESC ukončí hru, tam funguje P)
	if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::P) || (bPause && PC->WasInputKeyJustPressed(EKeys::BackSpace)))
	{
		if (!bPause && !Eco->IsShopOpen() && Eco->StationMenu == 0)
		{
			bPause = true; PausePage = 0;
			UGameplayStatics::SetGamePaused(GetWorld(), true);
			PC->bShowMouseCursor = true;
			FInputModeGameAndUI Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		else if (bPause) { if (PausePage != 0) { PausePage = 0; } else { bPause = false; CloseMenus(); } }
	}
	if (bPause)
	{
		DrawRect(FLinearColor(0.01f, 0.01f, 0.015f, 0.75f), 0, 0, Canvas->SizeX, Canvas->SizeY);
		if (PausePage == 0)
		{
			const float W = 380, X0 = (VW - W) * 0.5f, Y0 = 120;
			Shadow(X0, Y0, W, 470);
			Box(Panel, X0, Y0, W, 470, 18.f);
			Rect(Orange, X0 + 20, Y0, W - 40, 4);
			Text(TEXT("PAUZA"), X0 + 24, Y0 + 18, Light, 1.1f);
			const float BX = X0 + 40, BW = W - 80;
			if (Big(BX, Y0 + 80, BW, TEXT("POKRAČOVAT"))) { bPause = false; CloseMenus(); return; }
			if (Big(BX, Y0 + 138, BW, TEXT("ULOŽIT HRU"))) { Eco->SaveToSlot(); Eco->RefreshSlots(); SavedMsgT = Now; LunarAudio::Play2D(this, TEXT("SFX_Buy")); }
			if (Big(BX, Y0 + 196, BW, TEXT("NAČÍST HRU"))) { Eco->RefreshSlots(); PausePage = 1; }
			if (Big(BX, Y0 + 254, BW, TEXT("NASTAVENÍ"))) { PausePage = 2; }
			if (Big(BX, Y0 + 312, BW, TEXT("HLAVNÍ MENU")))
			{
				Eco->SaveToSlot(); bPause = false;
				UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
				return;
			}
			if (Big(BX, Y0 + 370, BW, TEXT("VYPNOUT HRU"))) { Quit(); return; }
			if (Now - SavedMsgT < 2.5) { Text(FString::Printf(TEXT("Uloženo do pozice %d."), Eco->GetSlot()), X0 + 24, Y0 + 434, Green, 0.6f); }
		}
		else if (PausePage == 1)
		{
			const int32 P = SlotsPage((VW - 560.f) * 0.5f, 120.f, true);
			if (P < 0) { PausePage = 0; }
			else if (P > 0)
			{
				ULunarEconomySubsystem::PendingSlot() = P; bPause = false;
				UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
				return;
			}
		}
		else if (SettingsPage((VW - 600.f) * 0.5f, 60.f)) { PausePage = 0; }
		return;
	}
	// tajný sklep: značky u výtahu, bublina nad Lenkou, zatmívačka při jízdě (černo = bez zbytku HUDu)
	if (ALunarBasement* Bs = ALunarBasement::Get(GetWorld()); Bs && Bs->Draw(this)) { return; }
	// konec hry: značky BATSIGNAL a místa dopadu; během cutscény jen její překryv (bez zbytku HUDu)
	if (ALunarFinale* Fin = ALunarFinale::Get(GetWorld()); Fin && Fin->Draw(this)) { return; }
	// M: save and back to the main menu (reloads the level).
	if (!Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::N)) // N: menu (M is the map camera)
	{
		Eco->SaveToSlot();
		UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
		return;
	}

	const float W = Canvas->SizeX / S, MidX = W * 0.5f;
	const FLinearColor Gold(0.95f, 0.72f, 0.29f);
	const AMyProjectCharacter* Me0 = Cast<AMyProjectCharacter>(PC->GetPawn());
	ShownIncome = static_cast<float>(Eco->GetAverageIncome()); // measured: what was delivered and sold in the last minute
	auto TextW = [&](const FString& T, float Scale) { float TW = 0.f, TH = 0.f; GetTextSize(T, TW, TH, Font, Scale * S); return TW / S; };

	// (panel SBĚR zrušen 13. 12.: tok vysávání je u nádrže, příjem u kreditů)
	FText EventMsg;
	if (Eco->GetActiveMessage(EventMsg)) // hlášení pod panelem příjmu: hologram (zalomené řádky, tyrkysová záře, řádkování, mihotání)
	{
		const FString Full = EventMsg.ToString(), Msg = Full.Left(Eco->GetShownChars());
		const float MW = LeftW, Sc = 0.58f, LineH = 22.f;
		TArray<FString> Lines; FString Cur; int32 Used = 0;
		TArray<FString> Words; Full.ParseIntoArray(Words, TEXT(" "));
		for (const FString& Wd : Words)   // zalomení podle celé zprávy (řádky se při psaní nehýbou), vypíše se jen Msg.Len() znaků
		{
			const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
			if (!Cur.IsEmpty() && TextW(Try, Sc) > MW - 36.f) { Lines.Add(Cur); Cur = Wd; } else { Cur = Try; }
		}
		if (!Cur.IsEmpty()) { Lines.Add(Cur); }
		const float H = 12.f + Lines.Num() * LineH, T = GetWorld()->GetRealTimeSeconds(), MY0 = TakeLeft(H);   // levý sloupec pod úkolem a zakázkou
		const float Fl = 0.85f + 0.15f * FMath::Sin(T * 23.f) * (FMath::Fmod(T, 3.1f) < 0.12f ? 1.f : 0.15f);   // občas zakmitá jako projekce
		const FLinearColor Holo(HCyan.R * Fl, HCyan.G * Fl, HCyan.B * Fl, 1.f);
		HoloPanel(LeftX, MY0, MW, H, TEXT("HLÁŠENÍ"));
		Rect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, 0.75f), LeftX, MY0 + 4.f, 2, H - 8.f);
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			const int32 Left = Msg.Len() - Used;
			if (Left <= 0) { break; }
			Text(Lines[I].Left(Left), LeftX + 14.f, MY0 + 5.f + I * LineH, Holo, Sc);
			Used += Lines[I].Len() + 1;
		}
	}

	// skákači na hledí: ukazatel setřesení (mačkej R)
	if (Me0 && Me0->JumperCount() > 0 && !Me0->IsSwiping())
	{
		const float BW = 380.f, BX = MidX - BW * 0.5f, BY = 520.f, Fill = FMath::Clamp(Me0->GetShakeBar(), 0.f, 1.f);
		const bool bBlink = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.5f) < 0.3f;
		const FString L = FString::Printf(TEXT("[R] MAČKEJ  -  SETŘES SKÁKAČE  (%d)"), Me0->JumperCount());
		Text(L, MidX - TextW(L, 0.62f) * 0.5f, BY - 30.f, bBlink ? FLinearColor(1.f, 0.85f, 0.3f) : Light, 0.62f);
		HoloPanel(BX, BY, BW, 22.f, FString(), HAmber);
		HoloBar(BX + 6.f, BY + 6.f, BW - 12.f, 10.f, Fill, HAmber);
	}
	// pavučina na obrazovce (zalepený hráč) a rudý záblesk po kousnutí stráže
	if (Me0 && Me0->PillT > 0.f) // prášky: fialový závoj a rozmazané dvojité okraje, slábne ke konci
	{
		const float T0 = GetWorld()->GetRealTimeSeconds(), K = FMath::Min(1.f, Me0->PillT / 6.f), CW = Canvas->SizeX, CH = Canvas->SizeY;
		DrawRect(FLinearColor(0.35f, 0.2f, 0.5f, (0.10f + 0.05f * FMath::Sin(T0 * 1.3f)) * K), 0, 0, CW, CH);
		for (int32 I = 0; I < 6; ++I) { const float E = (6 - I) * CW * 0.012f * (1.f + 0.3f * FMath::Sin(T0 * 0.9f + I)); const FLinearColor C(0.05f, 0.03f, 0.08f, 0.09f * K); DrawRect(C, 0, 0, E, CH); DrawRect(C, CW - E, 0, E, CH); DrawRect(C, 0, 0, CW, E * 0.6f); DrawRect(C, 0, CH - E * 0.6f, CW, E * 0.6f); }
	}
	if (Me0 && Me0->WebLeft() > 0.f)
	{
		const float A = FMath::Clamp(Me0->WebLeft() / 1.5f, 0.f, 1.f), CW = Canvas->SizeX, CH = Canvas->SizeY;
		const FLinearColor WC(0.92f, 0.93f, 0.96f, 0.55f * A);
		const FVector2D Corners[4] = { { 0.f, 0.f }, { CW, 0.f }, { 0.f, CH }, { CW, CH } };
		for (int32 C = 0; C < 4; ++C)
		{
			const float Sx = C % 2 ? -1.f : 1.f, Sy = C / 2 ? -1.f : 1.f, R0 = CH * 0.42f;
			TArray<FVector2D> Prev;
			for (int32 K = 0; K <= 6; ++K) // paprsky
			{
				const float An = (PI * 0.5f) * K / 6.f;
				const FVector2D Tip = Corners[C] + FVector2D(FMath::Cos(An) * Sx, FMath::Sin(An) * Sy) * R0;
				DrawLine(Corners[C].X, Corners[C].Y, Tip.X, Tip.Y, WC, 1.5f);
			}
			for (int32 Ring = 1; Ring <= 5; ++Ring) // prověšené oblouky
			{
				const float Rr = R0 * Ring / 5.5f;
				for (int32 K = 0; K < 6; ++K)
				{
					const float A0 = (PI * 0.5f) * K / 6.f, A1 = (PI * 0.5f) * (K + 1) / 6.f;
					const FVector2D P0 = Corners[C] + FVector2D(FMath::Cos(A0) * Sx, FMath::Sin(A0) * Sy) * Rr, P1 = Corners[C] + FVector2D(FMath::Cos(A1) * Sx, FMath::Sin(A1) * Sy) * Rr;
					const FVector2D Mid = Corners[C] + FVector2D(FMath::Cos((A0 + A1) * 0.5f) * Sx, FMath::Sin((A0 + A1) * 0.5f) * Sy) * (Rr * 0.9f);
					DrawLine(P0.X, P0.Y, Mid.X, Mid.Y, WC, 1.2f); DrawLine(Mid.X, Mid.Y, P1.X, P1.Y, WC, 1.2f);
				}
			}
		}
		Text(TEXT("ZALEPEN PAVUČINOU"), MidX - TextW(TEXT("ZALEPEN PAVUČINOU"), 0.7f) * 0.5f, 520, FLinearColor(0.92f, 0.93f, 0.96f, A), 0.7f);
	}
	if (Me0 && Me0->HurtLeft() > 0.f)
	{
		const float A = FMath::Clamp(Me0->HurtLeft() / 0.6f, 0.f, 1.f) * 0.45f, CW = Canvas->SizeX / S, CH = Canvas->SizeY / S;
		for (int32 K = 0; K < 6; ++K) // rudý okraj obrazovky
		{
			const float Th = 18.f * (K + 1), Aa = A * (1.f - K / 6.f) * 0.5f;
			Rect(FLinearColor(0.7f, 0.02f, 0.02f, Aa), 0, 0, CW, Th); Rect(FLinearColor(0.7f, 0.02f, 0.02f, Aa), 0, CH - Th, CW, Th);
			Rect(FLinearColor(0.7f, 0.02f, 0.02f, Aa), 0, 0, Th, CH); Rect(FLinearColor(0.7f, 0.02f, 0.02f, Aa), CW - Th, 0, Th, CH);
		}
	}

	// Compass (top centre): heading around the local up axis, north = world +X projected on the ground; marker for the base
	if (Me0 && Me0->GetPlanet())
	{
		const ALunarPlanet* Pl = Me0->GetPlanet();
		const FVector Pos = Me0->GetActorLocation(), Up = (Pos - Pl->Center()).GetSafeNormal();
		FVector North = FVector::ForwardVector - Up * FVector::DotProduct(FVector::ForwardVector, Up);
		if (North.SizeSquared() < 0.01) { North = FVector::RightVector - Up * FVector::DotProduct(FVector::RightVector, Up); }
		North.Normalize();
		const FVector East = FVector::CrossProduct(Up, North);
		auto Bearing = [&](const FVector& Dir) { return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Dir, East), FVector::DotProduct(Dir, North))); };
		const float Head = Bearing(Me0->GetActorForwardVector());
		const float CW = 440.f, CX = MidX, CY = 24.f, Half = CW * 0.5f - 76.f;   // konce pruhu patří dni a času (kreslí se níž u dne a noci)
		HoloPanel(CX - CW * 0.5f, CY, CW, 34);
		Rect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, 0.3f), CX - Half - 8.f, CY + 6, 1, 22); Rect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, 0.3f), CX + Half + 8.f, CY + 6, 1, 22);
		for (int32 Deg = 0; Deg < 360; Deg += 5)
		{
			float D = FMath::UnwindDegrees(Deg - Head);
			if (FMath::Abs(D) > 90.f) { continue; }
			const float X = CX + D / 90.f * Half;
			const bool bMajor = Deg % 45 == 0, bMid = Deg % 15 == 0;
			const float Fade = 1.f - FMath::Abs(D) / 90.f * 0.65f;   // k okrajům projekce slábne
			Rect(bMajor ? FLinearColor(HBone.R, HBone.G, HBone.B, Fade) : FLinearColor(HCyan.R, HCyan.G, HCyan.B, 0.55f * Fade), X - 1, CY + 34 - (bMajor ? 16 : bMid ? 11 : 6), 2, bMajor ? 16 : bMid ? 11 : 6);
			if (bMajor)
			{
				static const TCHAR* Card[8] = { TEXT("S"), TEXT("SV"), TEXT("V"), TEXT("JV"), TEXT("J"), TEXT("JZ"), TEXT("Z"), TEXT("SZ") }; // 0 = sever
				const FString L = Card[Deg / 45];
				Text(L, X - TextW(L, 0.55f) * 0.5f, CY + 2, Deg % 90 == 0 ? HBone : HCyan * 0.8f, 0.55f);
			}
		}
		const FVector ToBase = Pl->PoleTop() - Pos;
		if (ToBase.Size() > 3000.0)
		{
			const float D = FMath::UnwindDegrees(Bearing(ToBase.GetSafeNormal()) - Head);
			if (FMath::Abs(D) <= 90.f) { const float X = CX + D / 90.f * Half; Rect(Orange, X - 5, CY + 4, 10, 10); Text(TEXT("Z\u00c1KLADNA"), X - TextW(TEXT("Z\u00c1KLADNA"), 0.42f) * 0.5f, CY + 38, Orange, 0.42f); }
		}
		for (const ADayNightDirector* DN : TActorRange<ADayNightDirector>(GetWorld())) // soumrak a noc: odkud lezou pavouci
		{
			if (!DN->IsDark()) { break; }
			const bool bBlink = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.8) < 0.5;
			for (const FVector& Lr : DN->GetLairs())
			{
				const float D = FMath::UnwindDegrees(Bearing((Lr - Pos).GetSafeNormal()) - Head);
				const float X = CX + FMath::Clamp(D, -90.f, 90.f) / 90.f * Half;
				Rect(FLinearColor(1.f, 0.15f, 0.1f, bBlink ? 1.f : 0.55f), X - 6, CY + 4, 12, 26);
				const FString Ls = FString::Printf(TEXT("%s%.0f m%s"), D < -90.f ? TEXT("< ") : TEXT(""), FVector::Dist(Lr, Pos) / 100.f, D > 90.f ? TEXT(" >") : TEXT(""));
				Text(Ls, X - TextW(Ls, 0.45f) * 0.5f, CY + 38, FLinearColor(1.f, 0.3f, 0.2f), 0.45f);
			}
			break;
		}
		{ // hnízda do 150 m: fialové značky s úrovní a vzdáleností (nejbližších pět)
			TArray<TPair<double, const ALunarNest*>> Ns;
			for (const ALunarNest* Ne : TActorRange<ALunarNest>(GetWorld())) { const double D = FVector::Dist(Ne->Center(), Pos); if (!Ne->bCleared && D < 15000.0) { Ns.Add({ D, Ne }); } }
			Ns.Sort([](const TPair<double, const ALunarNest*>& A, const TPair<double, const ALunarNest*>& B) { return A.Key < B.Key; });
			for (int32 I = 0; I < FMath::Min(Ns.Num(), 5); ++I)
			{
				const float D = FMath::UnwindDegrees(Bearing((Ns[I].Value->Center() - Pos).GetSafeNormal()) - Head);
				if (FMath::Abs(D) > 90.f || Ns[I].Key < 1500.0) { continue; }
				const float X = CX + D / 90.f * Half;
				const FLinearColor Pu(0.72f, 0.42f, 1.f);
				for (int32 K = 0; K < Ns[I].Value->Tier; ++K) { Rect(Pu, X - 2.f - 3.5f * (Ns[I].Value->Tier - 1) + 7.f * K, CY + 6, 4, 4); }
				Rect(Pu, X - 1, CY + 12, 2, 16);
				const FString Ls = FString::Printf(TEXT("%.0f m"), Ns[I].Key / 100.0);
				Text(Ls, X - TextW(Ls, 0.42f) * 0.5f, CY + 38, Pu, 0.42f);
			}
		}
		for (int32 K = 0; K < 6; ++K) { Rect(HAmber, CX - 6 + K, CY - 6 + K, 12 - 2 * K, 1); }   // jantarová šipka směru
		// sector completion (top right): share of the sector you stand in, like the yellow-lined grid on the ground
		const int32 Sec = Pl->SectorAt(Pos);
		const float Frac = Pl->GetSectorFraction(Sec);
		if (!Pl->IsInBase(Pos)) // vpravo nahoře, jen venku: sektor a celý Měsíc v jednom malém panelu
		{
			const FLinearColor SecC = Frac >= 1.f ? Green : HAmber;
			HoloPanel(W - 24 - 230, 24, 230, 46, FString::Printf(TEXT("SEKTOR %d"), Sec + 1), Frac >= 1.f ? Green : HCyan);
			Text(Frac >= 1.f ? FString(TEXT("HOTOVO")) : FString::Printf(TEXT("%.1f %%"), Frac * 100.f), W - 24 - 218, 28, Frac >= 1.f ? Green : HBone, 0.7f);
			const FString Moon = FString::Printf(TEXT("Měsíc %.1f %%"), Pl->GetCleanedFraction() * 100.f);
			Text(Moon, W - 24 - 12 - TextW(Moon, 0.42f), 33, HCyanDim * 1.6f, 0.42f);
			HoloBar(W - 24 - 218, 56, 206, 5, Frac, SecC, 0.f, 5.f);
		}
	}

	// nádrž: od 13. 12. je jako řádek PRACH v panelu skafandru vlevo dole (kreslí se výš s životními funkcemi)

	// vpravo dole: kredity, vedle chitin, nad nimi příjem (jen když něco přichází)
	{
		const FString M = FString::Printf(TEXT("%.0f"), Eco->GetCredits());
		const float MW = TextW(M, 1.0f), PWd = MW + 96.f, PXm = W - 24 - PWd, PYm = 720 - 24 - 44;
		HoloPanel(PXm, PYm, PWd, 44, TEXT("KREDITY"), HAmber);
		Icon(TEXT("coin"), W - 24 - 40, PYm + 7, 30, HAmber);
		Text(M, PXm + 12, PYm + 6, HAmber, 1.0f);
		float CX0 = PXm - 12.f;
		if (Eco->bPlanetTools && Eco->Chitin > 0)
		{
			const FString Cs = FString::Printf(TEXT("%d"), Eco->Chitin);
			const float CWd = TextW(Cs, 0.8f) + 50.f;
			HoloPanel(CX0 - CWd, PYm, CWd, 44, TEXT("CHITIN"), HViolet);
			Icon(TEXT("chitin"), CX0 - 38, PYm + 8, 28, HViolet);
			Text(Cs, CX0 - CWd + 10, PYm + 8, FLinearColor(0.78f, 0.6f, 1.f), 0.8f);
		}
		if (ShownIncome > 0.05f) { const FString In = FString::Printf(TEXT("+%.1f kr/s"), ShownIncome); Text(In, W - 24 - TextW(In, 0.48f), PYm - 34, HCyanDim * 1.6f, 0.48f); }
	}

	// ovládání vpravo: jen první minutu hry, pak se schová; F1 ho kdykoli ukáže / schová (testeři: „milion informací“)
	{
		const double NowH = GetWorld()->GetTimeSeconds();
		if (HintsT0 < -1e11 || NowH < HintsT0 - 1e5) { HintsT0 = NowH; }
		if (PC->WasInputKeyJustPressed(EKeys::F1)) { bHints = !bHints; }
		const float Age = static_cast<float>(NowH - HintsT0), Show = bHints ? 1.f : FMath::Clamp((60.f - Age) / 2.f, 0.f, 1.f);
		if (Show <= 0.f && Age < 75.f) { Text(TEXT("[F1] ovládání"), W - 24 - TextW(TEXT("[F1] ovládání"), 0.45f), 180, FLinearColor(HCyan.R, HCyan.G, HCyan.B, FMath::Clamp((75.f - Age) / 3.f, 0.f, 0.8f)), 0.45f); }
		if (Show > 0.f)
		{

			struct FKeyHint { const TCHAR* Key; const TCHAR* Label; };
			static const FKeyHint All[] = { { TEXT("LMB"), TEXT("Vysav\u00e1n\u00ed") }, { TEXT("E"), TEXT("Stanice") }, { TEXT("Tab"), TEXT("Stav\u011bt") }, { TEXT("X"), TEXT("Tanker") }, { TEXT("M"), TEXT("Mapa") }, { TEXT("V"), TEXT("Otřít hledí") }, { TEXT("C"), TEXT("Fotoaparát") }, { TEXT("G"), TEXT("Prachová clona") } };
			const AMyProjectCharacter* HMe = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			TArray<FKeyHint> Hints; // C jen s polaroidem, G jen s vysavačem v ruce
			for (const FKeyHint& H : All)
			{
				if (H.Key[0] == 'C' && Eco->GetLevel(TEXT("polaroid")) <= 0) { continue; }
				if (H.Key[0] == 'G' && (!HMe || HMe->GetHand() != 0)) { continue; }
				Hints.Add(H);
			}
			float Y = 100.f;
			HoloPanel(W - 24 - 164, 88, 164, static_cast<float>(Hints.Num()) * 30.f + 18.f, bHints ? TEXT("OVLÁDÁNÍ  [F1]") : TEXT("OVLÁDÁNÍ"), HCyan, Show);
			for (const FKeyHint& H : Hints)
			{
				const float KW = FMath::Max(22.f, TextW(H.Key, 0.5f) + 12.f);
				Text(H.Label, W - 36 - KW - 8 - TextW(H.Label, 0.5f), Y + 3, HCyan * 0.85f, 0.5f);
				HoloKey(W - 36 - KW, Y, H.Key, 0.5f);
				Y += 30.f;
			}
		}
	}

	// Day / night banner with base integrity (top centre, under the compass)
	for (ADayNightDirector* DN : TActorRange<ADayNightDirector>(GetWorld()))
	{
		const bool bNight = DN->IsNight();
		const int32 Sec = FMath::CeilToInt(DN->GetTimeLeft());
		const float HP = DN->GetMaxBaseHealth() > 0.f ? FMath::Clamp(DN->GetBaseHealth() / DN->GetMaxBaseHealth(), 0.f, 1.f) : 0.f;
		// úzký pruh pod kompasem (dřív velký panel, za kterým mizela hlášení): DEN / čas / základna / nepřátelé v jednom řádku
		const bool bDusk = DN->GetPhase() == ENightPhase::Twilight;
		const FLinearColor PhC = bNight ? Red : bDusk ? FLinearColor(1.f, 0.45f, 0.25f) : Orange;
		const FString PhS = FString::Printf(TEXT("%s %d"), bNight ? TEXT("NOC") : bDusk ? TEXT("SOUMRAK") : TEXT("DEN"), DN->GetDay());
		const FString Tm = FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60);
		const FString Ex = bNight ? FString::Printf(TEXT("pavouci %d"), DN->GetEnemiesAlive()) : bDusk ? FString(TEXT("brzy vylezou!")) : FString();
		{ // den a čas na koncích kompasu; za soumraku a v noci pod kompasem základna a pavouci
			const float CXd = MidX - 220.f;
			Text(PhS, CXd + 12, 30, PhC, 0.52f);
			Text(Tm, MidX + 220.f - 12 - TextW(Tm, 0.52f), 30, Light, 0.52f);
			if (bNight || bDusk || HP < 0.999f)
			{
				const float SW = 330.f, DX = MidX - SW * 0.5f, DY = 82.f;
				HoloPanel(DX, DY, SW, 24, FString(), PhC);
				Text(TEXT("ZÁKLADNA"), DX + 12, DY + 3, HCyanDim * 1.6f, 0.45f);
				HoloBar(DX + 84, DY + 8, 100, 8, HP, HP > 0.5f ? Green : Red, 0.f, 5.f);
				if (!Ex.IsEmpty()) { Text(Ex, DX + 196, DY + 2, bNight ? Light : FLinearColor(1.f, 0.45f, 0.25f), 0.5f); }
			}
		}
		if (DN->ReportLeft > 0.f && Eco->StationMenu == 0) // ranní protokol směny: CRT výpis, řádky se tisknou postupně (účtenka noci + co viděl počítač stanice)
		{
			const FNightReport& R = DN->GetReport();
			const ALunarTerminal* RTm = ALunarTerminal::Get(GetWorld());
			TArray<TPair<FString, bool>> Ls;
			Ls.Add({ FString::Printf(TEXT("Zabití pavouci     %d"), R.Kills), false });
			Ls.Add({ FString::Printf(TEXT("Sebraný chitin     %d"), R.Chitin), false });
			if (R.Eaten > 0.05f) { Ls.Add({ FString::Printf(TEXT("Snědený prach      %.1f kg"), R.Eaten), true }); }
			if (R.Stunned > 0) { Ls.Add({ FString::Printf(TEXT("Omráčení roboti    %d"), R.Stunned), true }); }
			if (RTm) { for (const TPair<FString, bool>& L : RTm->ReportLines) { Ls.Add(L); } }
			Ls.Add({ FString::Printf(TEXT("Opravy            -%.0f kr"), R.Repair), R.Repair > 0.f });
			Ls.Add({ FString::Printf(TEXT("Odměna za noc     +%.0f kr"), R.Bonus), false });
			const float Age = 14.f - DN->ReportLeft, Out = FMath::Clamp(DN->ReportLeft / 0.5f, 0.f, 1.f);
			const float RW = LeftW, RH = 74.f + Ls.Num() * 21.f + 30.f, RX = LeftX, RY = TakeLeft(RH);   // levý sloupec pod hlášením
			const float On = FMath::Clamp(Age / 0.3f, 0.f, 1.f) * Out;
			HoloPanel(RX, RY, RW, RH * On, TEXT("PROTOKOL"), HAmber);
			if (On >= 1.f)
			{
				const FLinearColor Am(1.f, 0.62f, 0.16f), Ph(0.95f, 0.86f, 0.62f), Bad(1.f, 0.3f, 0.15f);
				Text(FString::Printf(TEXT("> PROTOKOL SMĚNY // NOC %d"), R.Day), RX + 16.f, RY + 12.f, Am, 0.62f);
				Rect(FLinearColor(0.55f, 0.42f, 0.2f), RX + 16.f, RY + 40.f, RW - 32.f, 2.f);
				const int32 Shown = FMath::Clamp(static_cast<int32>((Age - 0.3f) * 5.f), 0, Ls.Num());
				for (int32 I = 0; I < Shown; ++I) { Text(Ls[I].Key, RX + 18.f, RY + 50.f + I * 21.f, Ls[I].Value ? Bad : Ph, 0.5f); }
				if (Shown == Ls.Num())
				{
					const float Total = static_cast<float>(R.Bonus - R.Repair);
					Text(FString::Printf(TEXT("CELKEM %+.0f kr   %s"), Total, R.bHeld ? TEXT("ZÁKLADNA DRŽÍ") : TEXT("ZÁKLADNA PADLA")), RX + 18.f, RY + 56.f + Ls.Num() * 21.f, R.bHeld ? Am : Bad, 0.56f);
				}
				for (float Yy = RY + 4.f; Yy < RY + RH - 4.f; Yy += 3.f) { Rect(FLinearColor(0.f, 0.f, 0.f, 0.16f), RX + 4.f, Yy, RW - 8.f, 1.f); }
			}
		}
	}

	if (Me0 && Me0->GetMapView() != 0) // mapa: hnízda jako fialové značky s názvem úrovně, vozidlo oranžově
	{
		if (!Eco->bDriving)
		{
			for (const ALunarVehicle* V : TActorRange<ALunarVehicle>(GetWorld()))
			{
				const FVector P = Project(V->GetActorLocation() + V->GetActorUpVector() * 300.0);
				if (P.Z <= 0.f) { continue; }
				Box(Orange, P.X / S - 8, P.Y / S - 8, 16, 16, 4.f);
				Text(TEXT("VOZIDLO"), P.X / S - TextW(TEXT("VOZIDLO"), 0.45f) * 0.5f, P.Y / S + 10, Orange, 0.45f);
			}
		}
		for (const ALunarNest* Ne : TActorRange<ALunarNest>(GetWorld()))
		{
			const FVector P = Project(Ne->Center() + Ne->Dir * 300.0);
			if (P.Z <= 0.f) { continue; }
			const FLinearColor C = Ne->bCleared ? FLinearColor(0.4f, 0.4f, 0.45f) : FLinearColor(0.72f, 0.42f, 1.f);
			Box(C, P.X / S - 7, P.Y / S - 7, 14, 14, 4.f);
			const FString T = Ne->bCleared ? FString(TEXT("vyčištěno")) : FString(LunarNests::TierName[Ne->Tier]);
			Text(T, P.X / S - TextW(T, 0.42f) * 0.5f, P.Y / S + 9, C, 0.42f);
		}
		if (const ALunarContract* Ct = ALunarContract::Get(GetWorld())) // zóny denní zakázky: velká tyrkysová značka
		{
			TArray<FVector> Pts; Ct->MapPoints(Pts);
			const FLinearColor C(0.1f, 0.95f, 1.f, 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f));
			for (const FVector& Pt : Pts)
			{
				const FVector P = Project(Pt);
				if (P.Z <= 0.f) { continue; }
				Box(C, P.X / S - 11, P.Y / S - 11, 22, 22, 4.f);
				Text(TEXT("ZAKÁZKA"), P.X / S - TextW(TEXT("ZAKÁZKA"), 0.5f) * 0.5f, P.Y / S + 13, C, 0.5f);
			}
		}
		if (const ALunarSupply* Sp = ALunarSupply::Get(GetWorld()); Sp && Sp->State == 2) // zásobovací raketa
		{
			const FVector P = Project(Sp->RocketAt());
			if (P.Z > 0.f) { Box(Orange, P.X / S - 9, P.Y / S - 9, 18, 18, 9.f); Text(TEXT("ZÁSOBY"), P.X / S - TextW(TEXT("ZÁSOBY"), 0.45f) * 0.5f, P.Y / S + 11, Orange, 0.45f); }
		}
		if (const ALunarFear* Fr = ALunarFear::Get(GetWorld()); Fr && Fr->LieMap > 0.f) // mapa lže: v základně je druhý zametač
		{
			for (const ALunarPlanet* LPl : TActorRange<ALunarPlanet>(GetWorld()))
			{
				const FVector P = Project(LPl->PoleTop() + FVector(-260.0, 180.0, 150.0));
				if (P.Z > 0.f) { const FLinearColor C(1.f, 0.62f, 0.16f); Box(C, P.X / S - 6, P.Y / S - 6, 12, 12, 6.f); Text(FString::Printf(TEXT("ZAMETAČ %d"), ALunarFear::Sweeper(GetWorld())), P.X / S - 40, P.Y / S + 9, C, 0.42f); }
				break;
			}
		}
		for (const ALunarHideSpot* Hs : TActorRange<ALunarHideSpot>(GetWorld())) // úkryty: tyrkysově s plnou vzduchovou kapsou, šedě prázdné
		{
			const FVector P = Project(Hs->GetActorLocation() + Hs->GetActorUpVector() * 200.0);
			if (P.Z <= 0.f) { continue; }
			const FLinearColor C = Hs->bAir ? FLinearColor(0.3f, 0.95f, 1.f) : FLinearColor(0.45f, 0.45f, 0.48f);
			Box(C, P.X / S - 6, P.Y / S - 6, 12, 12, 2.f);
			const FString T = Hs->bAir ? FString(TEXT("ÚKRYT O2")) : FString(TEXT("ÚKRYT"));
			Text(T, P.X / S - TextW(T, 0.4f) * 0.5f, P.Y / S + 8, C, 0.4f);
		}
		if (const ALunarFault* Fl = ALunarFault::Get(GetWorld())) // noční poruchy: rudě blikající značka
		{
			for (int32 K = 0; K < 3; ++K)
			{
				if (!Fl->bBroken[K]) { continue; }
				const FVector P = Project(Fl->SiteAt(K) + FVector(0, 0, 300));
				if (P.Z <= 0.f || FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.8f) > 0.55f) { continue; }
				Box(FLinearColor(1.f, 0.15f, 0.1f), P.X / S - 9, P.Y / S - 9, 18, 18, 9.f);
				Text(TEXT("PORUCHA"), P.X / S - TextW(TEXT("PORUCHA"), 0.45f) * 0.5f, P.Y / S + 11, FLinearColor(1.f, 0.25f, 0.15f), 0.45f);
			}
		}
		if (const ALunarDig* Dg = ALunarDig::Get(GetWorld()); Dg && !Dg->WreckAt().IsZero()) // vrak předchozího zametače
		{
			const FVector P = Project(Dg->WreckAt());
			if (P.Z > 0.f)
			{
				const FLinearColor C(1.f, 0.25f, 0.15f);
				Box(C, P.X / S - 7, P.Y / S - 7, 14, 14, 2.f);
				Text(TEXT("VRAK 211"), P.X / S - TextW(TEXT("VRAK 211"), 0.42f) * 0.5f, P.Y / S + 9, C, 0.42f);
			}
		}
	}

	// hnízdo kolem hráče: název úrovně, počet staveb a životy úlu (jako obrazovka města v Heroes)
	if (Me0 && Eco->StationMenu == 0)
	{
		for (const ALunarNest* Ne : TActorRange<ALunarNest>(GetWorld()))
		{
			if (Ne->bCleared || FVector::Dist(Ne->Center(), Me0->GetActorLocation()) > Ne->AggroRadius()) { continue; }
			const FLinearColor Pu(0.72f, 0.42f, 1.f);
			const float BX = MidX - 190.f, BY = 186.f;
			Box(Panel, BX, BY, 380, 58, 12.f);
			Rect(Pu, BX + 14, BY, 352, 3);
			const FString T = Ne->TitleText();
			Text(T, MidX - TextW(T, 0.55f) * 0.5f, BY + 8, Pu, 0.55f);
			for (int32 I = 0; I < Ne->PartNum(); ++I)
			{
				if (Ne->PartKind(I) != ENestPart::Hive && Ne->PartKind(I) != ENestPart::Throne) { continue; }
				const FString L = Ne->PartLabel(I);
				Text(L, BX + 16, BY + 32, Light, 0.45f);
				Rect(Border, BX + 180, BY + 37, 184, 8);
				const float F = FMath::Clamp(Ne->PartHealth(I) / FMath::Max(1.f, Ne->PartMax(I)), 0.f, 1.f);
				Rect(Pu, BX + 180, BY + 37, 184 * F, 8);
			}
			break;
		}
	}

	// Panel nástrojů na planetě (dole uprostřed)
	if (Eco->bPlanetTools && Eco->StationMenu == 0)
	{
		const float PX = Canvas->SizeX / S * 0.5f - 309.f, BarW = 618.f;   // lišta dole uprostřed (od 13. 12. menší: 4 × 150)
		if (const AMyProjectCharacter* PMe = Cast<AMyProjectCharacter>(PC->GetPawn()))
		{
			if (PMe->IsBuilding())
			{
				const float BW = BarW;
				HoloPanel(PX, 602, BW, 34, TEXT("STAVBA"), HAmber);
				Rect(HAmber, PX + 10, 610, 3, 18);
				Text(Eco->BuildItem >= 5 ? FString(TEXT("LMB postavit věž   R otočit   PMB na věž = zbourat (cena zpět)   Q konec")) : Eco->BuildItem == 4 ? (Eco->RobotStock > 0 ? FString::Printf(TEXT("Robot (v invent\u00e1\u0159i %d, zdarma): zami\u0159 na prachov\u00fd kontejner, LMB p\u0159idat, PMB odebrat   Q konec"), Eco->RobotStock) : FString::Printf(TEXT("Robot (%.0f kr): zami\u0159 na prachov\u00fd kontejner, LMB p\u0159idat, PMB odebrat   Q konec"), LunarRobot::PriceFor(ALunarRobots::Owned(GetWorld(), Eco->RobotStock)))) : FString(TEXT("LMB polo\u017eit (dr\u017e a t\u00e1hni)   R oto\u010dit   PMB zbourat   Q konec")), PX + 24, 610, Light, 0.5f);
				if (Eco->BuildCount > 0) // součet ceny nad ukazatelem
				{
					const FString Info = FString::Printf(TEXT("%d ks = %.0f kr%s"), Eco->BuildCount, Eco->BuildCost, Eco->BuildNote.IsEmpty() ? TEXT("") : *(FString(TEXT("  -  ")) + Eco->BuildNote));
					HoloPanel(PX, 560, BW, 32, FString(), Eco->bBuildOk ? Green : Red);
					Text(Info, PX + 16, 564, Eco->bBuildOk ? Green : Red, 0.6f);
				}
			}
			else if (PMe->IsCarrying()) { HoloPanel(PX, 602, BarW, 34, TEXT("TANKER"), HAmber); Rect(HAmber, PX + 10, 610, 3, 18); Text(TEXT("Tanker (a\u017e 5 kg) v n\u00e1ru\u010di: LMB polo\u017e\u00ed na p\u00e1s, X schov\u00e1"), PX + 24, 610, Light, 0.5f); }
		}
		const AMyProjectCharacter* HMe = Cast<AMyProjectCharacter>(PC->GetPawn());
		if (HMe && HMe->IsDriving()) // ve vozidle: ovládání místo nástrojů
		{
			HoloPanel(PX, 640, BarW, 56, TEXT("VOZIDLO"), HAmber);
			Icon(TEXT("veh_sweeper"), PX + 8, 648, 40, HBone);
			Text(Eco->VehDef().Name, PX + 58, 645, Orange, 0.58f);
			Text(TEXT("W/S jízda   A/D zatáčení   LMB sání   E vysypat / vystoupit"), PX + 58, 669, Light, 0.46f);
		}
		else
		{
			// lišta: 1 a 2 úklid, 3 páčidlo (vždy), 4 střelná zbraň (vybavená v inventáři)
			const float HX0 = PX;
			const int32 Hand = HMe ? HMe->GetHand() : 0, Gun = LunarWeapons::Equipped(Eco);
			auto Slot = [&](float SlX, float SlY, bool bOn, int32 Num, const TCHAR* Ic, const FString& Name, float Sc) // holo dlaždice: aktivní jantarová s výplní a závorkami
			{
				HoloPanel(SlX, SlY, 150, 44, FString(), bOn ? HAmber : HCyan, bOn ? 1.f : 0.6f);
				if (bOn) { Rect(FLinearColor(HAmber.R, HAmber.G, HAmber.B, 0.14f), SlX + 2, SlY + 2, 146, 40); Rect(HAmber, SlX + 8, SlY + 40, 134, 2); }
				if (Ic) { Rect(FLinearColor(0.f, 0.f, 0.f, 0.6f), SlX + 6, SlY + 6, 32, 32); Icon(Ic, SlX + 7, SlY + 7, 30, bOn ? HAmber : HBone); }
				HoloKey(SlX + 44, SlY + 3, FString::FromInt(Num), 0.38f, bOn);
				float NW = 0.f, NH = 0.f; GetTextSize(Name, NW, NH, Font, Sc * S); const float NSc = NW / S > 100.f ? Sc * 100.f / (NW / S) : Sc;   // dlouhý název se zmenší, ať nepřeteče
				Text(Name, SlX + 44, SlY + 22, bOn ? HAmber : (Ic ? HBone : HBoneDim), NSc);
			};
			for (int32 I = 2; I < 4; ++I)
			{
				const bool bOn = Hand == I - 1 && (I == 2 || Gun > 0);
				const float SlX = HX0 + I * 156, SlY = 720 - 24 - 44;
				const int32 Wp = I == 2 ? 0 : Gun;
				Slot(SlX, SlY, bOn, I + 1, I == 2 || Gun > 0 ? LunarWeapons::Defs[Wp].Icon : nullptr, I == 2 || Gun > 0 ? FString(LunarWeapons::Defs[Wp].Name) : FString(TEXT("(bez zbraně)")), 0.5f);
			}
			for (int32 I = 0; I < 2; ++I) // jen dva nástroje u sebe (slot 1 a 2)
			{
				const int32 T = Eco->Slots[I];
				const bool bOn = T >= 0 && Eco->ActiveTool == T && HMe && HMe->GetTool() == 0 && Hand == 0;
				const float SlX = HX0 + I * 156, SlY = 720 - 24 - 44;
				static const TCHAR* const SlotIco[LunarTools::Count] = { TEXT("tool_0"), TEXT("tool_1"), TEXT("tool_2"), TEXT("tool_3"), TEXT("tool_4"), TEXT("tool_5"), TEXT("tool_6") };
				Slot(SlX, SlY, bOn, I + 1, T >= 0 ? SlotIco[T] : nullptr, T >= 0 ? FString(LunarTools::Defs[T].Name) : FString(TEXT("(pr\u00e1zdn\u00fd)")), 0.52f);
			}
		}
	}

	// Tool bar / build mode (bottom centre)
	if (const AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn()); Me && !Eco->IsShopOpen() && !Eco->bPlanetTools)
	{
		const float BX = Canvas->SizeX / S * 0.5f;
		// hotbar: 3 tools and 3 buildable items (count = how many are in the inventory)
		static const TCHAR* Names[6] = { TEXT("1 Vysava\u010d"), TEXT("2 Vrt\u00e1k"), TEXT("3 P\u00e1lka"), TEXT("4 P\u00e1s"), TEXT("5 Tov\u00e1rna"), TEXT("6 Prodej") };
		const float X0 = BX - 3 * 112.f;
		if (Me->IsBuilding())
		{
			const EFab T = static_cast<EFab>(Me->GetBuildType());
			const FString Line = FString::Printf(TEXT("%s: R oto\u010dit  LMB postavit  PMB zbourat  B koupit za %.0f kr (Shift = 10)  |  G propojit termin\u00e1l s p\u00e1sem"), *ALunarFactory::NameOf(T).ToString(), ALunarFactory::Cost(T));
			Rect(PanelFlat, BX - 380, 600, 760, 34);
			Rect(Blue, BX - 380, 600, 760, 4);
			Text(Line, BX - 368, 612, Light, 0.55f);
		}
		for (int32 I = 0; I < 6; ++I)
		{
			const bool bOn = Me->GetTool() == I;
			const FString Label = I >= 3 ? FString::Printf(TEXT("%s x%d"), Names[I], Eco->GetStock(I - 2)) : FString(Names[I]);
			Rect(bOn ? Orange : Panel, X0 + I * 112, 646, 104, 34);
			Text(Label, X0 + I * 112 + 10, 654, bOn ? Dark : Light, 0.6f);
		}
	}

	// Inventory (I): tools, resources, buyable items and automation at a glance.
	if (!Eco->IsMenuOpen() && !Eco->IsShopOpen() && Eco->StationMenu == 0 && (PC->WasInputKeyJustPressed(EKeys::I) || (bInventory && (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace)))))
	{
		bInventory = !bInventory;
		if (Eco->bPlanetTools) // myš na tlačítka, pohled stojí
		{
			PC->bShowMouseCursor = bInventory; PC->SetIgnoreLookInput(bInventory);
			if (bInventory) { FInputModeGameAndUI M; M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); M.SetHideCursorDuringCapture(false); PC->SetInputMode(M); }
			else { PC->SetInputMode(FInputModeGameOnly()); }
		}
	}
	if (bInventory && Eco->bPlanetTools && !Eco->IsMenuOpen())
	{
		const float PW = 800.f, PH = 452.f, PX = (Canvas->SizeX / S - PW) * 0.5f, PY = 110.f;
		Shadow(PX, PY, PW, PH);
		Box(Panel, PX, PY, PW, PH, 14.f);
		Rect(Orange, PX + 16, PY, PW - 32, 4);
		Text(TEXT("INVENTÁŘ"), PX + 24, PY + 16, Orange, 0.9f);
		Text(TEXT("[I] zavřít"), PX + PW - 110, PY + 24, Dim, 0.5f);
		auto Card = [&](float X, float Y, float W, float Hh, const TCHAR* Ico, const FString& Num, const FString& Name, const FString& Info, bool bHi)
		{
			Box(bHi ? Orange : Row, X, Y, W, Hh, 10.f);
			Box(Chip, X + 8, Y + (Hh - 48) * 0.5f, 48, 48, 9.f);
			if (Ico) { Icon(Ico, X + 10, Y + (Hh - 44) * 0.5f, 44); }
			if (!Num.IsEmpty()) { Text(Num, X + 66, Y + 8, bHi ? Dark : Dim, 0.45f); }
			Text(Name, X + 66, Y + 22, bHi ? Dark : Light, 0.62f);
			Text(Info, X + 66, Y + Hh - 24, bHi ? Dark : Dim, 0.44f);
		};
		const AMyProjectCharacter* IMe = Cast<AMyProjectCharacter>(PC->GetPawn());
		const int32 IHand = IMe ? IMe->GetHand() : 0;
		// ÚKLID
		const float LX = PX + 24, RX = PX + 412, CW = 364;
		Text(TEXT("ÚKLID"), LX, PY + 62, Dim, 0.55f);
		static const TCHAR* const ToolIco[LunarTools::Count] = { TEXT("tool_0"), TEXT("tool_1"), TEXT("tool_2"), TEXT("tool_3"), TEXT("tool_4"), TEXT("tool_5"), TEXT("tool_6") };
		for (int32 I = 0; I < 2; ++I)
		{
			const int32 T = Eco->Slots[I];
			const bool bHi = T >= 0 && Eco->ActiveTool == T && IHand == 0;
			Card(LX, PY + 86 + I * 76, CW, 68, T >= 0 ? ToolIco[T] : nullptr, FString::Printf(TEXT("%d"), I + 1), T >= 0 ? FString(LunarTools::Defs[T].Name) : FString(TEXT("(prázdný slot)")),
				T >= 0 ? FString::Printf(TEXT("záběr %.0f x %.0f cm, dosah %.1f m"), LunarTools::Width(T, Eco->ToolLevel[T]), LunarTools::Defs[T].Depth, LunarTools::Defs[T].Reach / 100.f) : FString(TEXT("nástroj si vezmi ve stanici NÁSTROJE")), bHi);
		}
		Text(TEXT("Nástroje vyměníš ve stanici NÁSTROJE v hale."), LX, PY + 246, Dim, 0.46f);
		Box(Row, LX, PY + 276, CW, 150, 10.f);
		const FString Res[4][2] = {
			{ TEXT("Prach v nádrži"), FString::Printf(TEXT("%.1f / %.0f kg"), Eco->GetInventory(), Eco->GetInventoryCapacity()) },
			{ TEXT("Kredity"), FString::Printf(TEXT("%.0f kr"), Eco->GetCredits()) },
			{ TEXT("Chitin"), FString::Printf(TEXT("%d"), Eco->Chitin) },
			{ TEXT("Roboti v inventáři"), FString::Printf(TEXT("%d"), Eco->RobotStock) },
		};
		for (int32 I = 0; I < 4; ++I) { Text(Res[I][0], LX + 16, PY + 290 + I * 32, Dim, 0.55f); Text(Res[I][1], LX + CW - 16 - TextW(Res[I][1], 0.6f), PY + 289 + I * 32, Light, 0.6f); }
		// SOUBOJ
		Text(TEXT("SOUBOJ"), RX, PY + 62, Dim, 0.55f);
		Card(RX, PY + 86, CW, 68, LunarWeapons::Defs[0].Icon, TEXT("3"), LunarWeapons::Defs[0].Name, TEXT("vždy u sebe  ·  LMB úder  ·  45 poškození"), IHand == 1);
		Text(TEXT("STŘELNÁ ZBRAŇ  (klávesa 4 nebo PMB)"), RX, PY + 170, Dim, 0.5f);
		const int32 Gun = LunarWeapons::Equipped(Eco);
		for (int32 G = 1; G <= 2; ++G)
		{
			const LunarWeapons::FDef& D = LunarWeapons::Defs[G];
			const bool bOwn = LunarWeapons::Has(Eco, G), bEq = Gun == G;
			const float Y = PY + 194 + (G - 1) * 116;
			const FString Info = bOwn || G == 2 ? FString::Printf(TEXT("%s  ·  %.0f poškození  ·  %.1f ran/s"), D.bAuto ? TEXT("automatická") : TEXT("poloautomatická"), D.Damage, 1.f / D.Cooldown)
				: FString(TEXT("nenalezeno: někde v základně leží..."));
			Card(RX, Y, CW, 68, bOwn ? D.Icon : nullptr, TEXT("4"), bOwn || G == 2 ? FString(D.Name) : FString(TEXT("???")), Info, bEq && IHand == 2);
			if (bEq) { Text(TEXT("VYBAVENO"), RX + CW - 16 - TextW(TEXT("VYBAVENO"), 0.5f), Y + 8, Green, 0.5f); }
			else if (bOwn) { if (Button(RX, Y + 74, CW, 32, TEXT("VYBAVIT"), true, Orange)) { Eco->SetLevel(LunarWeapons::Gun, G); } }
			else if (G == 2)
			{
				const bool bCan = Eco->GetCredits() >= D.Price;
				if (Button(RX, Y + 74, CW, 32, FString::Printf(TEXT("KOUPIT ZA %.0f kr"), D.Price), bCan, Orange) && bCan)
				{
					Eco->AddCredits(-D.Price); Eco->SetLevel(LunarWeapons::Owned(G), 1); Eco->SetLevel(LunarWeapons::Gun, G);
					if (G == 2) { Eco->SetLevel(TEXT("rivets"), Eco->GetLevel(TEXT("rivets")) + 40); Eco->ShowMessage(FText::FromString(TEXT("Nýtovačka: 40 speciálních nýtů v zásobníku. Další jen ze zásobovací rakety a za splněné zakázky.")), 5.f); }
				}
			}
		}
	}
	else if (bInventory && !Eco->IsMenuOpen() && !Eco->IsShopOpen())
	{
		const AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn());
		const float PX = 340.f, PY = 100.f, PW = 600.f, PH = 500.f;
		Box(Panel, PX, PY, PW, PH, 18.f);
		Rect(Orange, PX + 7, PY + 52, PW - 14, 2);
		Text(TEXT("INVENT\u00c1\u0158"), PX + 20, PY + 16, Orange, 0.9f);
		Text(TEXT("I zav\u0159\u00edt"), PX + PW - 100, PY + 22, Dim, 0.5f);
		// tools
		Text(TEXT("N\u00c1STROJE"), PX + 20, PY + 62, Dim, 0.55f);
		static const TCHAR* ToolNames[3] = { TEXT("1 Vysava\u010d"), TEXT("2 Vrt\u00e1k"), TEXT("3 P\u00e1lka") };
		static const TCHAR* ToolInfo[3] = { TEXT("LMB sac\u00ed prach"), TEXT("Q / LMB kope"), TEXT("LMB \u00fader") };
		const bool bDrill = Eco->GetLevel(FName(TEXT("drill"))) > 0;
		for (int32 I = 0; I < 3; ++I)
		{
			const bool bHave = I != 1 || bDrill;
			const float X = PX + 20 + I * 190;
			Rect(Me && Me->GetTool() == I ? Orange : Row, X, PY + 84, 180, 56);
			Text(ToolNames[I], X + 10, PY + 92, Me && Me->GetTool() == I ? Dark : (bHave ? Light : Dim), 0.65f);
			Text(bHave ? FString(ToolInfo[I]) : FString(TEXT("zamknuto (obchod)")), X + 10, PY + 116, Me && Me->GetTool() == I ? Dark : Dim, 0.45f);
		}
		// resources
		Text(TEXT("SUROVINY"), PX + 20, PY + 158, Dim, 0.55f);
		Text(FString::Printf(TEXT("Prach v kapse: %.0f / %.0f   (F prodat u dep\u00e1 nebo termin\u00e1lu)"), Eco->GetInventory(), Eco->GetInventoryCapacity()), PX + 20, PY + 180, Light, 0.55f);
		Text(FString::Printf(TEXT("Kredity: %.0f      P\u0159\u00edjem: %.1f / s      Dod\u00e1no prachu: %.0f"), Eco->GetCredits(), Eco->GetAverageIncome(), Eco->GetDeliveredDust()), PX + 20, PY + 204, Light, 0.55f);
		// buyable items
		Text(TEXT("P\u0158EDM\u011aTY (kup kl\u00e1vesou B s p\u0159edm\u011btem v ruce)"), PX + 20, PY + 244, Dim, 0.55f);
		int32 Built[4] = { 0, 0, 0, 0 };
		for (ALunarFactory* F : TActorRange<ALunarFactory>(GetWorld())) { for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { ++Built[static_cast<int32>(P.Value.Type) & 3]; } }
		static const TCHAR* ItemNames[3] = { TEXT("4 P\u00e1s"), TEXT("5 Tov\u00e1rna"), TEXT("6 Prodej") };
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = PX + 20 + I * 190;
			const EFab T = static_cast<EFab>(I + 1);
			Rect(Me && Me->GetTool() == I + 3 ? Orange : Row, X, PY + 266, 180, 76);
			const FLinearColor C = Me && Me->GetTool() == I + 3 ? Dark : Light;
			Text(ItemNames[I], X + 10, PY + 274, C, 0.65f);
			Text(FString::Printf(TEXT("v invent\u00e1\u0159i: %d"), Eco->GetStock(I + 1)), X + 10, PY + 298, C, 0.5f);
			Text(FString::Printf(TEXT("postaveno: %d   cena %.0f kr"), Built[I + 1], ALunarFactory::Cost(T)), X + 10, PY + 318, Me && Me->GetTool() == I + 3 ? Dark : Dim, 0.42f);
		}
		// automation
		Text(TEXT("AUTOMATIZACE"), PX + 20, PY + 360, Dim, 0.55f);
		int32 Drones = 0, Robots = 0, Terms = 0, Assigned = 0;
		for (AAutomationUnit* U : TActorRange<AAutomationUnit>(GetWorld())) { if (U->IsGround()) { ++Robots; } else { ++Drones; } }
		for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { ++Terms; Assigned += DT->AssignedDrones; }
		Text(FString::Printf(TEXT("Drony: %d   Roboti: %d   P\u0159i\u0159azeno termin\u00e1l\u016fm: %d   Termin\u00e1ly: %d"), Drones, Robots, Assigned, Terms), PX + 20, PY + 382, Light, 0.55f);
		Text(TEXT("Termin\u00e1l: T postavit (500 kr), E/R dron +1/-1, G propojit s p\u00e1sem"), PX + 20, PY + 406, Dim, 0.5f);
		Text(TEXT("P\u00e1s z termin\u00e1lu -> tov\u00e1rna (50 prachu = cihla za 100 kr) -> prodejn\u00ed plo\u0161ina"), PX + 20, PY + 430, Dim, 0.5f);
		Text(TEXT("Hotbar: kl\u00e1vesy 1-6 nebo kole\u010dko my\u0161i"), PX + 20, PY + 462, Dim, 0.5f);
	}

	// Crosshair (blaster)
	if (!Eco->IsShopOpen())
	{
		const float CX = Canvas->SizeX * 0.5f, CY = Canvas->SizeY * 0.5f;
		const float Sc = Canvas->SizeY / 720.f;   // holo zaměřovač: čtyři kostěné rysky s mezerou a tyrkysová tečka
		const FLinearColor Cross(HBone.R, HBone.G, HBone.B, 0.85f);
		DrawRect(Cross, CX - 13 * Sc, CY - 1 * Sc, 7 * Sc, 2 * Sc);
		DrawRect(Cross, CX + 6 * Sc, CY - 1 * Sc, 7 * Sc, 2 * Sc);
		DrawRect(Cross, CX - 1 * Sc, CY - 13 * Sc, 2 * Sc, 7 * Sc);
		DrawRect(Cross, CX - 1 * Sc, CY + 6 * Sc, 2 * Sc, 7 * Sc);
		DrawRect(FLinearColor(HCyan.R, HCyan.G, HCyan.B, 0.9f), CX - 1.5f * Sc, CY - 1.5f * Sc, 3 * Sc, 3 * Sc);
	}

	// Popisky stanic a základny ve světě (místo TextRender, který neumí české znaky): velikost podle vzdálenosti, schované za zdí
	if (Eco->StationMenu == 0 && PC->PlayerCameraManager)
	{
		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
		const float Focal = Canvas->SizeX * 0.5f / FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
		float W0 = 0.f, H0 = 1.f;
		GetTextSize(TEXT("ÁŘy"), W0, H0, Font, 1.f);
		auto Label = [&](const FVector& Wp, const FString& Str, const FLinearColor& C, float Size, const AActor* Skip)
		{
			const float Dist = FVector::Dist(Cam, Wp);
			const float Scale = Size / FMath::Max(Dist, 1.f) * Focal / H0;
			if (Dist > 3000.f || Scale < 0.3f) { return; }
			const FVector P = Project(Wp);
			if (P.Z <= 0.f) { return; }
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(LabelSight), false, Skip); // budova svým zdem nápis zakryje
			Q.AddIgnoredActor(PC->GetPawn());
			if (GetWorld()->LineTraceSingleByChannel(Hit, Cam, Wp, ECC_Visibility, Q) && Hit.Distance < Dist - 25.f) { return; }
			if ((P.X < (LeftX + LeftW + 16.f) * S && P.Y < (LeftY + 10.f) * S) || P.Y > (720.f - 150.f) * S) { return; }   // nápis ve světě nesmí lézt přes panely hledí
			const float Sc = Size >= 30.f && Dist < 2600.f ? FMath::Clamp(Scale, 0.85f, 1.8f) : FMath::Min(Scale, 1.8f);   // velké cedule čitelné i zdálky, zblízka nepřerostou obrazovku
			float TW = 0.f, TH = 0.f;
			GetTextSize(Str, TW, TH, Font, Sc);
			if (Size >= 15.f) // cedule: tmavá deska s barevnou linkou, ať nápis nesplývá se scénou (testeři ho přehlíželi)
			{
				const float Pd = 6.f * Sc;
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), P.X - TW * 0.5f - Pd * 2.f, P.Y - TH * 0.5f - Pd * 0.5f, TW + Pd * 4.f, TH + Pd);
				DrawRect(FLinearColor(C.R, C.G, C.B, 0.8f), P.X - TW * 0.5f - Pd * 2.f, P.Y + TH * 0.5f + Pd * 0.5f - FMath::Max(1.f, Sc), TW + Pd * 4.f, FMath::Max(1.f, Sc));
			}
			DrawText(Str, FLinearColor(0.f, 0.f, 0.f, 0.85f), P.X - TW * 0.5f + 2.f, P.Y - TH * 0.5f + 2.f, Font, Sc);
			DrawText(Str, C, P.X - TW * 0.5f, P.Y - TH * 0.5f, Font, Sc);
		};
		for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld()))
		{
			for (const ALunarStation::FLabel& L : St->Labels) { Label(St->GetActorTransform().TransformPosition(L.Local), L.S, L.C, L.Size, St->Kind == 3 ? nullptr : St); }
		}
		for (const ALunarNest* Ne : TActorRange<ALunarNest>(GetWorld())) // stavby hnízda nablízku: jméno a životy
		{
			if (Ne->bCleared || FVector::Dist(Ne->Center(), Cam) > 6000.0) { continue; }
			for (int32 I = 0; I < Ne->PartNum(); ++I)
			{
				if (!Ne->PartTargetable(I)) { continue; }
				const bool bCore = Ne->PartKind(I) == ENestPart::Hive || Ne->PartKind(I) == ENestPart::Throne;
				if (!bCore && FVector::Dist(Ne->PartPos(I), Cam) > 1800.0) { continue; }
				const FVector Lp = Ne->PartPos(I) + (Ne->PartPos(I) - Ne->Center()).GetSafeNormal() * 0.0 + Ne->Dir * (bCore ? 380.0 : 170.0);
				Label(Lp, Ne->PartLabel(I), FLinearColor(0.78f, 0.55f, 1.f), bCore ? 15.f : 11.f, Ne);
			}
		}
		for (const ALunarTower* Tw : TActorRange<ALunarTower>(GetWorld())) // věže: munice, stav, vylepšení
		{
			if (Tw->IsGhost()) { continue; }
			const FVector Tu = Tw->GetActorUpVector();
			const bool bNear = PC->GetPawn() && FVector::Dist(PC->GetPawn()->GetActorLocation(), Tw->GetActorLocation()) < 520.f;
			Label(Tw->GetActorLocation() + Tu * (Tw->Kind == ETowerKind::Light ? 330.0 : 260.0), Tw->Label(), Tw->IsDisabled() ? FLinearColor(1.f, 0.3f, 0.25f) : FLinearColor(0.75f, 0.85f, 1.f), 13.f, Tw);
			if (bNear && Tw->Level < LunarTowers::MaxLevel) { Label(Tw->GetActorLocation() + Tu * (Tw->Kind == ETowerKind::Light ? 300.0 : 230.0), FString::Printf(TEXT("[U] vylepšit za %d chitinu (máš %d)"), LunarTowers::UpgradeCost(Tw->Level), Eco->Chitin), FLinearColor(0.75f, 0.55f, 1.f), 11.f, Tw); }
		}
		for (const ALunarBelts* Bl : TActorRange<ALunarBelts>(GetWorld())) // kontejnery: kolik prachu je uvnitř
		{
			TArray<TPair<FVector, FString>> Ls;
			Bl->ContainerLabels(Ls);
			for (const TPair<FVector, FString>& L : Ls) { Label(L.Key, L.Value, FLinearColor(1.f, 0.6f, 0.2f), 14.f, Bl); }
		}
	}

	// Konec hry: celý Měsíc je uklizený (poslední zóna). Enter = hrát dál.
	if (Eco->bShowEnd)
	{
		const float EW = 620.f, EX = MidX - EW * 0.5f, EY = 170.f;
		Rect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0, 0, W, Canvas->SizeY / S);
		Shadow(EX, EY, EW, 330);
		Box(Panel, EX, EY, EW, 330, 18.f);
		Rect(Green, EX + 20, EY, EW - 40, 5);
		Icon(TEXT("zone"), EX + EW - 130, EY + 26, 96);
		Text(TEXT("M\u011aS\u00cdC JE UKLIZEN\u00dd!"), EX + 40, EY + 34, Green, 1.6f);
		int32 Zones = 0;
		for (const ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld())) { Zones = Pl->GetLiveSectors(); break; }
		Text(FString::Printf(TEXT("Uklidil jsi v\u0161ech %d z\u00f3n. Lunar Dust Co. d\u011bkuje."), Zones), EX + 40, EY + 120, Light, 0.7f);
		Text(FString::Printf(TEXT("Kredity: %.0f kr"), Eco->GetCredits()), EX + 40, EY + 160, Gold, 0.8f);
		Text(FString::Printf(TEXT("Prodan\u00fd prach: %.0f kg"), Eco->GetDeliveredDust()), EX + 40, EY + 200, Light, 0.65f);
		Text(TEXT("Na z\u00e1kladn\u011b se odkryl zlat\u00fd knofl\u00edk BATSIGNAL.   [Enter] d\u00e1l"), EX + 40, EY + 270, Gold, 0.6f);
		if (PC->WasInputKeyJustPressed(EKeys::Enter)) { Eco->bShowEnd = false; }
	}

	for (ADustDepot* D : TActorRange<ADustDepot>(GetWorld()))
	{
		const FVector P = Project(D->GetActorLocation() + FVector(0, 0, 160));
		if (P.Z > 0.f && !Eco->bPlanetTools) { DrawText(FString::Printf(TEXT("Dep\u00f3 [F] prodat prach - dod\u00e1no %d"), D->Delivered), Light, P.X, P.Y, Font, 0.7f * S); }
	}

	for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld()))
	{
		const FVector P = Project(DT->GetActorLocation() + FVector(0, 0, 190));
		if (P.Z > 0.f && PC->GetPawn() && FVector::Dist(DT->GetActorLocation(), PC->GetPawn()->GetActorLocation()) < 2000.f)
		{
			DrawText(FString::Printf(TEXT("Termin\u00e1l: dron\u016f %d [E +1 / R -1], prod\u00e1no %.0f [F], [G] p\u00e1s"), DT->AssignedDrones, DT->Sold), Light, P.X - 120.f * S, P.Y, Font, 0.6f * S);
		}
	}

	// Prompts: [E] at quest givers, [Q] at the drill patch (only once the drill is bought).
	if (const APawn* Pawn = PC->GetPawn())
	{
		for (AQuestGiver* G : TActorRange<AQuestGiver>(GetWorld()))
		{
			const FVector P = Project(G->GetActorLocation() + FVector(0, 0, 150));
			if (P.Z > 0.f && FVector::Dist(G->GetActorLocation(), Pawn->GetActorLocation()) < 350.f) { DrawText(TEXT("[E] mluvit"), Orange, P.X - 40.f * S, P.Y, Font, 0.7f * S); }
		}
	}

	// Stanice na základně: nákup nástrojů (1), vylepšení (2), stavění (3), garáž (4). Okno se stínem, hlavička s ikonou a kredity,
	// vlevo dlaždice nebo řádky s ikonami, vpravo detail vybrané položky s velkou ikonou, parametry a tlačítkem.
	if (Eco->StationMenu != 0 && Eco->StationMenu != 8)   // 8 = režim tvůrce (kreslí ALunarGod)
	{
		const float SW = Canvas->SizeX / S, SX = FMath::Max(16.f, (SW - 928.f) * 0.5f);
		const bool bBuyMenu = Eco->StationMenu == 1, bBuildMenu = Eco->StationMenu == 3, bGarage = Eco->StationMenu == 4, bSuitMenu = Eco->StationMenu == 6, bPowerMenu = Eco->StationMenu == 7;
		const FLinearColor Coin(0.96f, 0.75f, 0.29f);
		auto StHit = [&](float X, float Y, float Wd, float H) { return bClick && MX >= X * S && MX <= (X + Wd) * S && MY >= Y * S && MY <= (Y + H) * S; };
		auto Wrap = [&](const FString& T, float X, float Y, int32 Cols) -> float
		{
			TArray<FString> Ws; T.ParseIntoArray(Ws, TEXT(" "));
			FString Ln; float Yy = Y;
			for (const FString& Wd : Ws) { if (Ln.Len() + Wd.Len() > Cols) { Text(Ln, X, Yy, Dim, 0.5f); Yy += 21.f; Ln.Reset(); } Ln += Wd + TEXT(" "); }
			Text(Ln, X, Yy, Dim, 0.5f);
			return Yy + 21.f;
		};
		// cenovka: tmavý štítek s mincí a částkou (šedá, když na to nemáš)
		auto Price = [&](float X, float Y, float Wd, double Kr, bool bAfford)
		{
			Box(Chip, X, Y, Wd, 32, 8.f);
			Icon(TEXT("coin"), X + 6, Y + 4, 24);
			Text(FString::Printf(TEXT("%.0f kr"), Kr), X + 38, Y + 6, bAfford ? Coin : Dim, 0.6f);
		};
		// zelený štítek (vlastníš, slot) s fajfkou
		auto Badge = [&](float X, float Y, float Wd, const FString& L)
		{
			Box(FLinearColor(0.02f, 0.11f, 0.05f), X, Y, Wd, 32, 8.f);
			Icon(TEXT("check"), X + 6, Y + 5, 22);
			Text(L, X + 36, Y + 6, Green, 0.6f);
		};
		// dlaždice s ikonou (nákup nástrojů, stavění)
		const int32 TileCols = bBuildMenu || bBuyMenu ? 4 : 3;  // Stavět 8 dlaždic, Nástroje 7 (4 x 2)
		const float TileW = bBuildMenu || bBuyMenu ? 148.f : 196.f;
		auto Tile = [&](int32 I, const TCHAR* Ico, const FString& Name) -> bool
		{
			const float TX = SX + 24 + (I % TileCols) * (TileW + 12.f), TY = 112 + (I / TileCols) * 196;
			const bool bHit = StHit(TX, TY, TileW, 184);
			if (bHit) { StSel = I; }
			Box(StSel == I ? FLinearColor(0.35f, 0.2f, 0.04f, 0.5f) : Row, TX, TY, TileW, 184, 14.f);
			Frame(StSel == I ? Orange : Border, TX, TY, TileW, 184, 14.f);
			Box(Chip, TX + TileW * 0.5f - 48, TY + 12, 96, 90, 12.f);
			Icon(Ico, TX + TileW * 0.5f - 42, TY + 15, 84);
			const float NS = TextW(Name, 0.66f) > TileW - 12.f ? 0.56f : 0.66f;
			Text(Name, TX + TileW * 0.5f - TextW(Name, NS) * 0.5f, TY + 106, Light, NS);
			return bHit;
		};
		// řádek seznamu s ikonou (vylepšení, garáž)
		auto ListRow = [&](int32 I, float RY, float RH, const TCHAR* Ico, const FString& Name, bool bActive)
		{
			if (StHit(SX + 24, RY, 620, RH)) { StSel = I; }
			Box(StSel == I ? FLinearColor(0.35f, 0.2f, 0.04f, 0.5f) : Row, SX + 24, RY, 620, RH, 12.f);
			Frame(StSel == I ? Orange : Border, SX + 24, RY, 620, RH, 12.f);
			Box(Chip, SX + 32, RY + 6, RH - 12, RH - 12, 9.f);
			Icon(Ico, SX + 34, RY + 8, RH - 16, bActive ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.35f));
			Text(Name, SX + 32 + RH, RY + RH * 0.5f - 12, bActive ? Light : Dim, 0.72f);
		};
		// úroveň jako řada zaoblených dílků
		auto Pips = [&](float X, float Y, int32 Lv, int32 Max)
		{
			UTexture2D* Sg = UiTex(TEXT("bar_seg")); UTexture2D* GlT = UiTex(TEXT("bar_glass"));
			for (int32 K = 0; K < Max; ++K)
			{
				if (GlT) { DrawTexture(GlT, (X + K * 26) * S, (Y + 3) * S, 22 * S, 14 * S, 0.f, 0.f, 1.f, 1.f, FLinearColor::White); }
				if (Lv > K) { if (Sg) { DrawTexture(Sg, (X + K * 26) * S, (Y + 3) * S, 22 * S, 14 * S, 0.1f * K, 0.f, 0.12f, 1.f, Green); } else { Box(Green, X + K * 26, Y, 20, 20, 5.f); } }
			}
		};
		const float DX = SX + 664;
		// detail vpravo: velká ikona, název, popis; vrací Y pod popisem
		auto Detail = [&](const TCHAR* Ico, const FString& Name, const FString& Desc) -> float
		{
			Box(Row, DX, 112, 240, 516, 14.f);
			Frame(Border, DX, 112, 240, 516, 14.f);
			Box(Chip, DX + 64, 124, 112, 104, 14.f);
			Icon(Ico, DX + 70, 126, 100);
			Text(Name, DX + 120 - TextW(Name, 0.78f) * 0.5f, 236, Light, 0.78f);
			Rect(Orange, DX + 90, 266, 60, 3);
			return Wrap(Desc, DX + 16, 278, 24);
		};
		// řádek parametru: popisek vlevo, hodnota vpravo
		auto Stat = [&](float Y, const FString& L, const FString& V, const FLinearColor& C)
		{
			Rect(FLinearColor(1.f, 1.f, 1.f, 0.05f), DX + 12, Y - 3, 216, 26);
			float Vs = 0.6f; while (Vs > 0.38f && TextW(L, 0.55f) + TextW(V, Vs) > 196.f) { Vs -= 0.03f; }   // dlouhé hodnoty se zmenší, ať nepřetečou
			Text(L, DX + 18, Y, Dim, 0.55f);
			Text(V, DX + 222 - TextW(V, Vs), Y, C, Vs);
		};

		Shadow(SX, 32, 928, 656);
		Box(Panel, SX, 32, 928, 656, 18.f);
		Rect(Header, SX + 7, 39, 914, 60);                 // hlavička uvnitř rámu (rám zůstane vidět)
		Rect(Orange, SX + 7, 99, 914, 2);
		Icon(bSuitMenu ? TEXT("suit") : bPowerMenu ? TEXT("power") : bGarage ? TEXT("garage") : bBuildMenu ? TEXT("build") : bBuyMenu ? TEXT("tools") : TEXT("up_tool"), SX + 18, 40, 52);
		Text(FString(TEXT("> ")) + (bSuitMenu ? TEXT("SKAFANDR") : bPowerMenu ? TEXT("ENERGIE") : bGarage ? TEXT("GARÁŽ") : bBuildMenu ? TEXT("STAVĚT") : bBuyMenu ? TEXT("NÁSTROJE") : TEXT("VYLEPŠENÍ NÁSTROJŮ")) + (FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.f) < 0.5f ? TEXT("_") : TEXT(" ")), SX + 82, 42, Orange, 0.95f);
		Text(bSuitMenu ? TEXT("vylepšení skafandru (figurína ve skříni ukazuje, co máš)") : bPowerMenu ? TEXT("elektřina, kyslík, rafinérie a reaktor základny") : bGarage ? TEXT("vozidla a jejich vylepšení") : bBuildMenu ? TEXT("pásy, stroje a automatizace") : bBuyMenu ? TEXT("nákup a výběr nástrojů do slotů 1 a 2") : TEXT("větší kontejnery nástrojů"), SX + 84, 72, Dim, 0.5f);
		{
			const FString Cs = FString::Printf(TEXT("%.0f kr"), Eco->GetCredits());
			Box(Chip, SX + 520, 46, 220, 42, 10.f);
			Icon(TEXT("coin"), SX + 526, 50, 34);
			Text(Cs, SX + 568, 54, Coin, 0.85f);
		}
		if (Button(SX + 756, 46, 152, 42, TEXT("ZAVŘÍT"), true, FLinearColor(0.55f, 0.58f, 0.64f)) || PC->WasInputKeyJustPressed(EKeys::BackSpace))
		{
			LunarStationUi::Close(Eco, PC);
			return;
		}
		const int32 Cols = bBuildMenu || bBuyMenu ? 4 : 1;
		if (PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::D)) { StSel += 1; }
		if (PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::A)) { StSel -= 1; }
		if (PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::S)) { StSel += Cols; }
		if (PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::W)) { StSel -= Cols; }
		StSel = FMath::Clamp(StSel, 0, bSuitMenu ? LunarSuit::Count - 1 : bPowerMenu ? 6 : bBuildMenu ? 7 : bGarage ? LunarVehicles::Count + LunarVehicles::Ups - 1 : bBuyMenu ? LunarTools::Count - 1 : LunarTools::Count + 1); // v menu vylepšení: poslední řádky celková kapacita a dosah robotů
		const bool bEnter = PC->WasInputKeyJustPressed(EKeys::Enter);
		auto Footer = [&](const TCHAR* Hint) { Text(Hint, SX + 24, 646, Dim, 0.5f); };
		static const TCHAR* const ToolIco[LunarTools::Count] = { TEXT("tool_0"), TEXT("tool_1"), TEXT("tool_2"), TEXT("tool_3"), TEXT("tool_4"), TEXT("tool_5"), TEXT("tool_6") };

		if (bBuildMenu) // pás, lis, kontejner, robot; kliknutí na dlaždici rovnou staví
		{
			const double Prices[8] = { BeltPrice, PressPrice, ContainerPrice, LunarRobot::PriceFor(ALunarRobots::Owned(GetWorld(), Eco->RobotStock)), LunarTowers::Price[0], LunarTowers::Price[1], LunarTowers::Price[2], LunarTowers::Price[3] };
			static const TCHAR* const Names[8] = { TEXT("Pás"), TEXT("Lis na cihly"), TEXT("Kontejner"), TEXT("Robot"), TEXT("Prachomet"), TEXT("Těžká věž"), TEXT("Reflektor"), TEXT("Sklad munice") };
			static const TCHAR* const Icos[8] = { TEXT("build_belt"), TEXT("build_press"), TEXT("build_container"), TEXT("build_robot"), TEXT("build_agile"), TEXT("build_heavy"), TEXT("build_light"), TEXT("build_depot") };
			bool bBuild = false;
			for (int32 I = 0; I < 8; ++I)
			{
				bBuild |= Tile(I, Icos[I], Names[I]);
				const float TX = SX + 24 + (I % TileCols) * (TileW + 12.f), TY = 112 + (I / TileCols) * 196;
				Price(TX + 10, TY + 140, TileW - 20, Prices[I], Eco->GetCredits() >= Prices[I]);
			}
			static const TCHAR* const Descs[8] = {
				TEXT("Doprava tankerů do stanice. Kliknutím položíš jeden kus, táhnutím celý průběh se zatáčkami. Boční pás se zasune do hlavního."),
				TEXT("Vložíš ho do pásu: tanker v něm stráví pár vteřin a vyjede jako cihla. Stanice cihlu vykoupí za dvojnásobek."),
				TEXT("Sběrné místo daleko od základny. Vysyp do něj prach (E), vozidlo i roboti taky. Když z něj vede pás, posílá tankery po 5 kg do základny."),
				TEXT("Uklízí sám kolem jednoho kontejneru (spirála do 30 m) a plný se vrací vysypat. Po výběru zamiř na kontejner a klikni."),
				TEXT("Rychlá věž, střílí dávky prachu (0,15 kg na ránu). Munice: E vysype prach z vysavače, pás s tankery, nebo sklad munice do 15 m."),
				TEXT("Pomalý minomet na cihly z lisu, zasáhne víc pavouků najednou. Munice: pás s cihlami nebo sklad munice do 15 m."),
				TEXT("V noci svítí kuželem na pavouky: zpomalí je a pavouci se světlu vyhýbají (mění cestu). Nestřílí, munici nepotřebuje."),
				TEXT("Zásoba prachu a cihel pro věže do 15 m. Plní se vysypáním (E) nebo pásem. Pozor: prach láká pavouky."),
			};
			float Y = FMath::Max(Detail(Icos[StSel], Names[StSel], Descs[StSel]) + 8.f, 420.f);
			Stat(Y, TEXT("Cena"), StSel == 0 ? FString::Printf(TEXT("%.0f kr / kus"), Prices[StSel]) : FString::Printf(TEXT("%.0f kr"), Prices[StSel]), Coin); Y += 30.f;
			if (StSel == 0) { Stat(Y, TEXT("Délka"), TEXT("1 m"), Light); }
			else if (StSel == 1) { Stat(Y, TEXT("Tempo"), FString::Printf(TEXT("%.0f s / tanker"), PressTimeS), Light); Y += 30.f; Stat(Y, TEXT("Výkup"), FString::Printf(TEXT("x%.0f"), BrickMult), Green); }
			else if (StSel == 2) { Stat(Y, TEXT("Objem"), FString::Printf(TEXT("%.0f kg"), ContainerCap), Light); }
			else if (StSel >= 4)
			{
				const int32 K = StSel - 4;
				int32 Have = 0;
				for (const ALunarTower* Tw : TActorRange<ALunarTower>(GetWorld())) { Have += !Tw->IsGhost() && static_cast<int32>(Tw->Kind) == K ? 1 : 0; }
				Stat(Y, K == 3 ? TEXT("Zásobuje") : TEXT("Dosah"), FString::Printf(TEXT("%.0f m"), LunarTowers::Range[K] / 100.f), Light); Y += 30.f;
				Stat(Y, TEXT("Odolnost"), FString::Printf(TEXT("%.0f"), LunarTowers::MaxHP[K]), Light); Y += 30.f;
				if (K == 0) { Stat(Y, TEXT("Zásobník"), FString::Printf(TEXT("%.0f kg prachu"), LunarTowers::AgileMag), Light); Y += 30.f; }
				if (K == 1) { Stat(Y, TEXT("Zásobník"), FString::Printf(TEXT("%.0f cihel"), LunarTowers::HeavyMag), Light); Y += 30.f; }
				if (K == 3) { Stat(Y, TEXT("Objem"), FString::Printf(TEXT("%.0f kg / %.0f cihel"), LunarTowers::DepotDust, LunarTowers::DepotBricks), Light); Y += 30.f; }
				Stat(Y, TEXT("Máš"), FString::Printf(TEXT("%d"), Have), Light);
			}
			else
			{
				int32 NRob = 0;
				for (const ALunarRobots* Rb : TActorRange<ALunarRobots>(GetWorld())) { NRob = Rb->Count(); break; }
				Stat(Y, TEXT("Zásobník"), FString::Printf(TEXT("%.0f kg"), LunarRobot::Cap), Light); Y += 30.f;
				Stat(Y, TEXT("Máš"), FString::Printf(TEXT("%d"), NRob), Light);
			}
			if (Button(DX + 16, 572, 208, 44, TEXT("STAVĚT"), true, Orange) || bBuild || bEnter)
			{
				Eco->BuildItem = StSel + 1;
				LunarStationUi::Close(Eco, PC);
				return;
			}
			Footer(TEXT("Klik na dlaždici = stavět     Šipky = vybrat     Enter = stavět     Tab = zavřít"));
		}
		else if (bGarage) // dvě vozidla nahoře, pod nimi tři vylepšení (platí pro obě), detail vpravo
		{
			static const TCHAR* const UpIco[LunarVehicles::Ups] = { TEXT("up_hopper"), TEXT("up_motor"), TEXT("up_suction") };
			const bool bAnyVeh = Eco->bVehicleOwned || Eco->bVeh2Owned;
			for (int32 I = 0; I < LunarVehicles::Count + LunarVehicles::Ups; ++I)
			{
				if (I < LunarVehicles::Count)
				{
					const float RY = 112.f + I * 104.f, RH = 96.f;
					const FLunarVehicleDef& V = LunarVehicles::Defs[I];
					ListRow(I, RY, RH, V.Icon, V.Name, true);
					if (Eco->OwnsVehicle(I)) { Badge(SX + 420, RY + RH * 0.5f - 16, 210, Eco->VehType == I ? TEXT("parkuje venku") : TEXT("v garáži")); }
					else { Price(SX + 470, RY + RH * 0.5f - 16, 160, V.Price, Eco->GetCredits() >= V.Price); }
					continue;
				}
				const int32 U = I - LunarVehicles::Count, L = Eco->VehLevel[U];
				const float RY = 328.f + U * 80.f, RH = 72.f;
				ListRow(I, RY, RH, UpIco[U], LunarVehicles::UpName[U], bAnyVeh);
				Pips(SX + 330, RY + RH * 0.5f - 10, L, LunarVehicles::MaxLevel);
				if (!bAnyVeh) { Icon(TEXT("lock"), SX + 590, RY + RH * 0.5f - 16, 32); }
				else if (L >= LunarVehicles::MaxLevel) { Badge(SX + 490, RY + RH * 0.5f - 16, 140, TEXT("MAX")); }
				else { Price(SX + 490, RY + RH * 0.5f - 16, 140, LunarVehicles::UpCost(U, L), Eco->GetCredits() >= LunarVehicles::UpCost(U, L)); }
			}
			if (StSel < LunarVehicles::Count)
			{
				const int32 T = StSel;
				const FLunarVehicleDef& V = LunarVehicles::Defs[T];
				const bool bOwn = Eco->OwnsVehicle(T), bOut = bOwn && Eco->VehType == T;
				const bool bCan = bOwn ? (!bOut && !Eco->bDriving) : Eco->GetCredits() >= V.Price;
				float Y = FMath::Max(Detail(V.Icon, V.Name, V.Desc) + 8.f, 430.f);
				Stat(Y, TEXT("Zásobník"), FString::Printf(TEXT("%.0f kg"), LunarVehicles::Capacity(T, Eco->VehLevel[0])), Light); Y += 30.f;
				Stat(Y, TEXT("Rychlost"), FString::Printf(TEXT("%.0f km/h"), LunarVehicles::Speed(T, Eco->VehLevel[1]) * 0.036f), Light); Y += 30.f;
				Stat(Y, TEXT("Sání"), FString::Printf(TEXT("%.0f cm"), LunarVehicles::Width(T, Eco->VehLevel[2])), Light);
				const FString Label = bOut ? FString(TEXT("VENKU")) : bOwn ? FString(TEXT("VYJET S NÍM")) : FString::Printf(TEXT("KOUPIT  %d kr"), V.Price);
				if (Button(DX + 16, 572, 208, 44, Label, bCan, Orange) || (bCan && bEnter))
				{
					if (!bOwn && Eco->BuyVehicle(T)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Koupeno: %s. Čeká před garáží, nasedneš klávesou E."), V.Name)), 5.f); }
					else if (bOwn && Eco->SwitchVehicle(T)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s vyjel před garáž, to druhé vozidlo zajelo dovnitř."), V.Name)), 4.f); }
				}
			}
			else
			{
				const int32 U = StSel - LunarVehicles::Count, L = Eco->VehLevel[U], T = Eco->VehType;
				const bool bMax = L >= LunarVehicles::MaxLevel, bCan = bAnyVeh && !bMax && Eco->GetCredits() >= LunarVehicles::UpCost(U, L);
				auto Val = [U, T](int32 Lv) { return U == 0 ? FString::Printf(TEXT("%.0f kg"), LunarVehicles::Capacity(T, Lv)) : U == 1 ? FString::Printf(TEXT("%.0f km/h"), LunarVehicles::Speed(T, Lv) * 0.036f) : FString::Printf(TEXT("%.0f cm"), LunarVehicles::Width(T, Lv)); };
				float Y = FMath::Max(Detail(UpIco[U], LunarVehicles::UpName[U], LunarVehicles::UpDesc[U]) + 8.f, 400.f);
				Stat(Y, TEXT("Úroveň"), FString::Printf(TEXT("%d / %d"), L, LunarVehicles::MaxLevel), Light); Y += 30.f;
				Stat(Y, TEXT("Teď"), Val(L), Light); Y += 30.f;
				Stat(Y, TEXT("Další"), bMax ? FString(TEXT("-")) : Val(L + 1), Green); Y += 30.f;
				Stat(Y, TEXT("Cena"), bMax ? FString(TEXT("-")) : FString::Printf(TEXT("%d kr"), LunarVehicles::UpCost(U, L)), Coin);
				if (!bAnyVeh) { Text(TEXT("Nejdřív kup vozidlo."), DX + 18, 546, Red, 0.5f); }
				if (Button(DX + 16, 572, 208, 44, TEXT("NAINSTALOVAT"), bCan, Orange) || (bCan && bEnter))
				{
					if (Eco->UpgradeVehicle(U)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: úroveň %d"), LunarVehicles::UpName[U], Eco->VehLevel[U])), 3.f); }
				}
			}
			Footer(TEXT("Klik = vybrat     Enter = koupit / vyjet     Backspace = zavřít"));
		}
		else if (bBuyMenu) // nástěnka: 3 x 2 dlaždice; vlastněné nástroje se dávají do slotu 1 nebo 2
		{
			for (int32 I = 0; I < LunarTools::Count; ++I)
			{
				const FLunarToolDef& D = LunarTools::Defs[I];
				Tile(I, ToolIco[I], D.Name);
				const float TX = SX + 24 + (I % TileCols) * (TileW + 12.f), TY = 112 + (I / TileCols) * 196, CW = TileW - 24.f;
				if (Eco->Slots[0] == I || Eco->Slots[1] == I) { Badge(TX + 12, TY + 140, CW, FString::Printf(TEXT("SLOT %d"), Eco->Slots[0] == I ? 1 : 2)); }
				else if (Eco->ToolOwned[I]) { Box(Chip, TX + 12, TY + 140, CW, 32, 8.f); Text(TEXT("ve stanici"), TX + 22, TY + 146, Dim, 0.6f); }
				else { Price(TX + 12, TY + 140, CW, D.Price, Eco->GetCredits() >= D.Price); }
			}
			const FLunarToolDef& D = LunarTools::Defs[StSel];
			float Y = FMath::Max(Detail(ToolIco[StSel], D.Name, D.Desc) + 8.f, 380.f);
			Stat(Y, TEXT("Šířka"), FString::Printf(TEXT("%.0f cm"), D.Width), Light); Y += 30.f;
			Stat(Y, TEXT("Dosah"), FString::Printf(TEXT("%.1f m"), D.Reach / 100.f), Light); Y += 30.f;
			Stat(Y, TEXT("Kontejner"), FString::Printf(TEXT("%.0f kg"), Eco->ToolCapacity(StSel)), Light);
			const bool bOwn = Eco->ToolOwned[StSel], bCan = !bOwn && Eco->GetCredits() >= D.Price;
			if (bOwn) // u sebe jsou jen dva nástroje
			{
				for (int32 K = 0; K < 2; ++K)
				{
					const bool bIn = Eco->Slots[K] == StSel;
					if (Button(DX + 16, 518 + K * 54, 208, 44, bIn ? FString::Printf(TEXT("JE VE SLOTU %d"), K + 1) : FString::Printf(TEXT("DO SLOTU %d"), K + 1), !bIn, Orange))
					{
						Eco->AssignSlot(K, StSel);
						Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s je ve slotu %d (klávesa %d)."), D.Name, K + 1, K + 1)), 3.f);
					}
				}
			}
			else if (Button(DX + 16, 572, 208, 44, FString::Printf(TEXT("KOUPIT  %d kr"), D.Price), bCan, Orange) || (bCan && bEnter))
			{
				if (Eco->BuyTool(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Koupeno: %s (je ve slotu 2, klávesa 2)"), D.Name)), 4.f); }
			}
			Footer(TEXT("U sebe máš jen dva nástroje (sloty 1 a 2), ostatní zůstávají tady.     Enter = koupit     Backspace = zavřít"));
		}
		else if (bSuitMenu) // SKAFANDR: šest vylepšení po třech úrovních
		{
			ALunarSuit* Su = ALunarSuit::Get(GetWorld());
			auto Effect = [](int32 Up, int32 L) -> FString
			{
				switch (Up)
				{
				case 0: return FString::Printf(TEXT("venku %.0f min"), 6.f * (1.f + 0.5f * L));
				case 1: return FString::Printf(TEXT("svítilna %.0f s"), 90.f * (1.f + 0.6f * L));
				case 2: return FString::Printf(TEXT("chůze +%d %%"), 8 * L);
				case 3: return FString::Printf(TEXT("prach na hledí -%d %%"), 30 * L);
				case 4: return FString::Printf(TEXT("slyší tě -%d %%"), 15 * L);
				default: return FString::Printf(TEXT("rány -%d %%"), 12 * L);
				}
			};
			for (int32 I = 0; I < LunarSuit::Count; ++I)
			{
				const float RY = 112 + I * 84.f;
				const int32 L = LunarSuit::Level(GetWorld(), I);
				ListRow(I, RY, 76, LunarSuit::Ups[I].Icon, LunarSuit::Ups[I].Name, true);
				Pips(SX + 330, RY + 18, L, LunarSuit::MaxLevel);
				Text(Effect(I, L), SX + 330, RY + 44, Dim, 0.45f);
				if (L >= LunarSuit::MaxLevel) { Badge(SX + 490, RY + 22, 140, TEXT("MAX")); }
				else { Price(SX + 490, RY + 22, 140, LunarSuit::Ups[I].Cost[L], Eco->GetCredits() >= LunarSuit::Ups[I].Cost[L]); }
			}
			const FLunarSuitUp& U = LunarSuit::Ups[StSel];
			const int32 L = LunarSuit::Level(GetWorld(), StSel);
			const bool bMax = L >= LunarSuit::MaxLevel, bCan = !bMax && Eco->GetCredits() >= U.Cost[FMath::Min(L, 2)];
			float Y = FMath::Max(Detail(U.Icon, U.Name, U.Desc) + 8.f, 400.f);
			Stat(Y, TEXT("Úroveň"), FString::Printf(TEXT("%d / %d"), L, LunarSuit::MaxLevel), Light); Y += 30.f;
			Stat(Y, TEXT("Teď"), Effect(StSel, L), Light); Y += 30.f;
			Stat(Y, TEXT("Další"), bMax ? FString(TEXT("-")) : Effect(StSel, L + 1), Green);
			if (Button(DX + 16, 572, 208, 44, bMax ? FString(TEXT("MAX")) : FString::Printf(TEXT("VYLEPŠIT  %d kr"), U.Cost[L]), bCan, Orange) || (bCan && bEnter))
			{
				if (Su && Su->Buy(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: úroveň %d. Podívej se na figurínu ve skříni."), U.Name, L + 1)), 3.f); }
			}
			Footer(TEXT("Klik = vybrat     Enter = vylepšit     Backspace = zavřít"));
		}
		else if (bPowerMenu) // ENERGIE: baterie, nádrže, rafinérie, reaktor, panely, rozdělovač, svítící prach
		{
			ALunarPower* Pw = ALunarPower::Get(GetWorld());
			const ADayNightDirector* PDN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
			const int32 LBat = Eco->GetLevel(TEXT("pw_bat")), LTank = Eco->GetLevel(TEXT("pw_tank")), LRef = Eco->GetLevel(TEXT("pw_ref")), LRea = Eco->GetLevel(TEXT("pw_reactor")), LSol = Eco->GetLevel(TEXT("pw_solar"));
			const int32 Split = FMath::Clamp(Eco->GetLevel(TEXT("pw_split")), 0, 4);
			const bool bSolarOk = PDN && PDN->GetDay() >= LunarPower::SolarDay;
			struct FPwRow { const TCHAR* Ico; const TCHAR* Name; FString Info; int32 Lv; int32 Max; int32 Cost; const TCHAR* Desc; };
			const FPwRow Rows[7] = {
				{ TEXT("pw_bat"), TEXT("Baterie"), FString::Printf(TEXT("%.1f / %.0f kWh"), Eco->Energy, LunarPower::EnergyCap(Eco)), LBat, 3, LBat < 3 ? LunarPower::BatCost[LBat] : 0, TEXT("Zásoba elektřiny základny. Na nule přejde základna na nouzové napájení: rudá světla, stroje a rafinérie stojí, svítilna se nenabíjí. Každé vylepšení zdvojnásobí kapacitu (další regál).") },
				{ TEXT("pw_o2"), TEXT("Kyslíkové nádrže"), FString::Printf(TEXT("%.1f / %.0f kg"), Eco->BaseO2, LunarPower::O2Cap(Eco)), LTank, 2, LTank < 2 ? LunarPower::TankCost[LTank] : 0, TEXT("Zásoba kyslíku, ze které se plní láhev skafandru (asi 1 kg na plnou láhev). Otevřený vchod ji vyfukuje. Vylepšení přidá další trojici lahví.") },
				{ TEXT("pw_ref"), TEXT("Rafinérie"), FString::Printf(TEXT("%.2f kg/s, čeká %.1f kg"), LunarPower::RefRate[FMath::Clamp(LRef, 0, 2)], Eco->RefineKg + Eco->RefineIronKg), LRef, 2, LRef < 2 ? LunarPower::RefCost[LRef] : 0, TEXT("Taví prach a elektrolýzou z něj dělá kyslík: regolit 10 %, železný prach 25 % hmotnosti. Bere 2 kW na 0,1 kg/s. Prach do ní nasypeš u násypky [E] nebo přes rozdělovač přijímače.") },
				{ TEXT("pw_reactor"), TEXT("Reaktor"), LRea > 0 ? FString::Printf(TEXT("palivo %.2f kg"), Eco->ReactorKg) : FString(TEXT("nepostaven")), LRea, 1, LunarPower::ReactorCost, TEXT("Spaluje svítící prach: 1 kg = 4 kWh při 12 kW. V nádrži prach do rána vyhasne, v reaktoru ne. Kdo ho v noci donese domů, má zásobu proudu.") },
				{ TEXT("pw_solar"), TEXT("Solární panely"), FString::Printf(TEXT("%d / %d, %.1f kW"), LSol, LunarPower::SolarMax, Pw ? Pw->GenSolar : 0.0), LSol, LunarPower::SolarMax, LunarPower::SolarCost, TEXT("Panel na střechu: 0,5 kW, ale jen ve dne (v noci a při zatmění nic). Firma je dodává od 4. dne.") },
				{ TEXT("pw_split"), TEXT("Rozdělovač"), FString::Printf(TEXT("%d %% prachu do rafinérie"), LunarPower::SplitPct[Split]), Split, 4, 0, TEXT("Kolik z prachu, který vysypeš do přijímače, nepůjde k prodeji, ale rovnou do rafinérie na kyslík. Prodat, nebo dýchat?") },
				{ TEXT("power"), TEXT("Svítící prach"), Eco->GetLevel(TEXT("pw_noglow")) > 0 ? FString(TEXT("k prodeji (+30 kr/kg)")) : FString(TEXT("do reaktoru")), 0, 0, 0, TEXT("Svítící prach z přijímače: spálit v reaktoru (proud), nebo prodat s příplatkem. Bez reaktoru se vždy prodává.") } };
			for (int32 I = 0; I < 7; ++I)
			{
				const FPwRow& R = Rows[I];
				const float RY = 112 + I * 70.f;
				ListRow(I, RY, 64, R.Ico, R.Name, I != 4 || bSolarOk);
				Text(R.Info, SX + 330, RY + 36, Dim, 0.45f);
				if (I <= 2) { Pips(SX + 330, RY + 10, R.Lv, R.Max); }
				if (I >= 5) { continue; }
				if (R.Lv >= R.Max) { Badge(SX + 490, RY + 16, 140, I == 3 ? TEXT("POSTAVEN") : TEXT("MAX")); }
				else if (I == 4 && !bSolarOk) { Icon(TEXT("lock"), SX + 590, RY + 16, 32); }
				else { Price(SX + 490, RY + 16, 140, R.Cost, Eco->GetCredits() >= R.Cost); }
			}
			const FPwRow& R = Rows[StSel];
			float Y = FMath::Max(Detail(R.Ico, R.Name, R.Desc) + 8.f, 392.f);
			if (Pw)
			{
				Stat(Y, TEXT("Výroba"), FString::Printf(TEXT("%.1f kW"), Pw->Gen), Green); Y += 26.f;
				Stat(Y, TEXT("Spotřeba"), FString::Printf(TEXT("%.1f kW"), Pw->Load), Light); Y += 26.f;
				Stat(Y, TEXT("Bilance"), FString::Printf(TEXT("%+.1f kW"), Pw->Gen - Pw->Load), Pw->Gen >= Pw->Load ? Green : Orange); Y += 26.f;
			}
			if (StSel <= 4)
			{
				const bool bMax = R.Lv >= R.Max, bLock = StSel == 4 && !bSolarOk, bCan = !bMax && !bLock && Eco->GetCredits() >= R.Cost;
				const FString B = bMax ? FString(StSel == 3 ? TEXT("POSTAVEN") : TEXT("MAX")) : bLock ? FString(TEXT("OD 4. DNE")) : FString::Printf(TEXT("%s  %d kr"), StSel == 3 || StSel == 4 ? TEXT("KOUPIT") : TEXT("VYLEPŠIT"), R.Cost);
				if (Button(DX + 16, 572, 208, 44, B, bCan, Orange) || (bCan && bEnter)) { if (Pw && Pw->Buy(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: hotovo."), R.Name)), 3.f); } }
				if (StSel == 2 && Button(DX + 16, 520, 208, 44, TEXT("VYSYPAT DO RAFINÉRIE"), Eco->GetInventory() > 0.01, FLinearColor(0.4f, 0.75f, 1.f)) && Pw) { Pw->PourHere(); }
			}
			else if (StSel == 5) { if (Button(DX + 16, 572, 208, 44, TEXT("ZMĚNIT PODÍL"), true, Orange) || bEnter) { Eco->SetLevel(TEXT("pw_split"), (Split + 1) % 5); } }
			else { if (Button(DX + 16, 572, 208, 44, TEXT("PŘEPNOUT"), true, Orange) || bEnter) { Eco->SetLevel(TEXT("pw_noglow"), Eco->GetLevel(TEXT("pw_noglow")) > 0 ? 0 : 1); } }
			Footer(TEXT("Klik = vybrat     Enter = koupit / přepnout     Backspace = zavřít"));
		}
		else // vylepšení: šest nástrojů a celková kapacita
		{
			for (int32 I = 0; I <= LunarTools::Count + 1; ++I)
			{
				const float RY = 112 + I * 58.f;   // 7 nástrojů + kapacita + roboti
				if (I == LunarTools::Count + 1)
				{
					const bool bMaxR = Eco->RobotReachLevel >= LunarRobot::ReachMax;
					ListRow(I, RY, 54, TEXT("build_robot"), TEXT("Dosah robotů"), true);
					Text(FString::Printf(TEXT("úroveň %d / %d"), Eco->RobotReachLevel, LunarRobot::ReachMax), SX + 330, RY + 19, Dim, 0.6f);
					if (bMaxR) { Badge(SX + 490, RY + 14, 140, TEXT("MAX")); } else { Price(SX + 490, RY + 14, 140, LunarRobot::ReachCost(Eco->RobotReachLevel), Eco->GetCredits() >= LunarRobot::ReachCost(Eco->RobotReachLevel)); }
					continue;
				}
				if (I == LunarTools::Count)
				{
					const bool bMaxC = Eco->CapLevel >= LunarTools::CapMax;
					ListRow(I, RY, 54, TEXT("up_capacity"), TEXT("Celková kapacita"), true);
					Text(FString::Printf(TEXT("úroveň %d / %d"), Eco->CapLevel, LunarTools::CapMax), SX + 330, RY + 22, Dim, 0.6f);
					if (bMaxC) { Badge(SX + 490, RY + 17, 140, TEXT("MAX")); } else { Price(SX + 490, RY + 17, 140, LunarTools::CapCost(Eco->CapLevel), Eco->GetCredits() >= LunarTools::CapCost(Eco->CapLevel)); }
					continue;
				}
				const bool bOwn = Eco->ToolOwned[I];
				ListRow(I, RY, 54, ToolIco[I], LunarTools::Defs[I].Name, bOwn);
				Pips(SX + 330, RY + 23, Eco->ToolLevel[I], LunarTools::MaxLevel);
				if (!bOwn) { Icon(TEXT("lock"), SX + 590, RY + 17, 32); }
				else if (Eco->ToolLevel[I] >= LunarTools::MaxLevel) { Badge(SX + 490, RY + 17, 140, TEXT("MAX")); }
				else { const int32 C = LunarTools::UpgradeCost(I, Eco->ToolLevel[I]); Price(SX + 490, RY + 17, 140, C, Eco->GetCredits() >= C); }
			}
			if (StSel == LunarTools::Count + 1)
			{
				const int32 L = Eco->RobotReachLevel;
				const bool bMaxR = L >= LunarRobot::ReachMax;
				const int32 RCost = bMaxR ? 0 : LunarRobot::ReachCost(L);
				const bool bCanR = !bMaxR && Eco->GetCredits() >= RCost;
				float Y = FMath::Max(Detail(TEXT("build_robot"), TEXT("Dosah robotů"), TEXT("Roboti vyjedou od svého kontejneru o 10 m dál. Čím dál, tím delší trvá objet celý okruh.")) + 8.f, 420.f);
				Stat(Y, TEXT("Úroveň"), FString::Printf(TEXT("%d / %d"), L, LunarRobot::ReachMax), Light); Y += 30.f;
				Stat(Y, TEXT("Teď"), FString::Printf(TEXT("%.0f m"), LunarRobot::Reach(L) / 100.f), Light); Y += 30.f;
				Stat(Y, TEXT("Další"), bMaxR ? FString(TEXT("-")) : FString::Printf(TEXT("%.0f m"), LunarRobot::Reach(L + 1) / 100.f), Green); Y += 30.f;
				Stat(Y, TEXT("Cena"), bMaxR ? FString(TEXT("-")) : FString::Printf(TEXT("%d kr"), RCost), Coin);
				if (Button(DX + 16, 572, 208, 44, TEXT("NAINSTALOVAT"), bCanR, Orange) || (bCanR && bEnter))
				{
					if (Eco->UpgradeRobotReach()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Dosah robotů: %.0f m"), LunarRobot::Reach(Eco->RobotReachLevel) / 100.f)), 3.f); }
				}
			}
			else if (StSel == LunarTools::Count)
			{
				const bool bMaxC = Eco->CapLevel >= LunarTools::CapMax;
				const int32 CCost = bMaxC ? 0 : LunarTools::CapCost(Eco->CapLevel);
				const bool bCanC = !bMaxC && Eco->GetCredits() >= CCost;
				float Y = FMath::Max(Detail(TEXT("up_capacity"), TEXT("Celková kapacita"), TEXT("Zvětší kontejner všech nástrojů o 25 % za každý nákup.")) + 8.f, 420.f);
				Stat(Y, TEXT("Úroveň"), FString::Printf(TEXT("%d / %d"), Eco->CapLevel, LunarTools::CapMax), Light); Y += 30.f;
				Stat(Y, TEXT("Teď"), FString::Printf(TEXT("x%.2f"), Eco->CapMult()), Light); Y += 30.f;
				Stat(Y, TEXT("Další"), bMaxC ? FString(TEXT("-")) : FString::Printf(TEXT("x%.2f"), Eco->CapMult() * 1.25), Green); Y += 30.f;
				Stat(Y, TEXT("Cena"), bMaxC ? FString(TEXT("-")) : FString::Printf(TEXT("%d kr"), CCost), Coin);
				if (Button(DX + 16, 572, 208, 44, TEXT("NAINSTALOVAT"), bCanC, Orange) || (bCanC && bEnter))
				{
					if (Eco->UpgradeCap()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Celková kapacita: úroveň %d (x%.2f)"), Eco->CapLevel, Eco->CapMult())), 3.f); }
				}
			}
			else
			{
				const int32 L = Eco->ToolLevel[StSel];
				const bool bOwn = Eco->ToolOwned[StSel], bMax = L >= LunarTools::MaxLevel;
				const int32 Cost = bMax ? 0 : LunarTools::UpgradeCost(StSel, L);
				const bool bCan = bOwn && !bMax && Eco->GetCredits() >= Cost;
				float Y = FMath::Max(Detail(ToolIco[StSel], LunarTools::Defs[StSel].Name, TEXT("Každé vylepšení rozšíří záběr o čtvrtinu a zvětší kontejner o 40 %.")) + 8.f, 400.f);
				Stat(Y, TEXT("Úroveň"), FString::Printf(TEXT("%d / %d"), L, LunarTools::MaxLevel), Light); Y += 30.f;
				Stat(Y, TEXT("Teď"), FString::Printf(TEXT("%.0f kg, záběr %.0f cm"), Eco->ToolCapacity(StSel), LunarTools::Width(StSel, L)), Light); Y += 30.f;
				Stat(Y, TEXT("Další"), bMax ? FString(TEXT("-")) : FString::Printf(TEXT("%.0f kg, záběr %.0f cm"), LunarTools::Capacity(StSel, L + 1) * Eco->CapMult(), LunarTools::Width(StSel, L + 1)), Green); Y += 30.f;
				Stat(Y, TEXT("Cena"), bMax ? FString(TEXT("-")) : FString::Printf(TEXT("%d kr"), Cost), Coin);
				if (!bOwn) { Text(TEXT("Nejdřív nástroj kup ve stanici NÁSTROJE."), DX + 18, 546, Red, 0.45f); }
				if (Button(DX + 16, 572, 208, 44, TEXT("NAINSTALOVAT"), bCan, Orange) || (bCan && bEnter))
				{
					if (Eco->UpgradeTool(StSel)) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: úroveň %d"), LunarTools::Defs[StSel].Name, Eco->ToolLevel[StSel])), 3.f); }
				}
			}
			Footer(TEXT("Klik = vybrat     Enter = vylepšit     Backspace = zavřít"));
		}
	}

	if (!Eco->IsShopOpen()) { return; } // the shop panel below is drawn only while it is open

	// Shop panel: layer gates, category tabs, skill tree per tab, description of the selected node.
	const ULunarEconomySettings* Cfg = GetDefault<ULunarEconomySettings>();
	auto Hit = [&](float X, float Y, float W, float H) { return bClick && MX >= X * S && MX <= (X + W) * S && MY >= Y * S && MY <= (Y + H) * S; };

	const float X0 = FMath::Max(16.f, (Canvas->SizeX / S - 1060.f) * 0.5f); // ponytail: centred on any aspect ratio
	Box(Panel, X0, 24, 1060, 692, 18.f);   // okno QD: obsah (strom až do třetího sloupce, pruh vrstev) se vejde dovnitř
	Text(TEXT("OBCHOD"), X0 + 24, 42, Light, 0.9f);
	Text(FString::Printf(TEXT("PRACH DOD\u00c1N %.0f"), Eco->GetDeliveredDust()), X0 + 420, 48, Dim, 0.6f);
	if (Button(X0 + 910, 36, 130, 40, TEXT("ZAV\u0158\u00cdT"), true, Orange) || PC->WasInputKeyJustPressed(EKeys::BackSpace)) // Tab itself is handled by the character
	{
		Eco->SetShopOpen(false); PC->bShowMouseCursor = false; PC->SetIgnoreLookInput(false); PC->SetIgnoreMoveInput(false); PC->SetInputMode(FInputModeGameOnly());
		return;
	}

	// Keyboard navigation (the mouse still works where the viewport lets it).
	auto Pressed = [&](FKey A, FKey B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
	if (Pressed(EKeys::Q, EKeys::PageUp)) { Tab = (Tab + 4) % 5; }
	if (Pressed(EKeys::E, EKeys::PageDown)) { Tab = (Tab + 1) % 5; }
	if (PC->WasInputKeyJustPressed(EKeys::R)) { Eco->UnlockNextTier(); }
	if (Tab != 4)
	{
		const TArray<FLunarUpgradeDef>& NU = Cfg->Upgrades;
		const FLunarUpgradeDef* Cur = NU.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Selected && U.Branch == Tab; });
		if (!Cur)
		{
			for (const FLunarUpgradeDef& U : NU) { if (U.Branch == Tab && (!Cur || U.Tier < Cur->Tier || (U.Tier == Cur->Tier && U.Column < Cur->Column))) { Cur = &U; } }
			if (Cur) { Selected = Cur->Id; }
		}
		else
		{
			const int32 DT = Pressed(EKeys::Down, EKeys::S) ? 1 : Pressed(EKeys::Up, EKeys::W) ? -1 : 0;
			const int32 DC = Pressed(EKeys::Right, EKeys::D) ? 1 : Pressed(EKeys::Left, EKeys::A) ? -1 : 0;
			const FLunarUpgradeDef* Best = nullptr;
			for (const FLunarUpgradeDef& U : NU)
			{
				if (U.Branch != Tab) { continue; }
				const bool bOk = DT ? (U.Tier == Cur->Tier + DT) : DC ? (U.Tier == Cur->Tier && (U.Column - Cur->Column) * DC > 0) : false;
				if (bOk && (!Best || FMath::Abs(U.Column - Cur->Column) < FMath::Abs(Best->Column - Cur->Column))) { Best = &U; }
			}
			if (Best) { Selected = Best->Id; }
		}
	}
	Text(TEXT("\u0161ipky/WASD v\u00fdb\u011br   Enter koup\u011bt   Q/E z\u00e1lo\u017eka   R odemknout vrstvu   Tab/Backspace zav\u0159\u00edt"), X0 + 24, 692, Dim, 0.5f);

	// Layer gates
	const int32 Open = Eco->GetUnlockedTier();
	const TCHAR* Roman[] = { TEXT("I"), TEXT("II"), TEXT("III") };
	for (int32 i = 0; i < 3; ++i)
	{
		const float GX = X0 + 170 + i * 250;
		if (i <= Open)
		{
			Rect(Row, GX, 84, 240, 44);
			Text(FString::Printf(TEXT("VRSTVA %s"), Roman[i]), GX + 12, 88, Green, 0.6f);
			Text(TEXT("odem\u010deno"), GX + 12, 108, Green, 0.5f);
		}
		else if (i == Open + 1 && Cfg->TierGates.IsValidIndex(i - 1))
		{
			const FLunarTierGate& G = Cfg->TierGates[i - 1];
			const bool bCan = Eco->CanUnlockNextTier();
			Rect(bCan ? Orange : Border, GX, 84, 240, 44);
			Rect(bCan ? Orange : Row, GX + 2, 86, 236, 40);
			Text(FString::Printf(TEXT("ODEMKNOUT VRSTVU %s"), Roman[i]), GX + 12, 88, bCan ? Dark : Light, 0.6f);
			Text(FString::Printf(TEXT("%.0f kr  +  %.0f prachu"), G.Credits, G.DeliveredDust), GX + 12, 108, bCan ? Dark : Red, 0.5f);
			if (bCan && Hit(GX, 84, 240, 44)) { Eco->UnlockNextTier(); }
		}
		else
		{
			Rect(Row, GX, 84, 240, 44);
			Text(FString::Printf(TEXT("VRSTVA %s"), Roman[i]), GX + 12, 88, Dim, 0.6f);
			Text(TEXT("nejd\u0159\u00edv p\u0159edchoz\u00ed"), GX + 12, 108, Dim, 0.5f);
		}
	}

	// Tabs
	const TCHAR* Tabs[] = { TEXT("POSTAVA"), TEXT("AUTOMATIZACE"), TEXT("Z\u00c1KLADNA"), TEXT("OBRANA"), TEXT("Z\u00d3NY") };
	for (int32 i = 0; i < 5; ++i)
	{
		const float TY = 140.f + i * 52.f;
		Box(Tab == i ? FLinearColor(Orange.R, Orange.G, Orange.B, 0.9f) : Chip, X0 + 16, TY, 140, 44, 6.f); Frame(Tab == i ? Orange : Border, X0 + 16, TY, 140, 44, 6.f);
		Text(Tabs[i], X0 + 28, TY + 12, Tab == i ? Dark : Light, 0.6f);
		if (Hit(X0 + 16, TY, 140, 44)) { Tab = i; }
	}

	const float TX = X0 + 180;
	if (Tab == 4)
	{
		// Zones: 2 x 2 cards. ponytail: room for four zones.
		int32 ZI = 0;
		for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
		{
			if (ZI >= 4) { break; }
			const float ZX = TX + (ZI % 2) * 366, ZY = 150.f + (ZI / 2) * 190;
			const FKey NumKeys[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
			if (PC->WasInputKeyJustPressed(NumKeys[ZI]) && !Z->bUnlocked) { Z->TryUnlock(); }
			++ZI;
			Rect(Row, ZX, ZY, 350, 170);
			Text(Z->ZoneName, ZX + 16, ZY + 12, Light, 0.9f);
			if (Z->bUnlocked)
			{
				const float Fill = Z->MaxDust() > 0.0 ? FMath::Clamp(Z->Dust / Z->MaxDust(), 0.0, 1.0) : 0.f;
				Text(FString::Printf(TEXT("odem\u010deno - prach %.0f%%"), Fill * 100.f), ZX + 16, ZY + 62, Green, 0.6f);
				Rect(Border, ZX + 16, ZY + 100, 318, 10);
				Rect(FLinearColor(0.79f, 0.72f, 0.61f), ZX + 16, ZY + 100, 318 * Fill, 10);
			}
			else
			{
				Text(FString::Printf(TEXT("+%.0f kredit\u016f/s kapacita"), Z->Capacity), ZX + 16, ZY + 62, Dim, 0.6f);
				if (Button(ZX + 16, ZY + 104, 318, 48, FString::Printf(TEXT("[%d] Odemknout %.0f"), ZI, Z->UnlockCost), Eco->GetCredits() >= Z->UnlockCost, Orange))
				{
					Z->TryUnlock();
				}
			}
		}
		return;
	}

	// Skill tree of the selected tab: rows = layers, columns = upgrade chains.
	const TArray<FLunarUpgradeDef>& Ups = Cfg->Upgrades;
	auto NodeX = [&](const FLunarUpgradeDef& U) { return TX + 110.f + U.Column * 250.f; };
	auto NodeY = [&](const FLunarUpgradeDef& U) { return 150.f + U.Tier * 125.f + 20.f; };
	for (int32 t = 0; t < 3; ++t)
	{
		Text(FString::Printf(TEXT("VRSTVA %s"), Roman[t]), TX, 150.f + t * 125.f + 38.f, t <= Open ? Orange : Dim, 0.6f);
	}

	// Links first, so the nodes are drawn over them: down from the prerequisite, across, down into the node.
	for (const FLunarUpgradeDef& U : Ups)
	{
		if (U.Branch != Tab || U.Requires.IsNone()) { continue; }
		for (const FLunarUpgradeDef& P : Ups)
		{
			if (P.Id != U.Requires) { continue; }
			const FLinearColor& C = Eco->GetLevel(P.Id) > 0 ? Green : Border;
			const float PX = NodeX(P) + 110.f, PY = NodeY(P) + 70.f, CX = NodeX(U) + 110.f, CY = NodeY(U), Mid = (PY + CY) * 0.5f;
			Rect(C, PX - 1.5f, PY, 3, Mid - PY);
			Rect(C, FMath::Min(PX, CX) - 1.5f, Mid - 1.5f, FMath::Abs(PX - CX) + 3, 3);
			Rect(C, CX - 1.5f, Mid, 3, CY - Mid);
		}
	}

	for (const FLunarUpgradeDef& U : Ups)
	{
		if (U.Branch != Tab) { continue; }
		const float BX = NodeX(U), NY = NodeY(U);
		const int32 Lvl = Eco->GetLevel(U.Id);
		const bool bOpen = Eco->IsAvailable(U.Id), bMax = Eco->IsMaxed(U.Id);
		const double Cost = Eco->GetNextCost(U.Id);
		const bool bAfford = Eco->GetCredits() >= Cost;
		const FLinearColor Edge = bMax ? Green : !bOpen ? Border : bAfford ? Orange : Red;
		if (Selected == U.Id) { Rect(FLinearColor(Orange.R, Orange.G, Orange.B, 0.18f), BX - 4, NY - 4, 228, 78); }
		Box(Chip, BX, NY, 220, 70, 6.f); Frame(Selected == U.Id ? Orange : Edge, BX, NY, 220, 70, 6.f);
		Text(U.DisplayName, BX + 12, NY + 6, bOpen ? Light : Dim, FMath::Min(0.7f, 0.7f * 196.f / FMath::Max(1.f, TextW(U.DisplayName, 0.7f))));   // dlouhý název se zmenší, aby nepřetekl dlaždici
		FString LvlText;
		if (U.MaxLevel == 1) { LvlText = Lvl > 0 ? TEXT("odem\u010deno") : TEXT("jednor\u00e1zov\u00e9"); }
		else if (U.MaxLevel > 1) { LvlText = FString::Printf(TEXT("\u00far. %d / %d"), Lvl, U.MaxLevel); }
		else { LvlText = FString::Printf(TEXT("\u00far. %d"), Lvl); }
		Text(LvlText, BX + 12, NY + 38, Dim, 0.55f);
		if (bMax) { Text(TEXT("MAX"), BX + 150, NY + 36, Green, 0.6f); }
		else { Text(FString::Printf(TEXT("%.0f"), Cost), BX + 130, NY + 36, !bOpen ? Dim : bAfford ? Orange : Red, 0.6f); }
		if (Hit(BX, NY, 220, 70)) { Selected = U.Id; }
	}

	// Description of the selected node and the buy button.
	Rect(Row, X0 + 16, 540, 1028, 136);
	const FLunarUpgradeDef* Sel = Ups.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Selected; });
	if (!Sel)
	{
		Text(TEXT("Vyber vylep\u0161en\u00ed \u0161ipkami."), X0 + 32, 592, Dim, 0.7f);
		return;
	}
	Text(Sel->DisplayName, X0 + 32, 550, Light, 1.0f);
	FString Effect;
	switch (Sel->Effect)
	{
	case ELunarUpgradeEffect::ManualPower: Effect = FString::Printf(TEXT("+%.1f prachu/s p\u0159i vys\u00e1v\u00e1n\u00ed za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::AutoIncome: Effect = FString::Printf(TEXT("+%.1f kredit\u016f/s automaticky za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::Multiplier: Effect = FString::Printf(TEXT("+%.0f%% ke ve\u0161ker\u00e9mu p\u0159\u00edjmu za \u00farove\u0148"), Sel->EffectPerLevel * 100.0); break;
	case ELunarUpgradeEffect::Capacity: Effect = FString::Printf(TEXT("+%.0f kapacita batohu za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::TurretCount: Effect = FString::Printf(TEXT("+%.0f obrann\u00e1 v\u011b\u017e na z\u00e1kladn\u011b (max 4)"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::TurretDamage: Effect = FString::Printf(TEXT("+%.0f po\u0161kozen\u00ed v\u011b\u017e\u00ed za \u00farove\u0148"), Sel->EffectPerLevel); break;
	case ELunarUpgradeEffect::BaseHealth: Effect = FString::Printf(TEXT("+%.0f integrity z\u00e1kladny za \u00farove\u0148"), Sel->EffectPerLevel); break;
	}
	Text(Effect, X0 + 32, 590, Light, 0.65f);

	const bool bSelOpen = Eco->IsAvailable(Sel->Id), bSelMax = Eco->IsMaxed(Sel->Id);
	const double SelCost = Eco->GetNextCost(Sel->Id);
	FString Status;
	if (bSelMax) { Status = TEXT("Hotovo."); }
	else if (Sel->Tier > Open) { Status = FString::Printf(TEXT("Nejd\u0159\u00edv odemkni vrstvu %s."), Roman[Sel->Tier]); }
	else if (!bSelOpen)
	{
		const FLunarUpgradeDef* Req = Ups.FindByPredicate([&](const FLunarUpgradeDef& U) { return U.Id == Sel->Requires; });
		Status = FString::Printf(TEXT("Vy\u017eaduje: %s"), Req ? *Req->DisplayName : *Sel->Requires.ToString());
	}
	else { Status = FString::Printf(TEXT("Cena: %.0f kredit\u016f"), SelCost); }
	Text(Status, X0 + 32, 626, bSelOpen && !bSelMax ? Orange : Dim, 0.65f);

	const bool bBuy = bSelOpen && !bSelMax && Eco->GetCredits() >= SelCost;
	Text(TEXT("Enter"), X0 + 902, 640, Dim, 0.5f);
	if (Button(X0 + 832, 580, 190, 56, TEXT("VYLEP\u0160IT"), bBuy, Orange) || (bBuy && PC->WasInputKeyJustPressed(EKeys::Enter)))
	{
		Eco->BuyUpgrade(Sel->Id);
	}
}
// lunar.menushot: snímek hlavního menu po úvodu (pouštět bez -lunarslot), pak konec. Menu pozastaví hru, proto jádrový ticker.
static FAutoConsoleCommandWithWorld GMenuShot(TEXT("lunar.menushot"), TEXT("Screenshot of the main menu"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld*)
	{
		static float Tm = 0.f; Tm = 0.f;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt)
		{
			Tm += Dt;
			if (Tm > 10.f && Tm - Dt <= 10.f) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/menu.png"), true, false); }
			if (Tm > 11.f && Tm - Dt <= 11.f) // druhý snímek: okno ARCHIV
			{
				for (const FWorldContext& Ctx : GEngine->GetWorldContexts()) { if (UWorld* W2 = Ctx.World(); W2 && W2->IsGameWorld() && W2->GetFirstPlayerController()) { if (ALunarHUD* H = Cast<ALunarHUD>(W2->GetFirstPlayerController()->GetHUD())) { H->MenuPage = 4; } } }
			}
			if (Tm > 12.f && Tm - Dt <= 12.f) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/menu_archiv.png"), true, false); }
			if (Tm > 13.5f) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return false; }
			return true;
		}));
	}));

// lunar.uishot: snímky všech oken (stanice 1-4, inventář, obchod, pauza) pro ladění vzhledu
static FAutoConsoleCommandWithWorld GUiShot(TEXT("lunar.uishot"), TEXT("Screenshots of station menus, inventory, shop, pause"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>(); APlayerController* PC = W->GetFirstPlayerController();
			ALunarHUD* H = PC ? Cast<ALunarHUD>(PC->GetHUD()) : nullptr;
			if (!E || !H) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/ui_%02d_%s.png"), N, Nm), true, false); };
			if (N == 1) { LunarStationUi::Open(E, PC, 1); }
			if (N == 2) { Shot(TEXT("st1")); LunarStationUi::Open(E, PC, 2); }
			if (N == 3) { Shot(TEXT("st2")); LunarStationUi::Open(E, PC, 3); }
			if (N == 4) { Shot(TEXT("st3")); LunarStationUi::Open(E, PC, 4); }
			if (N == 5) { Shot(TEXT("st4")); LunarStationUi::Close(E, PC); H->bInventory = true; }
			if (N == 6) { Shot(TEXT("inv")); H->bInventory = false; E->SetShopOpen(true); }
			if (N == 7) { Shot(TEXT("shop")); E->SetShopOpen(false); H->bPause = true; }
			if (N == 8) { Shot(TEXT("pause")); H->PausePage = 2; }
			if (N == 9) { Shot(TEXT("settings")); LunarSettings::Get().Res = 0; LunarSettings::ApplyNextFrame(W); }
			if (N == 10) { LunarSettings::Get().Res = 2; LunarSettings::ApplyNextFrame(W); UE_LOG(LogTemp, Display, TEXT("Lunar: uishot resolution change ok")); }
			if (N == 11) { H->PausePage = 0; H->bPause = false; }
			if (N == 12) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.2f, true, 4.f);
	}));

// lunar.hudshot: hledí v typických chvílích (hala s úkolem, venku ve dne s hlášením, noc s pavoukem, vozidlo) pro ladění HUD
static FAutoConsoleCommandWithWorld GHudShot(TEXT("lunar.hudshot"), TEXT("Screenshots of the in-game HUD in typical situations"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>(); APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			if (!E || !Me || !Pl) { if (N > 20 && !GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/hud_%02d_%s.png"), N, Nm), true, false); };
			auto Msg = [&](const TCHAR* T) { E->ShowMessage(FText::FromString(T), 8.f); };
			if (N == 2) { E->SetLevel(TEXT("intro"), 1); E->SetLevel(TEXT("intro_step"), 0); E->AddCredits(1200); Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, 200, 150), FRotator(0, -90, 0)); Msg(TEXT("Vítej na směně 212. Přijímač prachu je vzadu v hale.")); }
			if (N == 5) { Shot(TEXT("hala")); }
			if (N == 6) { if (ALunarHUD* Hd = Cast<ALunarHUD>(PC->GetHUD())) { Hd->HintsT0 = -1e6; } E->SetLevel(TEXT("intro"), 2); Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, 3600, 120), FRotator(0, 90, 0)); Me->PlanetLookDown(10.f); Msg(TEXT("ŘÍDÍCÍ STŘEDISKO: Zóna 14 hlásí zvýšený výskyt prachu.")); }
			if (N == 9) { Shot(TEXT("den")); }
			if (N == 10) { GEngine->Exec(W, TEXT("lunar.night")); Me->bFlash = true; Me->HP = 40.f; Msg(TEXT("Soumrak. Pavouci vylézají z hnízd.")); }
			if (N == 14) { Shot(TEXT("noc")); }
			if (N == 15) { GEngine->Exec(W, TEXT("lunar.day")); Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, -250, 150), FRotator(0, 90, 0)); Me->PlanetLookDown(0.f); }
			if (N == 18) { Shot(TEXT("brana")); }
			if (N == 19) { Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(-250, -150, 150), FRotator(0, 0, 0)); }
			if (N == 21) { Shot(TEXT("vybava")); }
			if (N == 22) { Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(LunarBase::HallX + 250, 0, 150), FRotator(0, 0, 0)); }
			if (N == 24) { Shot(TEXT("nastroje")); }
			if (N == 25) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true, 6.f);
	}));
