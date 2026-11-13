#include "Lunar/LunarRadio.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarIntro.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarBellwether.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "Containers/Ticker.h"

namespace
{
	struct FCall { const TCHAR* Text; const TCHAR* Task; const TCHAR* Hint; };
	const FCall RdCalls[8] = {
		{ TEXT("Tady správa stanice Jižní pól, mluví Tomáš. Vítej na palubě, uklízeči. Začni zónou jedna, prach sypej do přijímače. Ozvu se každé ráno."),
		  TEXT("Správa stanice: prodat první prach."), TEXT("Vysát, vysypat do přijímače, zmáčknout tlačítko.") },
		{ TEXT("Dobré ráno. Přežil jsi první noc, gratuluju. Když tě venku něco honí, schovej se. Skříně, kontejnery, vraky. A nedýchej."),
		  TEXT("Správa stanice: vyzkoušet si úkryt."), TEXT("Skříň v hale, kontejnery a vraky na pláni (E). Mezerník zadrží dech.") },
		{ TEXT("Ráno. Dneska možná uslyšíš zvonění. To je jen závada v ozvučení. Hlavně mu neodpovídej. A nekoukej se moc dlouho na obzor."),
		  TEXT("Správa stanice: přežít další noc."), TEXT("Kdyby zvonilo, je to jen závada ozvučení. Prý.") },
		{ TEXT("Hele... ve skříňce za vylepšením je takové tlačítko. Nemačkej ho. Opravdu ne. Dole není nic, co bys potřeboval."),
		  TEXT("Správa stanice: NEmačkat tlačítko ve skříňce."), TEXT("Skříňka za VYLEPŠENÍM. Jen tak, kdyby tě to zajímalo.") },
		{ TEXT("Byl jsi dole, že jo. Slyším to na tobě. Ať ti říká cokoli, neposlouchej ji. Ona zpívá. My jsme... oni přestali."),
		  TEXT("Správa stanice: neposlouchat zpěvačku."), TEXT("Ve sklepě je Lenka. Tomáš nechce, abys s ní mluvil.") },
		{ TEXT("Na odvrácené straně sedí královna. Za její hlavu je prémie, firma platí. Firma vždycky platí. Ty kazety si nepouštěj."),
		  TEXT("Správa stanice: zabít královnu na odvrácené straně."), TEXT("Královnin trůn je nejhlubší hnízdo. Prémie 8 000.") },
		{ TEXT("Víš, proč tu prach nikdy nedojde? Protože jsme to my. Moje směna. Já. Celou dobu mluvíš s prachem v nádrži, uklízeči. Promiň."),
		  TEXT("Tomáš: dozametat a odletět."), TEXT("Uklidit Měsíc a zavolat si odvoz. Nebo ne.") },
		{ TEXT("...zametej... ještě kousek... už skoro nejsme..."),
		  TEXT("Tomáš: ..."), TEXT("Rádio už jen šumí.") } };
	const FName RdCalls_N(TEXT("calls")), RdDay(TEXT("call_day")), RdHid(TEXT("hid"));
	const TCHAR* const RdTapeName[3] = { TEXT("Kazeta z garáže"), TEXT("Kazeta z haly"), TEXT("Kazeta z pláně") };
}

ALunarRadio::ALunarRadio() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = false; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

ALunarRadio* ALunarRadio::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarRadio>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarRadio>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarRadio::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	if (!InPlanet) { return; }
	// stanice v hale u přední zdi vpravo od vchodu, obrazovkou do haly (k -Y)
	SetActorLocationAndRotation(InPlanet->PoleTop() + FVector(420.0, LunarBase::HallY - 70.0, 8.0), FRotator(0.f, -90.f, 0.f));
	auto Part = [&](const FVector& At, const FVector& Sz, const FLinearColor& Col, float Glow)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		C->SetupAttachment(RootComponent); C->SetRelativeLocation(At); C->SetRelativeScale3D(Sz / 100.f);
		C->SetCollisionProfileName(Glow > 0.f ? TEXT("NoCollision") : TEXT("BlockAll")); C->SetCastShadow(false); C->RegisterComponent();
		LunarVisual::Tint(C, Col, Glow);
		return C;
	};
	const FLinearColor Grey(0.32f, 0.33f, 0.36f), Dark(0.05f, 0.05f, 0.06f), Orange(1.f, 0.38f, 0.04f);
	Part(FVector(0, 0, 40), FVector(60, 140, 80), Grey, 0.f);                          // stolek
	Part(FVector(0, 0, 82), FVector(64, 144, 4), Orange, 0.f);
	Part(FVector(-8, 0, 112), FVector(40, 90, 56), Dark, 0.f);                          // vysílačka
	Screen = Part(FVector(13, -18, 118), FVector(1, 40, 28), FLinearColor(0.2f, 1.f, 0.4f), 1.5f);
	for (int32 K = 0; K < 4; ++K) { Part(FVector(13, 22 + 9 * K, 104), FVector(2, 5, 5), K == 0 ? Orange : Grey, K == 0 ? 2.f : 0.f); } // knoflíky
	Part(FVector(-14, 34, 168), FVector(3, 3, 60), Grey, 0.f);                          // anténa
	Part(FVector(18, -50, 88), FVector(14, 10, 8), Dark, 0.f);                          // mikrofon
	UTextRenderComponent* Tx = NewObject<UTextRenderComponent>(this);
	Tx->SetupAttachment(RootComponent); Tx->SetRelativeLocation(FVector(14, 0, 150));
	Tx->SetText(FText::FromString(TEXT("SPRÁVA STANICE"))); Tx->SetTextRenderColor(FColor(255, 120, 20)); Tx->SetHorizontalAlignment(EHTA_Center);
	Tx->SetWorldSize(9.f); Tx->SetCollisionEnabled(ECollisionEnabled::NoCollision); Tx->RegisterComponent();
	Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetupAttachment(RootComponent); Lamp->SetRelativeLocation(FVector(40, 0, 130));
	Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(0.f); Lamp->SetAttenuationRadius(300.f);
	Lamp->SetLightColor(FLinearColor(0.3f, 1.f, 0.45f)); Lamp->SetCastShadows(false); Lamp->RegisterComponent();
	Voice = NewObject<UAudioComponent>(this); Voice->bAutoActivate = false; Voice->SetupAttachment(RootComponent); Voice->RegisterComponent();
}

void ALunarRadio::Records(TArray<FRec>& Out) const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	const int32 N = FMath::Clamp(Eco->GetLevel(RdCalls_N), 0, 8);
	const bool bTruth = N >= 7; // po přiznání: volající je mrtvý správce
	for (int32 I = 0; I < N; ++I)
	{
		Out.Add({ FString::Printf(TEXT("VO_Call_%d"), I + 1), FString::Printf(TEXT("DEN %d   %s"), I + 1, bTruth ? TEXT("TOMÁŠ  (zemřel 212. den)") : TEXT("Správa stanice")), RdCalls[I].Text, I + 1 });
	}
	const int32 Tp = Eco->GetLevel(FName(TEXT("lenka_tapes")));
	for (int32 I = 0; I < 3; ++I) { if (Tp & (1 << I)) { Out.Add({ FString::Printf(TEXT("VO_Tape_%d"), I + 1), FString::Printf(TEXT("KAZETA   %s"), RdTapeName[I]), ALunarBasement::TapeText(I), 0 }); } }
}

void ALunarRadio::PlayRec(const FRec& R)
{
	if (USoundBase* S = LunarAudio::Load(*R.Name)) { Voice->SetSound(S); Voice->SetVolumeMultiplier(LunarAudio::Mult(1)); Voice->Play(); SubT = S->GetDuration() + 0.5f; }
	else { SubT = 6.f; }
	Sub = R.Text;
	LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.3f, 1.2f);
}

// Tomášovy reakce na to, co hráč udělal (po ranním hovoru, každá jednou): úroveň, zvuk, titulek
namespace { struct FReact { const TCHAR* Level; const TCHAR* Snd; const TCHAR* Txt; };
	const FReact RdReact[4] = {
		{ TEXT("pod_seen"), TEXT("VO_React_1"), TEXT("Byl jsi v sedmičce. Tam se nechodí. To byla moje kapsle.") },
		{ TEXT("cellar_open"), TEXT("VO_React_2"), TEXT("Zmáčkl jsi to tlačítko. Říkal jsem ti, ať ho nemačkáš. Teď už víš, co je dole.") },
		{ TEXT("pills_used"), TEXT("VO_React_3"), TEXT("Bereš ty prášky. Já je bral taky. Pomáhají... jen chvíli.") },
		{ TEXT("outage_seen"), TEXT("VO_React_4"), TEXT("Ten výpadek nebyl porucha. Něco venku přerušilo kabel.") } }; }

void ALunarRadio::React()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	const int32 M = Eco->GetLevel(TEXT("react"));
	for (int32 I = 0; I < 4; ++I)
	{
		if ((M & (1 << I)) || Eco->GetLevel(RdReact[I].Level) <= 0) { continue; }
		Eco->SetLevel(TEXT("react"), M | (1 << I));
		PlayRec({ RdReact[I].Snd, TEXT(""), RdReact[I].Txt, 0 });
		return;
	}
}

void ALunarRadio::StartEnd()
{
	bOpen = false; EndStart = FPlatformTime::Seconds(); EndPhase = 0; EndPhaseAt = 0.f;
	if (Voice) { Voice->Stop(); Voice->bIsUISound = true; }                 // hraje i při pauze
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetIgnoreMoveInput(true); }
	UGameplayStatics::PlaySound2D(this, LunarAudio::Load(TEXT("SFX_Radio_Static")), 0.6f, 0.7f, 0.f, nullptr, nullptr, true);
	UGameplayStatics::SetGamePaused(GetWorld(), true);
}

void ALunarRadio::StopEnd()
{
	if (Voice) { Voice->Stop(); Voice->bIsUISound = false; }
	EndStart = 0.0;
	UGameplayStatics::SetGamePaused(GetWorld(), false);
}

void ALunarRadio::Call(int32 I)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || I < 0 || I > 7) { return; }
	Eco->SetLevel(RdCalls_N, FMath::Max(Eco->GetLevel(RdCalls_N), I + 1));
	RingT = 0.f; Playing = I;
}

void ALunarRadio::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (!Eco || !DN || Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; } // v kapitole DEN 1 rádio mlčí (Tomáš jsi ty)
	if (const ALunarIntro* In = ALunarIntro::Get(GetWorld()); In && In->InFilm()) { return; } // ne během úvodu
	// ráno (nový den, už světlo): správa stanice zavolá; jeden hovor na den, po osmém už jen šum
	const int32 Day = DN->GetDay();
	if (!DN->IsDark() && Day > Eco->GetLevel(RdDay)) { DayT += Dt; } else { DayT = 0.f; }
	if (DayT > 6.f && Eco->GetLevel(RdCalls_N) < 8)
	{
		DayT = 0.f; Eco->SetLevel(RdDay, Day);
		Call(Eco->GetLevel(RdCalls_N));
	}
	if (RingT >= 0.f) // vyzvánění: dvakrát pípne vysílačka, pak hlas (2D, „v přilbě“)
	{
		const float Was = RingT; RingT += Dt;
		for (const float At : { 0.f, 0.8f }) { if (Was <= At && RingT > At) { LunarAudio::Play2D(this, TEXT("blip_base"), 0.9f, 1.3f); } }
		if (Was < 1.8f && RingT >= 1.8f && Playing >= 0)
		{
			TArray<FRec> Rs; Records(Rs);
			if (Rs.IsValidIndex(Playing)) { PlayRec(Rs[Playing]); ReactT = SubT + 1.5f; } // po hovoru případně ještě reakce na tvoje činy
			Eco->ShowMessage(FText::FromString(TEXT("Rádio: správa stanice. Záznam najdeš u stanice v hale (E).")), 4.f, TEXT("blip_base"));
			RingT = -1.f;
		}
	}
	if (ReactT >= 0.f) { ReactT -= Dt; if (ReactT < 0.f) { React(); } }
	if (DN->IsDark() && !bOpen && SubT <= 0.f && RingT < 0.f && FMath::FRand() < Dt * 0.035f) // v noci u rádia: cizí kanál
	{
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (Pw && FVector::Dist(Pw->GetActorLocation(), GetActorLocation()) < 500.f)
		{
			static const TCHAR* Odd[4][2] = { { TEXT("VO_LenkaA_2"), TEXT("(cizí kanál)  ...ta-ta... ta... někdo zpívá pozpátku...") }, { TEXT("VO_Call_3"), TEXT("(cizí kanál)  ...zpomalený hlas: ...přežij... noc...") },
				{ TEXT("VO_Tape_2"), TEXT("(cizí kanál)  ...šum... dětská říkanka... zametač, zametač, kde máš tvář...") }, { TEXT("VO_Radio_3"), TEXT("(cizí kanál)  ...Tady základna Jižní pól... je tu někdo?...") } };
			const int32 K = FMath::RandRange(0, 3);
			LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.45f, 0.7f);
			if (USoundBase* S = LunarAudio::Load(Odd[K][0])) { UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation() + FVector(0, 0, 110), 0.5f, FMath::FRandRange(0.45f, 0.62f), FMath::FRandRange(0.f, 3.f), LunarAudio::Att(900.f)); }
			Sub = Odd[K][1]; SubT = 6.f;
		}
	}
	SubT -= Dt;
	if (Lamp) { Lamp->SetIntensity(Voice && Voice->IsPlaying() ? 3.f + 2.f * FMath::Sin(T * 14.f) : 0.6f); }
	if (bOpen) // panel záznamů
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		TArray<FRec> Rs; Records(Rs);
		if (PC && Rs.Num())
		{
			// výběr: vlastní hrana stisku (WasInputKeyJustPressed se v playtestu neprojevil), držení po 0,35 s opakuje
			static bool bPrevDn = false, bPrevUp = false; static float Rep = 0.f;
			const bool bDn = PC->IsInputKeyDown(EKeys::Down) || PC->IsInputKeyDown(EKeys::S), bUp = PC->IsInputKeyDown(EKeys::Up) || PC->IsInputKeyDown(EKeys::W);
			Rep = (bDn || bUp) ? Rep + Dt : 0.f;
			const bool bRep = Rep > 0.35f && FMath::Fmod(Rep, 0.12f) < Dt;
			if ((bDn && (!bPrevDn || bRep)) || PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) { Sel = (Sel + 1) % Rs.Num(); LunarAudio::Play2D(this, TEXT("blip_base"), 0.2f, 1.6f); }
			if ((bUp && (!bPrevUp || bRep)) || PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) { Sel = (Sel + Rs.Num() - 1) % Rs.Num(); LunarAudio::Play2D(this, TEXT("blip_base"), 0.2f, 1.4f); }
			bPrevDn = bDn; bPrevUp = bUp;
			Sel = FMath::Clamp(Sel, 0, Rs.Num() - 1);
			if (Eco->GetLevel(RdCalls_N) >= 7 && PC->WasInputKeyJustPressed(EKeys::P)) { StartEnd(); return; } // převzít směnu
			if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar)) { PlayRec(Rs[Sel]); if (Rs[Sel].Day == 0) { Eco->SetLevel(FName(TEXT("radio_tapes")), 1); } }
		}
		if (PC && (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace) || (PC->WasInputKeyJustPressed(EKeys::E) && T > 0.3f))) { bOpen = false; ClosedAt = GetWorld()->GetTimeSeconds(); if (Voice) { Voice->FadeOut(0.4f, 0.f); } SubT = 0.f; PC->SetIgnoreMoveInput(false); }
	}
}

bool ALunarRadio::Prompt(const FVector& P, FVector& At, FString& Label) const
{
	if (bOpen || FVector::Dist(P, GetActorLocation() + FVector(0, 0, 100)) > 260.f) { return false; }
	At = GetActorLocation() + FVector(0, 0, 190); Label = TEXT("Rádio: záznamy");
	return true;
}

bool ALunarRadio::Use(const FVector& P)
{
	FVector A; FString L;
	if (bOpen || GetWorld()->GetTimeSeconds() - ClosedAt < 0.4 || !Prompt(P, A, L)) { return false; }   // stejné E, které zavřelo, nesmí hned znovu otevřít
	bOpen = true; T = 0.f; Sel = 0;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetIgnoreMoveInput(true); }
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 2.f);
	return true;
}

bool ALunarRadio::CurrentTask(const UWorld* W, FString& Text, FString& Hint, bool& bDone)
{
	const ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	const int32 N = Eco ? Eco->GetLevel(RdCalls_N) : 0;
	if (N <= 0) { return false; }
	const int32 I = FMath::Min(N, 8) - 1;
	Text = RdCalls[I].Task; Hint = RdCalls[I].Hint;
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) ? *TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) : nullptr;
	switch (I)
	{
	case 0: bDone = Eco->GetDeliveredDust() > 0.0; break;
	case 1: bDone = Eco->GetLevel(RdHid) > 0; break;
	case 2: bDone = DN && DN->GetDay() > Eco->GetLevel(RdDay); break;
	case 3: bDone = false; if (Eco->GetLevel(FName(TEXT("cellar_open")))) { Text = TEXT("Správa stanice: NEmačkat tlačítko. (Zmáčkl jsi ho.)"); bDone = true; } break;
	case 4: bDone = Eco->GetLevel(FName(TEXT("lenka_free"))) > 0; if (bDone) { Text = TEXT("Správa stanice: neposlouchat zpěvačku. (Poslouchal jsi.)"); } break;
	case 5: bDone = Eco->bQueenSlain; break;
	default: bDone = false; break;
	}
	return true;
}

bool ALunarRadio::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !GEngine) { return false; }
	if (EndStart > 0.0) { return DrawEnd(H); }
	UFont* F = ALunarHUD::TermFont();
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	auto Wrap = [&](const FString& Tx, float Sc, float MaxW, TArray<FString>& Lines)
	{
		TArray<FString> Ws; Tx.ParseIntoArray(Ws, TEXT(" ")); FString Ln;
		for (const FString& Wd : Ws) { float Tw = 0.f, Th = 0.f; const FString Tr = Ln.IsEmpty() ? Wd : Ln + TEXT(" ") + Wd; H->GetTextSize(Tr, Tw, Th, F, Sc * S); if (Tw > MaxW && !Ln.IsEmpty()) { Lines.Add(Ln); Ln = Wd; } else { Ln = Tr; } }
		if (!Ln.IsEmpty()) { Lines.Add(Ln); }
	};
	if (SubT > 0.f && !Sub.IsEmpty() && !bOpen) // titulky hovoru dole (zelené jako vysílačka)
	{
		TArray<FString> Ls; Wrap(Sub, 0.66f, SX * 0.62f, Ls);
		float Y = SY - 220.f * S - Ls.Num() * 28.f * S;
		for (const FString& L : Ls) { float Tw = 0.f, Th = 0.f; H->GetTextSize(L, Tw, Th, F, 0.66f * S); H->DrawText(L, FLinearColor(0, 0, 0, 0.8f), (SX - Tw) * 0.5f + 2 * S, Y + 2 * S, F, 0.66f * S); H->DrawText(L, FLinearColor(0.55f, 1.f, 0.6f), (SX - Tw) * 0.5f, Y, F, 0.66f * S); Y += 28.f * S; }
	}
	if (!bOpen) { return false; }
	TArray<FRec> Rs; Records(Rs);
	const float W = 900.f * S, Hh = 470.f * S, X = (SX - W) * 0.5f, Y = (SY - Hh) * 0.5f;
	const FLinearColor Bg(0.01f, 0.03f, 0.015f, 0.96f), Gr(0.4f, 1.f, 0.5f), Dim(0.2f, 0.5f, 0.25f);
	H->DrawRect(FLinearColor(0, 0, 0, 0.6f), 0, 0, SX, SY);
	H->DrawRect(Gr * 0.5f, X - 3 * S, Y - 3 * S, W + 6 * S, Hh + 6 * S); H->DrawRect(Bg, X, Y, W, Hh);
	H->DrawText(TEXT("SPRÁVA STANICE  —  ZÁZNAMY"), Gr, X + 20 * S, Y + 14 * S, F, 0.8f * S);
	H->DrawText(TEXT("↑↓ vybrat   Enter přehrát   E zavřít"), Dim, X + W - 330 * S, Y + 20 * S, F, 0.5f * S);
	if (const ULunarEconomySubsystem* E7 = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); E7 && E7->GetLevel(RdCalls_N) >= 7) // po přiznání: nabídka převzít směnu
	{
		const float A = 0.55f + 0.45f * FMath::Sin(T * 2.5f);
		H->DrawText(TEXT("[P]  PŘEVZÍT SMĚNU"), FLinearColor(0.95f, 0.15f, 0.1f, A), X + W - 330 * S, Y + Hh - 44 * S, F, 0.7f * S);
	}
	if (Rs.Num() == 0) { H->DrawText(TEXT("Žádné záznamy. Správa stanice volá každé ráno."), Dim, X + 20 * S, Y + 70 * S, F, 0.62f * S); }
	const float LW = 330.f * S;
	for (int32 I = 0; I < Rs.Num(); ++I)
	{
		const float Ry = Y + 64 * S + I * 34 * S;
		if (I == Sel) { H->DrawRect(Gr * 0.25f, X + 14 * S, Ry - 3 * S, LW, 30 * S); }
		H->DrawText(Rs[I].Title, I == Sel ? Gr : Dim, X + 22 * S, Ry, F, 0.64f * S);
	}
	if (Rs.IsValidIndex(Sel))
	{
		TArray<FString> Ls; Wrap(Rs[Sel].Text, 0.72f, W - LW - 70 * S, Ls);
		float Ty = Y + 70 * S;
		for (const FString& L : Ls) { H->DrawText(L, Gr, X + LW + 40 * S, Ty, F, 0.72f * S); Ty += 34 * S; }
		if (Voice && Voice->IsPlaying()) { for (int32 K = 0; K < 32; ++K) { const float A = 0.3f + 0.7f * FMath::Abs(FMath::Sin(T * 9.f + K * 0.7f)) * FMath::FRand(); H->DrawRect(Gr * 0.8f, X + LW + 40 * S + K * 14 * S, Y + Hh - 40 * S - 30 * S * A, 9 * S, 30 * S * A); } } // vlny hlasu
	}
	for (float Ly = Y; Ly < Y + Hh; Ly += 3 * S) { H->DrawRect(FLinearColor(0, 0, 0, 0.18f), X, Ly, W, 1 * S); } // řádky obrazovky
	return true;
}

// lunar.radiotest: hovory 1-8 jeden po druhém (log úkolu), otevření záznamů, výběr a přehrání.
static FAutoConsoleCommandWithWorldAndArgs GRadioTest(TEXT("lunar.radiotest"), TEXT("Headless test of the morning radio calls"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false, bEnd = false; N = 0; bShot = Args.Contains(TEXT("shot")); bEnd = Args.Contains(TEXT("end"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarRadio* R = ALunarRadio::Get(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!R || !E) { UE_LOG(LogTemp, Display, TEXT("Lunar: radiotest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/radio_%02d_%s.png"), N, Nm), true, false); } };
			if (N == 1) { E->SetLevel(TEXT("calls"), 0); E->SetLevel(TEXT("call_day"), 99); }
			if (N >= 2 && N <= 9)
			{
				R->Call(N - 2);
				FString Tx, Hi; bool bDone = false; ALunarRadio::CurrentTask(W, Tx, Hi, bDone);
				UE_LOG(LogTemp, Display, TEXT("Lunar: radiotest call %d calls=%d task=%s done=%d"), N - 1, E->GetLevel(TEXT("calls")), *Tx, bDone);
			}
			if (N == 4) { Shot(TEXT("subtitle")); }
			if (N == 11) { if (APawn* Me = W->GetFirstPlayerController()->GetPawn()) { Me->SetActorLocation(R->GetActorLocation() + R->GetActorForwardVector() * 150.0 + FVector(0, 0, 100)); R->Use(Me->GetActorLocation()); } UE_LOG(LogTemp, Display, TEXT("Lunar: radiotest open=%d"), R->bOpen); Shot(TEXT("records")); }
			if (N == 12 && bEnd) { R->bTestEnd = true; E->SetLevel(TEXT("calls"), 8); R->StartEnd(); UE_LOG(LogTemp, Display, TEXT("Lunar: radiotest end started=%d"), R->IsEnding()); }
			if (N == 12 && bEnd) // hra stojí: časovač světa nejede, záběry a konec přes FTSTicker
			{
				static float Et = 0.f; Et = 0.f;
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WR = TWeakObjectPtr<ALunarRadio>(R)](float D) {
					const float Was = Et; Et += D;
					for (const float At : { 6.f, 18.f, 34.f }) { if (Was < At && Et >= At) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/radio_end_%02d.png"), static_cast<int32>(At)), true, false); UE_LOG(LogTemp, Display, TEXT("Lunar: radiotest end t=%.0f"), At); } }
					if (Et > 38.f) { if (ALunarRadio* R2 = WR.Get()) { R2->StopEnd(); } if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return false; }
					return true; }));
			}
			if (N == 13 && !bEnd) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

// Konec SPRÁVCE (hra stojí, čas reálný): tma a šum, pak tvůj první ranní hovor dalšímu zametači (stejná nahrávka jako kdysi tobě),
// Tomáš poděkuje a spis SPRÁVCE. Pak znovu načíst úroveň bez uložení (jako ostatní skryté konce).
bool ALunarRadio::DrawEnd(ALunarHUD* H)
{
	UCanvas* C = H->GetCv(); UFont* F = ALunarHUD::TermFont();
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f, Tm = static_cast<float>(FPlatformTime::Seconds() - EndStart);
	H->DrawRect(FLinearColor(0.f, 0.f, 0.f), 0, 0, SX, SY);
	auto Say = [&](const TCHAR* Snd, const TCHAR* Txt) { if (Voice) { if (USoundBase* Sn = LunarAudio::Load(Snd)) { Voice->SetSound(Sn); Voice->Play(); EndPhaseAt = Tm + Sn->GetDuration() + 1.5f; } else { EndPhaseAt = Tm + 6.f; } } Sub = Txt; };
	if (EndPhase == 0 && Tm > 2.5f) { EndPhase = 1; Say(TEXT("VO_Call_1"), RdCalls[0].Text); }
	else if (EndPhase == 1 && Tm > EndPhaseAt) { EndPhase = 2; Say(TEXT("VO_End_1"), TEXT("Díky, že jsi převzal směnu. Teď už můžu konečně spát.")); }
	else if (EndPhase == 2 && Tm > EndPhaseAt) { EndPhase = 3; EndPhaseAt = Tm; ALunarHUD::Achieve(6); }
	if (EndPhase == 1 || EndPhase == 2)
	{
		const FString Top = EndPhase == 1 ? TEXT("DEN 1   /   NA ORBITĚ SE PROBOUZÍ NOVÝ ZAMETAČ") : TEXT("TOMÁŠ");
		const FString Who = EndPhase == 1 ? TEXT("SPRÁVA STANICE (TY):") : TEXT("");
		float Tw = 0.f, Th = 0.f; H->GetTextSize(Top, Tw, Th, F, 1.0f * S);
		H->DrawText(Top, FLinearColor(0.45f, 0.45f, 0.45f), (SX - Tw) * 0.5f, SY * 0.28f, F, 1.0f * S);
		H->DrawText(Who, FLinearColor(0.3f, 1.f, 0.45f), SX * 0.12f, SY * 0.44f, F, 1.0f * S);
		const int32 N = FMath::Min(Sub.Len(), static_cast<int32>((Tm - (EndPhaseAt - (EndPhase == 1 ? 12.f : 6.f))) * 22.f) + 1);
		TArray<FString> Ws; Sub.Left(FMath::Max(0, N)).ParseIntoArray(Ws, TEXT(" "));
		FString Ln; float Ly = SY * 0.51f;
		for (const FString& W : Ws) { H->GetTextSize(Ln + TEXT(" ") + W, Tw, Th, F, 1.2f * S); if (Tw > SX * 0.76f && !Ln.IsEmpty()) { H->DrawText(Ln, FLinearColor(0.85f, 0.85f, 0.8f), SX * 0.12f, Ly, F, 1.2f * S); Ly += 50.f * S; Ln.Empty(); } Ln = Ln.IsEmpty() ? W : Ln + TEXT(" ") + W; }
		if (!Ln.IsEmpty()) { H->DrawText(Ln, FLinearColor(0.85f, 0.85f, 0.8f), SX * 0.12f, Ly, F, 1.2f * S); }
		for (float Y = 0; Y < SY; Y += 3 * S) { H->DrawRect(FLinearColor(0, 0, 0, 0.25f), 0, Y, SX, 1 * S); }
	}
	if (EndPhase == 3)
	{
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		const ALunarBellwether::FDossier D{ TEXT("ZÁZNAM Č. 04  /  SPRÁVA STANICE"), TEXT("STAV: VE SLUŽBĚ"), TEXT("SPRÁVCE"), TEXT("Převzal jsi směnu po Tomášovi."),
			TEXT("Každé ráno voláš dalšímu zametači."), TEXT("Nikdo z nich ti nevěří. Ty jsi taky nevěřil."), FString::Printf(TEXT("DEN %d    HOVORŮ: NEKONEČNO"), DN ? DN->GetDay() : 0) };
		if (ALunarBellwether::DrawDossier(H, SX, SY, Tm - EndPhaseAt, D) && !bTestEnd)
		{
			UGameplayStatics::SetGamePaused(GetWorld(), false);
			UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
		}
	}
	return true;
}
