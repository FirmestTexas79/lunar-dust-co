#include "Lunar/LunarIntro.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DayNightDirector.h"
#include "MyProjectCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	const FName InState(TEXT("intro")), InStep(TEXT("intro_step"));
	constexpr float InLetterEnd = 24.f, InFlyEnd = 42.f;
	struct FLetter { float At; const TCHAR* Text; float Scale; int32 Kind; }; // 0 text, 1 velký, 2 začerněné, 3 podpis
	const FLetter InLetter[] = {
		{ 0.8f, TEXT("LUNAR DUST CO.   |   Personální oddělení"), 1.0f, 0 },
		{ 2.6f, TEXT("Vážený uchazeči,"), 1.2f, 0 },
		{ 4.0f, TEXT("s radostí Vám oznamujeme, že jste byl vybrán na pozici"), 1.2f, 0 },
		{ 6.4f, TEXT("ZÁVĚREČNÝ ÚKLIDOVÝ PRACOVNÍK"), 1.6f, 1 },
		{ 8.4f, TEXT("Stanice Jižní pól, Měsíc.  Smlouva na 90 dní.  Mzda dle odevzdaných kilogramů."), 1.1f, 0 },
		{ 11.4f, TEXT("Předchozí posádka byla úspěšně"), 1.2f, 2 },
		{ 14.2f, TEXT("Na Měsíci nic nežije. Nic se Vám nestane."), 1.2f, 0 },
		{ 16.6f, TEXT("Těšíme se na Váš prach!"), 1.2f, 0 },
		{ 18.8f, TEXT("Tomáš, správce stanice  (v zastoupení)"), 1.0f, 3 } };
	struct FRadio { float At; const TCHAR* Text; };
	const FRadio InRadio[] = {
		{ 25.f, TEXT("ŘÍDÍCÍ STŘEDISKO: Přistání potvrzeno. Vítejte doma!") },
		{ 29.f, TEXT("Základna je čistá, bezpečná a zcela prázdná.") },
		{ 33.f, TEXT("Kdybyste slyšel zvonění, jde o běžnou závadu ozvučení. Neodpovídejte mu.") },
		{ 38.f, TEXT("Hezký první den!") } };
	const TCHAR* const InSteps[] = {
		TEXT("Drž LMB a vysávej prach z podlahy."),
		TEXT("Vysyp prach do PŘIJÍMAČE vzadu v hale (E)."),
		TEXT("Prodej ho: E na tlačítko přijímače."),
		TEXT("Za kredity si u NÁSTROJŮ kup lepší nástroj (E)."),
		TEXT("Jdi ven: v komoře u vchodu stiskni PŘETLAKOVAT (E)."),
		TEXT("Deník (J) si pamatuje, co dělat. Hodně štěstí.") };
	constexpr int32 InStepN = UE_ARRAY_COUNT(InSteps);
	float InEase(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

ALunarIntro::ALunarIntro() { PrimaryActorTick.bCanEverTick = true; }

ALunarIntro* ALunarIntro::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarIntro>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarIntro>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarIntro::Start()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const ALunarPlanet* Pl = Planet.Get();
	if (!PC || !Me || !Pl) { return; }
	T = 0.f; Skip = 0.f; LastChars = 0;
	PC->GetPlayerViewPoint(EyeAt, EyeRot);
	if (!Cam.IsValid()) { Cam = GetWorld()->SpawnActor<ACameraActor>(Pl->PoleTop() + FVector(0, 0, 9000), FRotator(-60, 0, 0)); }
	Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	PC->SetViewTargetWithBlend(Cam.Get(), 0.f);
	PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
	Me->SetCine(true, false);
	LunarAudio::Play2D(this, TEXT("SFX_VHS_Start"), 0.7f);
}

void ALunarIntro::Finish()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr) { Me->SetCine(false, false); PC->SetViewTargetWithBlend(Me, 0.f); }
	if (PC) { PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false); }
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->SetLevel(InState, 1); }
	T = -1.f; StepT = 0.f; WakeT = 0.f;
	if (ACameraActor* C = Cam.Get()) { C->SetLifeSpan(2.f); }
	Cam.Reset();
}

void ALunarIntro::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || Eco->IsMenuOpen()) { return; }
	if (!bChecked && (CheckT -= Dt) <= 0.f) // nová hra: pustit úvod (staré pozice a testy ne)
	{
		bChecked = true;
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		if (Eco->GetLevel(InState) == 0 && (Eco->GetDeliveredDust() > 0.0 || (DN && DN->GetDay() > 1))) { Eco->SetLevel(InState, 2); }
		else if (Eco->GetLevel(InState) == 0 && !ALunarDayOne::bPending && !ALunarDayOne::IsActive(GetWorld()) && !FParse::Param(FCommandLine::Get(), TEXT("lunarslot")) && !FApp::IsUnattended()) { Start(); }
	}
	if (T >= 0.f) // film
	{
		T += Dt;
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		Skip = PC && PC->IsInputKeyDown(EKeys::SpaceBar) ? Skip + Dt : 0.f;
		if (Skip > 1.f || T > InFlyEnd) { Finish(); return; }
		for (int32 Ri = 0; Ri < static_cast<int32>(UE_ARRAY_COUNT(InRadio)); ++Ri) { if (T - Dt < InRadio[Ri].At && T >= InRadio[Ri].At) { LunarAudio::Play2D(this, *FString::Printf(TEXT("VO_Radio_%d"), Ri + 1), 1.f); LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.2f, 1.3f); } } // vzkazy řídícího střediska (ElevenLabs)
		if (ACameraActor* C = Cam.Get(); C && Planet.IsValid() && T > InLetterEnd - 1.f) // přílet: nad pólem, pak dolů k hale a do očí hráče
		{
			const FVector Pole = Planet->PoleTop();
			const float A = InEase((T - InLetterEnd + 1.f) / (InFlyEnd - InLetterEnd + 1.f));
			const FVector P0 = Pole + FVector(-9000, 4200, 6500), P1 = Pole + FVector(-3400, 1500, 1500);
			const FVector P = FMath::Lerp(P0, P1, A);
			const FVector Look = (Pole + FVector(0, 0, 200) - P).GetSafeNormal();
			C->SetActorLocationAndRotation(P, Look.Rotation() + FRotator(0.3f * FMath::Sin(T * 1.3f), 0.3f * FMath::Sin(T * 0.9f), 0.f));
			C->GetCameraComponent()->SetFieldOfView(FMath::Lerp(50.f, 70.f, A));
		}
		return;
	}
	// nápověda: kroky jeden po druhém
	const int32 St = Eco->GetLevel(InState);
	if (St != 1) { return; }
	const int32 K = Eco->GetLevel(InStep);
	StepT += Dt; WakeT += Dt;
	bool bDone = false;
	switch (K)
	{
	case 0: bDone = Eco->GetInventory() > 0.3 || Eco->MachineKg > 0.0 || Eco->GetDeliveredDust() > 0.0; break;
	case 1: bDone = Eco->MachineKg > 0.0 || Eco->GetDeliveredDust() > 0.0; break;
	case 2: bDone = Eco->GetDeliveredDust() > 0.0; break;
	case 3: { int32 Own = 0; for (const bool B : Eco->ToolOwned) { Own += B ? 1 : 0; } bDone = Own > 1; break; }
	case 4: { const APlayerController* Pc = GetWorld()->GetFirstPlayerController(); const APawn* Pw = Pc ? Pc->GetPawn() : nullptr; bDone = Pw && Planet.IsValid() && !Planet->IsInBase(Pw->GetActorLocation()); break; } // testeři nevěděli, jak ven
	default: bDone = StepT > 9.f; break;
	}
	if (bDone && StepT > 1.5f)
	{
		StepT = 0.f;
		LunarAudio::Play2D(this, TEXT("SFX_ZoneDone"), 0.35f, 1.4f);
		if (K + 1 >= InStepN) { Eco->SetLevel(InState, 2); } else { Eco->SetLevel(InStep, K + 1); }
	}
}

bool ALunarIntro::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!C || !GEngine || !Eco) { return false; }
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	static UFont* Mono = [] { UFont* O = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono")); if (O) { O->AddToRoot(); } return O; }();   // kořen: jinak ho GC uklidí a statický ukazatel visí
	UFont* Big = ALunarHUD::TermFont();
	UFont* F = Mono ? Mono : Big;
	auto TW = [&](const FString& Tx, UFont* Fn, float Sc) { float W = 0.f, Hh = 0.f; H->GetTextSize(Tx, W, Hh, Fn, Sc * S); return W; };
	if (T < 0.f) // nápověda dole
	{
		if (Eco->GetLevel(InState) != 1 || Eco->IsMenuOpen()) { return false; }
		const int32 K = FMath::Clamp(Eco->GetLevel(InStep), 0, InStepN - 1);
		const FString Tx = FString::Printf(TEXT("%d/%d   %s"), K + 1, InStepN, InSteps[K]);
		const float A = FMath::Clamp(StepT * 2.f, 0.f, 1.f), W = LunarHolo::LeftW, X = LunarHolo::LeftX, Y = H->TakeLeft(34.f);   // levý sloupec hledí, nahoře
		const float Tw0 = TW(Tx, Big, 0.6f) / S, Sc = Tw0 > W - 28.f ? 0.6f * (W - 28.f) / Tw0 : 0.6f;   // delší úkol se zmenší, ať nevleze do kompasu
		H->HoloPanel(X, Y, W, 34.f, TEXT("ÚKOL"), LunarHolo::HAmber, A);
		H->HoloText(Tx, X + 14.f, Y + 5.f + (0.6f - Sc) * 20.f, FLinearColor(LunarHolo::HBone.R, LunarHolo::HBone.G, LunarHolo::HBone.B, A), Sc);
		if (WakeT < 2.5f) { H->DrawRect(FLinearColor(0, 0, 0, 1.f - InEase(WakeT / 2.5f)), 0, 0, SX, SY); } // probuzení v hale: pomalu se rozsvítí
		return false;
	}
	if (T < InLetterEnd) // dopis: psací stroj na černé
	{
		H->DrawRect(FLinearColor(0.012f, 0.012f, 0.014f), 0, 0, SX, SY);
		const float X = SX * 0.17f;
		int32 Chars = 0;
		auto Layout = [&](float Fit, bool bDraw) -> float // vrací výšku dopisu; Fit zmenší písmo, když se dopis nevejde na výšku
		{
		float Y = SY * 0.12f;
		for (const FLetter& L : InLetter)
		{
			const FString Full(L.Text);
			const float Sc = L.Scale * Fit;
			const int32 N = !bDraw ? Full.Len() : T < L.At ? 0 : FMath::Min(Full.Len(), static_cast<int32>((T - L.At) * 34.f));
			if (bDraw) { Chars += N; }
			const FLinearColor Col = L.Kind == 1 ? FLinearColor(1.f, 0.55f, 0.15f) : FLinearColor(0.86f, 0.84f, 0.78f);
			UFont* Fn = L.Kind == 1 ? Big : F;
			TArray<FString> Rows; // zalomení po slovech do šířky dopisu (dlouhé věty lezly mimo obrazovku)
			{
				TArray<FString> Words; Full.ParseIntoArray(Words, TEXT(" "));
				FString Cur;
				for (const FString& Wd : Words) { const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd; if (!Cur.IsEmpty() && TW(Try, Fn, Sc) > SX - 2.f * X) { Rows.Add(Cur); Cur = Wd; } else { Cur = Try; } }
				Rows.Add(Cur);
			}
			int32 Left = N;
			for (int32 R = 0; R < Rows.Num(); ++R)
			{
				if (bDraw && Left > 0) { H->DrawText(Rows[R].Left(Left), Col, X, Y, Fn, Sc * S); }
				Left -= Rows[R].Len() + 1;
				if (R + 1 < Rows.Num()) { Y += (L.Kind == 1 ? 60.f : 42.f) * S * Sc; }
			}
			if (bDraw && L.Kind == 2 && T > L.At + Full.Len() / 34.f) // začerněné slovo; jednou na dva snímky problikne, co tam bylo
			{
				const float Bx = X + TW(Full, F, Sc) + 14 * S, Bw = 250 * S * Fit;
				const bool bPeek = FMath::Fmod(T, 3.1f) < 0.07f;
				if (bPeek) { H->DrawText(TEXT("ROZPUŠTĚNA."), FLinearColor(0.75f, 0.1f, 0.06f), Bx, Y, F, Sc * S); }
				else { H->DrawRect(FLinearColor(0.f, 0.f, 0.f), Bx, Y + 2 * S * Fit, Bw, 30 * S * Fit); H->DrawRect(FLinearColor(0.12f, 0.12f, 0.12f), Bx, Y + 2 * S * Fit, Bw, 2 * S * Fit); }
			}
			Y += (L.Kind == 1 ? 70.f : 50.f) * S * Fit;
		}
		return Y;
		};
		float Fit = 1.f; // dvakrát zmenšit: menší písmo se zalamuje míň, druhý odhad sedí
		for (int32 K = 0; K < 2; ++K) { const float Bottom = Layout(Fit, false); if (Bottom > SY * 0.86f) { Fit *= (SY * 0.74f) / (Bottom - SY * 0.12f); } }
		Layout(Fit, true);
		if (Chars > LastChars && FMath::FRand() < 0.5f) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.06f, 3.2f); } // klapání stroje
		LastChars = Chars;
		for (int32 I = 0; I < 300; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.05f), FMath::FRand() * SX, FMath::FRand() * SY, 2 * S, 1 * S); }
		if (T > InLetterEnd - 1.f) { H->DrawRect(FLinearColor(0, 0, 0, T - (InLetterEnd - 1.f)), 0, 0, SX, SY); }
	}
	else // přílet: pruhy, vzkazy z řídícího střediska
	{
		const float Bar = SY * 0.11f;
		if (T > InFlyEnd - 2.f) { H->DrawRect(FLinearColor(0, 0, 0, InEase((T - InFlyEnd + 2.f) / 1.5f)), 0, 0, SX, SY); } // do tmy, pak probuzení v hale
		H->DrawRect(FLinearColor::Black, 0, 0, SX, Bar); H->DrawRect(FLinearColor::Black, 0, SY - Bar, SX, Bar);
		if (T < InLetterEnd + 1.2f) { H->DrawRect(FLinearColor(0, 0, 0, 1.f - (T - InLetterEnd) / 1.2f), 0, 0, SX, SY); }
		for (int32 I = static_cast<int32>(UE_ARRAY_COUNT(InRadio)) - 1; I >= 0; --I)
		{
			if (T < InRadio[I].At || T > InRadio[I].At + 3.8f) { continue; }
			const FString Tx(InRadio[I].Text);
			const int32 N = FMath::Min(Tx.Len(), static_cast<int32>((T - InRadio[I].At) * 40.f));
			const float W = TW(Tx, Big, 0.9f);
			H->DrawText(Tx.Left(N), FLinearColor(0, 0, 0, 0.8f), (SX - W) * 0.5f + 2 * S, SY - Bar - 68 * S, Big, 0.9f * S);
			H->DrawText(Tx.Left(N), FLinearColor(0.55f, 1.f, 0.6f), (SX - W) * 0.5f, SY - Bar - 70 * S, Big, 0.9f * S);
			break;
		}
	}
	if (T < InFlyEnd - 2.f) { H->DrawText(TEXT("podrž MEZERNÍK = přeskočit"), FLinearColor(0.5f, 0.5f, 0.5f, 0.6f), SX - 260 * S, SY - 34 * S, Big, 0.45f * S); }
	if (Skip > 0.f) { H->DrawRect(FLinearColor(1.f, 0.42f, 0.06f), SX - 260 * S, SY - 14 * S, 220 * S * Skip, 3 * S); }
	return true;
}

static FAutoConsoleCommandWithWorld GIntroCmd(TEXT("lunar.intro"), TEXT("Přehraje úvod nové hry"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (ALunarIntro* I = ALunarIntro::Get(W)) { if (ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>()) { E->SetLevel(TEXT("intro_step"), 0); } I->Start(); } }));

// lunar.introtest [shot]: úvod bez hráče, snímky dopisu, příletu a nápovědy; pak zkusí první krok nápovědy.
static FAutoConsoleCommandWithWorldAndArgs GIntroTest(TEXT("lunar.introtest"), TEXT("Headless test of the intro"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1;
		static int32 Next = 0;
		static bool bShot = false;
		bShot = Args.Contains(TEXT("shot")); Next = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarIntro* I = ALunarIntro::Get(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!I || !E) { UE_LOG(LogTemp, Display, TEXT("Lunar: introtest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			static const float At[] = { 7.5f, 13.f, 20.5f, 26.f, 31.f, 36.f, 40.5f, 47.f };
			static const TCHAR* const Nm[] = { TEXT("letter1"), TEXT("letter2"), TEXT("letter3"), TEXT("fly1"), TEXT("fly2"), TEXT("fly3"), TEXT("land"), TEXT("hint") };
			if (Next == 0 && !I->InFilm()) { E->SetLevel(TEXT("intro"), 0); E->SetLevel(TEXT("intro_step"), 0); I->Start(); UE_LOG(LogTemp, Display, TEXT("Lunar: introtest start")); }
			static double T0 = 0.0; if (Next == 0) { T0 = FPlatformTime::Seconds(); Next = 1; return; }
			const float Tm = static_cast<float>(FPlatformTime::Seconds() - T0);
			const int32 K = Next - 1;
			if (K < static_cast<int32>(UE_ARRAY_COUNT(At)) && Tm >= At[K])
			{
				UE_LOG(LogTemp, Display, TEXT("Lunar: introtest %s film=%d t=%.1f intro=%d step=%d"), Nm[K], I->InFilm(), I->Time(), E->GetLevel(TEXT("intro")), E->GetLevel(TEXT("intro_step")));
				if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/intro_%02d_%s.png"), K, Nm[K]), true, false); }
				if (K == 7) { E->AddDust(1.0); }
				++Next;
			}
			if (Tm > 51.f) { UE_LOG(LogTemp, Display, TEXT("Lunar: introtest end intro=%d step=%d"), E->GetLevel(TEXT("intro")), E->GetLevel(TEXT("intro_step"))); if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H1); } }
		}), 0.1f, true, 4.f);
	}));
