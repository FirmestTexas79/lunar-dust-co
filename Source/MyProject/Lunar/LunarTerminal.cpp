#include "Lunar/LunarTerminal.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarScribe.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

namespace
{
	ALunarStation* TmHouse(UWorld* W) { for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { return St; } } return nullptr; }
	ADayNightDirector* TmDN(UWorld* W) { return TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr; }
	const FLinearColor TAmber(1.f, 0.62f, 0.16f), TPhos(0.95f, 0.86f, 0.62f), TDim(0.55f, 0.42f, 0.2f), TRed(1.f, 0.25f, 0.12f);
	// záznamy posádky: první je vždy čitelný, další se odemykají nalezenými věcmi dané osoby (bity lost)
	struct FLog { const TCHAR* Key; const TCHAR* Who; int32 Bit; const TCHAR* E[4]; };
	const FLog TmLogs[4] = {
		{ TEXT("TOMAS"), TEXT("TOMÁŠ K., velitel"), 0, { TEXT("DEN 1. Posádka kompletní. Lenka zpívá v sedmičce, Petr nosí šutry, Mirek ladí zametač. Klid."),
			TEXT("DEN 9. Na pólu zvoní zvon. Na pólu žádný zvon není."), TEXT("DEN 30. Petr něco ochutnal. Od té doby chodí chodbou, která tu není."),
			TEXT("DEN 211. Zbyl jsem sám. Kdo tohle čte: zavírej oboje dveře. A neodpovídej, když tě volá jménem.") } },
		{ TEXT("PETR"), TEXT("PETR, geolog"), 2, { TEXT("Vzorek M-17: houby z meteoritu svítí ve tmě. Chutnají jako kov a mléko."),
			TEXT("Lžička je zelená. Pod nehty taky."), TEXT("Chodba za vitrínou je delší než včera. Jdu se podívat, kam vede."), TEXT("[záznam pokračuje 6 hodin jen dýcháním]") } },
		{ TEXT("MIREK"), TEXT("MIREK, mechanik"), 6, { TEXT("Zametač Z-1 jede jako hodinky. Klíč od sedmičky zase někdo vzal."),
			TEXT("Na polaroidu stojí za námi pátý. Nikdo ho nefotil. Nikdo nás nefotil."), TEXT("Klepal někdo na komoru. Měl Petrův hlas. Petr spal vedle mě."),
			TEXT("Jano, jestli tohle dostaneš: prsten mám pořád. Je v něm prach.") } },
		{ TEXT("LENKA"), TEXT("LENKA BLUE, zpěvačka"), 4, { TEXT("Kapsle 7 má nejlepší akustiku na Měsíci. Večer koncert, kdo přijde, dostane kafe."),
			TEXT("Někdo mi v noci odpovídá. Stejnou melodií, o půl tónu níž."), TEXT("Zrcátko ukazuje víc lidí, než je v kapsli."),
			TEXT("Budu zpívat dál. Dokud zpívám, nepřijde.") } } };
}

ALunarTerminal::ALunarTerminal()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarTerminal* ALunarTerminal::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarTerminal>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarTerminal>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarTerminal::Build() // stůl s CRT monitorem a klávesnicí vedle nástěnky, čelem do haly
{
	ALunarStation* St = TmHouse(GetWorld());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!St || !Cube) { return; }
	bBuilt = true;
	const FTransform T = FTransform(FRotator(0.f, 90.f, 0.f), FVector(-170.f, LunarBase::HallY - 520.f, 0.f)) * St->GetActorTransform();   // stejný rámec jako nástěnka: lícem k -Y (v hale k +X)
	auto Part = [&](const FVector& L, const FVector& Sz, const FLinearColor& C, float Glow, bool bCol) {
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this); P->SetStaticMesh(Cube); P->SetupAttachment(RootComponent); P->RegisterComponent();
		P->SetWorldTransform(FTransform(FRotator::ZeroRotator, L, Sz) * T);
		P->SetCollisionProfileName(bCol ? TEXT("BlockAll") : TEXT("NoCollision")); LunarVisual::Tint(P, C, Glow); Parts.Add(P); return P; };
	const FLinearColor Steel(0.09f, 0.085f, 0.075f), Beige(0.42f, 0.38f, 0.3f);
	Part(FVector(0, 0, 74), FVector(1.3f, 0.75f, 0.05f), Steel, 0.f, true);                        // deska stolu
	for (const float X : { -58.f, 58.f }) { Part(FVector(X, 0, 37), FVector(0.06f, 0.65f, 0.74f), Steel, 0.f, true); }
	Part(FVector(0, 10, 104), FVector(0.52f, 0.46f, 0.42f), Beige, 0.f, true);                     // CRT skříň
	Part(FVector(0, 26, 98), FVector(0.36f, 0.2f, 0.3f), Beige, 0.f, false);                       // zadek obrazovky
	Screen = Part(FVector(0, -13.5f, 106), FVector(0.4f, 0.01f, 0.31f), TAmber, 2.5f, false);       // svítící sklo
	Part(FVector(0, -24, 77.5f), FVector(0.48f, 0.17f, 0.025f), Beige * 0.7f, 0.f, false);          // klávesnice
	Part(FVector(-34, -6, 80), FVector(0.06f, 0.06f, 0.1f), FLinearColor(0.1f, 1.f, 0.2f), 4.f, false);   // kontrolka
	Front = T.TransformPosition(FVector(0, -90, 0));
	UE_LOG(LogTemp, Display, TEXT("Lunar: terminal built front=%s"), *Front.ToCompactString());
}

void ALunarTerminal::Open()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Eco || !PC) { return; }
	LunarStationUi::Open(Eco, PC, 9); PC->bShowMouseCursor = false;   // 9 = terminál: postava nebere klávesy
	bOpen = true; OpenT = 0.f; Input.Reset(); Cmds = 0; CamT = 0.f;
	if (Lines.Num() == 0)
	{
		Say(TEXT("LUNAR DUST CO.  //  STANICE JIŽNÍ PÓL  //  TERMINÁL HALY  v2.12"));
		Say(TEXT("PŘIHLÁŠEN: ZAMETAČ (směna 212)"));
		Say(TEXT("Napiš POMOC a stiskni Enter. ESC zavře terminál."));
		Say(TEXT(""));
	}
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 2.2f);
}

void ALunarTerminal::Close()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (Eco && PC && Eco->StationMenu == 9) { LunarStationUi::Close(Eco, PC); }
	bOpen = false; GhostT = -1.f;
}

void ALunarTerminal::GhostNow() { GhostT = 0.5f; GhostStep = 0; }

void ALunarTerminal::Submit(const FString& Raw)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ALunarStation* St = TmHouse(GetWorld()); ADayNightDirector* DN = TmDN(GetWorld());
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Eco) { return; }
	Say(TEXT("> ") + Raw);   // přes frontu, ať je pořadí s výpisem předchozího příkazu správně
	const FString Full = Raw.TrimStartAndEnd().ToUpper();
	FString C, Arg;
	if (!Full.Split(TEXT(" "), &C, &Arg)) { C = Full; }
	Arg.TrimStartAndEndInline();
	++Cmds; CamT = 0.f;
	const int32 Lost = Eco->GetLevel(TEXT("lost"));
	if (C == TEXT("POMOC") || C == TEXT("HELP") || C == TEXT("?"))
	{
		Say(TEXT("STAV          stav stanice a tvůj"));
		Say(TEXT("POSADKA       seznam posádky"));
		Say(TEXT("ZAZNAM <jméno>  deník: TOMAS, PETR, MIREK, LENKA, ZAMETAC"));
		Say(TEXT("KAMERY        živý obraz z kamer nad vchody"));
		Say(TEXT("DVERE [ZAVRIT]  stav vchodů / zavřít všechno"));
		Say(TEXT("ZAPIS <text>  zapsat si poznámku (ZAZNAM ZAMETAC)"));
		Say(TEXT("SMAZ          vyčistit obrazovku       KONEC  odhlásit"));
	}
	else if (C == TEXT("STAV") || C == TEXT("STATUS"))
	{
		Say(FString::Printf(TEXT("DEN %d   %s   KREDITY %.0f kr"), DN ? DN->GetDay() : 0, DN && DN->IsDark() ? TEXT("NOC") : TEXT("DEN"), Eco->GetCredits()));
		Say(FString::Printf(TEXT("DORUČENO PRACHU  %.1f kg"), Eco->GetDeliveredDust()));
		if (Me) { Say(FString::Printf(TEXT("ZAMETAČ  životy %d  kyslík %d %%  baterka %d %%"), FMath::CeilToInt(Me->HP), FMath::RoundToInt(Me->O2), FMath::RoundToInt(Me->Battery))); }
		Say(FString::Printf(TEXT("NAPÁJENÍ  %s"), Eco->bEmergency ? TEXT("NOUZOVÉ (páka v dílně)") : TEXT("v pořádku")));
		if (Eco->GetLevel(TEXT("bell_contacts")) > 0) { Say(FString::Printf(TEXT("PSYCHICKÝ STAV  %d / 3  !!"), FMath::Max(0, 3 - Eco->GetLevel(TEXT("bell_contacts"))))); }
	}
	else if (C == TEXT("POSADKA") || C == TEXT("POSÁDKA") || C == TEXT("CREW"))
	{
		Say(TEXT("JMÉNO                 FUNKCE        STAV"));
		Say(TEXT("Tomáš K.              velitel       NEZNÁMÝ (rádio aktivní)"));
		Say(TEXT("Petr                  geolog        NEZNÁMÝ"));
		Say(TEXT("Mirek                 mechanik      NEZNÁMÝ"));
		Say(TEXT("Lenka Blue            zpěvačka      NEZNÁMÝ (kapsle 7)"));
		Say(TEXT("Zametač (ty)          úklid         AKTIVNÍ"));
		if (Eco->GetLevel(TEXT("glyphs")) >= 4) { Say(TEXT("# ? ? ? #              písař         AKTIVNÍ")); }
	}
	else if (C == TEXT("ZAZNAM") || C == TEXT("ZÁZNAM") || C == TEXT("LOG"))
	{
		const FString A = Arg.ToUpper().Replace(TEXT("Á"), TEXT("A")).Replace(TEXT("Š"), TEXT("S")).Replace(TEXT("Č"), TEXT("C"));
		if (A.StartsWith(TEXT("ZAMET")))
		{
			FString N; GConfig->GetString(TEXT("Lunar"), *FString::Printf(TEXT("TermNotes%d"), Eco->GetSlot()), N, GGameUserSettingsIni);
			TArray<FString> Ns; N.ParseIntoArray(Ns, TEXT("|"));
			if (Ns.Num() == 0) { Say(TEXT("Žádné poznámky. ZAPIS <text> přidá.")); }
			for (const FString& S : Ns) { Say(TEXT("  · ") + S); }
		}
		else
		{
			const FLog* L = nullptr; for (const FLog& X : TmLogs) { if (A.StartsWith(X.Key)) { L = &X; } }
			if (!L) { Say(TEXT("ZAZNAM TOMAS / PETR / MIREK / LENKA / ZAMETAC")); }
			else
			{
				const int32 Found = ((Lost >> L->Bit) & 1) + ((Lost >> (L->Bit + 1)) & 1);
				Say(FString::Printf(TEXT("=== DENÍK: %s ==="), L->Who));
				for (int32 K = 0; K < 1 + Found + (Found == 2 ? 1 : 0) && K < 4; ++K) { Say(L->E[K]); }
				if (Found < 2) { Say(TEXT("[ZBYTEK ZÁZNAMU POŠKOZEN. Klíč: osobní věci (Ztráty a nálezy).]")); }
			}
		}
	}
	else if (C == TEXT("KAMERY") || C == TEXT("CAM") || C == TEXT("KAMERA")) { Say(TEXT("KAM 1 / VCHOD    KAM 2 / SERVIS    (další příkaz obraz zavře)")); CamT = 1.f; }
	else if (C == TEXT("DVERE") || C == TEXT("DVEŘE") || C == TEXT("DOORS"))
	{
		if (St && (Arg.ToUpper().StartsWith(TEXT("ZAV")) || Arg.ToUpper().StartsWith(TEXT("CLOSE"))))
		{
			St->bDoorShut = true; St->bBackShut = true;
			if (!St->bOuterShut) { St->AirE(true, Eco); }
			Say(TEXT("ZAVÍRÁM VŠECHNY VCHODY... HOTOVO."));
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.5f, 0.6f);
		}
		else if (St)
		{
			Say(FString::Printf(TEXT("KOMORA vnitřní   %s"), St->bDoorShut ? TEXT("zavřeno") : TEXT("OTEVŘENO")));
			Say(FString::Printf(TEXT("KOMORA venkovní  %s   tlak %d %%"), St->bOuterShut ? TEXT("zavřeno") : TEXT("OTEVŘENO"), FMath::RoundToInt(St->AirP * 100.f)));
			Say(FString::Printf(TEXT("SERVISNÍ vchod   %s"), St->bBackShut ? TEXT("zavřeno") : TEXT("OTEVŘENO")));
			Say(ALunarStation::BaseDoorOpen(GetWorld()) ? TEXT("ZÁKLADNA NENÍ UTĚSNĚNÁ.") : TEXT("Základna utěsněná. Kyslík se doplňuje."));
		}
	}
	else if (C == TEXT("ZAPIS") || C == TEXT("ZÁPIS") || C == TEXT("NOTE"))
	{
		if (Arg.IsEmpty()) { Say(TEXT("ZAPIS <text>")); }
		else
		{
			FString N; GConfig->GetString(TEXT("Lunar"), *FString::Printf(TEXT("TermNotes%d"), Eco->GetSlot()), N, GGameUserSettingsIni);
			N += (N.IsEmpty() ? TEXT("") : TEXT("|")) + FString::Printf(TEXT("den %d: %s"), DN ? DN->GetDay() : 0, *Arg.Replace(TEXT("|"), TEXT("/")));
			GConfig->SetString(TEXT("Lunar"), *FString::Printf(TEXT("TermNotes%d"), Eco->GetSlot()), *N, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni);
			Say(TEXT("ZAPSÁNO."));
		}
	}
	else if (C == TEXT("SMAZ") || C == TEXT("CLS") || C == TEXT("CLEAR")) { Lines.Reset(); Queue.Reset(); Typing.Reset(); }
	else if (C == TEXT("KONEC") || C == TEXT("EXIT") || C == TEXT("ODHLASIT")) { Close(); return; }
	else if (C == TEXT("212")) { Say(TEXT("212 dní. 212 nocí. 212 zametačů?")); }
	else if (C == TEXT("PISAR") || C == TEXT("PÍSAŘ")) { Say(Eco->GetLevel(TEXT("glyphs")) > 0 ? TEXT("ON NENÍ VIDĚT. ON JE VIDĚT JEN PŘES SKLO.") : TEXT("NEZNÁMÝ PŘÍKAZ.")); }
	else if (C == TEXT("ZVON") || C == TEXT("BELL")) { Say(TEXT("NEPOSLOUCHEJ HO.")); }
	else if (C == TEXT("ELON")) { Say(TEXT("Odvoz objednán. Čekací doba: neznámá.")); }
	else { Say(TEXT("NEZNÁMÝ PŘÍKAZ. Zkus POMOC.")); }
	// od 3. dne se po druhém příkazu občas připojí někdo další (v noci vždy, ve dne jednou za čas)
	if (Cmds == 2 && GhostT < 0.f && DN && DN->GetDay() >= 3 && (DN->IsDark() || FMath::FRand() < 0.3f)) { GhostT = 2.5f; GhostStep = 0; }
}

void ALunarTerminal::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!bBuilt) { Build(); }
	if (!Eco || !PC || !Me || Eco->IsMenuOpen()) { return; }
	if (Screen) { Screen->SetVisibility(FMath::FRand() > 0.01f); }   // monitor občas blikne
	TickNight(Dt, Eco, Me);
	const bool bNear = bBuilt && FVector::Dist2D(Me->GetActorLocation(), Front) < 170.f && FMath::Abs(Me->GetActorLocation().Z - Front.Z) < 250.f;
	if (!bOpen)
	{
		if (bNear && Eco->StationMenu == 0 && PC->WasInputKeyJustPressed(EKeys::E)) { Open(); }
		return;
	}
	OpenT += Dt;
	if (Eco->StationMenu != 9) { bOpen = false; return; }
	// tisk fronty: znak po znaku (rychle), každý řádek zvlášť
	TypeAcc += Dt * 140.f;
	while (TypeAcc >= 1.f && (Queue.Num() || !Typing.IsEmpty()))
	{
		TypeAcc -= 1.f;
		if (Queue.Num() && Typing.Len() >= Queue[0].Len()) { Lines.Add(Queue[0]); Queue.RemoveAt(0); Typing.Reset(); continue; }
		if (Queue.Num()) { Typing = Queue[0].Left(Typing.Len() + 1); }
	}
	if (!Queue.Num()) { TypeAcc = 0.f; }
	while (Lines.Num() > 200) { Lines.RemoveAt(0); }
	// UŽIVATEL ???: připojí se, napíše vzkaz podle stavu hry, „sáhne“ ti do řádku a odpojí se
	if (GhostT >= 0.f)
	{
		GhostT -= Dt;
		if (GhostT < 0.f)
		{
			if (GhostStep == 0 && (Queue.Num() || !Typing.IsEmpty())) { GhostT = 0.3f; }   // počká, až se dotiskne výpis
			else if (GhostStep == 0)
			{
				ALunarStation* St = TmHouse(GetWorld()); ADayNightDirector* DN = TmDN(GetWorld());
				if (Eco->GetLevel(TEXT("scribe_end")) == 1) { GhostMsg = TEXT("jdi do kráteru. vezmi foťák."); }
				else if (DN && DN->IsDark() && ALunarStation::BaseDoorOpen(GetWorld())) { GhostMsg = TEXT("nech zavřeno. slyším tě až sem."); }
				else if (Eco->GetLevel(TEXT("knock_opened")) > 0) { GhostMsg = TEXT("nebyl to on. nikdy to není on."); }
				else if (Eco->GetLevel(TEXT("glyphs")) > 0 && Eco->GetLevel(TEXT("glyphs")) < 8) { GhostMsg = TEXT("čti, co píšu. dočti to."); }
				else { static const TCHAR* G[4] = { TEXT("kdo je u terminálu?"), TEXT("taky jsem tu zametal."), TEXT("neotvírej komoru, když klepe."), TEXT("vidím tě na kameře. otoč se.") }; GhostMsg = G[FMath::RandRange(0, 3)]; }
				Lines.Add(TEXT("")); Lines.Add(TEXT("*** UŽIVATEL ??? SE PŘIPOJIL ***")); GhostLine = Lines.Add(TEXT("???: "));
				LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.4f, 0.8f);
				GhostStep = 1; GhostT = 0.f; GhostTypeT = 0.f; Eco->SetLevel(TEXT("ghost_term"), Eco->GetLevel(TEXT("ghost_term")) + 1);
			}
			else if (GhostStep == 1) // píše pomalu, nepravidelně
			{
				if (!Lines.IsValidIndex(GhostLine)) { GhostT = -1.f; return; }
				const int32 N = Lines[GhostLine].Len() - 5;
				if (N < GhostMsg.Len()) { Lines[GhostLine] += GhostMsg.Mid(N, 1); GhostT = FMath::FRandRange(0.05f, 0.25f); LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.05f, 3.f); }
				else { GhostStep = 2; GhostT = 1.2f; GhostInput = Input; }
			}
			else if (GhostStep == 2) // tvůj řádek se sám přepíše
			{
				static const FString Hijack(TEXT("POMOZ MI"));
				if (Input.Len() < Hijack.Len() || !Input.Equals(Hijack.Left(Input.Len()))) { Input = Hijack.Left(Input.StartsWith(TEXT("POMOZ")) ? Input.Len() + 1 : 1); GhostT = 0.18f; }
				else { GhostStep = 3; GhostT = 1.5f; }
			}
			else { Input.Reset(); Lines.Add(TEXT("*** UŽIVATEL ??? SE ODPOJIL ***")); Lines.Add(TEXT("")); GhostT = -1.f; }
		}
	}
	// klávesnice (bez diakritiky, příkazy ji nepotřebují; diakritika v ZAPIS se nepíše)
	if (PC->WasInputKeyJustPressed(EKeys::Escape)) { Close(); return; }
	if (GhostStep == 2 && GhostT >= 0.f) { return; }
	static const FKey Keys[] = { EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z,
		EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	static const TCHAR Chars[] = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
	if (OpenT > 0.15f)
	{
		for (int32 I = 0; I < UE_ARRAY_COUNT(Keys); ++I) { if (PC->WasInputKeyJustPressed(Keys[I]) && Input.Len() < 60) { Input.AppendChar(Chars[I]); LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.06f, 3.2f); } }
		if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) && Input.Len() < 60) { Input.AppendChar(TEXT(' ')); }
		if (PC->WasInputKeyJustPressed(EKeys::Period)) { Input.AppendChar(TEXT('.')); }
		if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && Input.Len()) { Input.LeftChopInline(1); }
		if (PC->WasInputKeyJustPressed(EKeys::Enter) && !Input.IsEmpty() && !(GhostT >= 0.f && GhostStep >= 1)) { const FString C = Input; Input.Reset(); Submit(C); }
	}
}

void ALunarTerminal::TickNight(float Dt, ULunarEconomySubsystem* Eco, AMyProjectCharacter* Me)
{
	ADayNightDirector* DN = TmDN(GetWorld());
	if (!DN || ALunarDayOne::IsActive(GetWorld())) { return; }
	const bool bNight = DN->IsNight();
	if (bNight && !bWasNight) // soumrak: nula počítadel, první noc návod
	{
		bScribeSeen = bKnock = bOutage = false; DoorOpenS = 0.f; MinHP = Me->HP;
		Dust0 = Eco->GetDeliveredDust(); Film0 = Eco->GetLevel(TEXT("film")); Opened0 = Eco->GetLevel(TEXT("knock_opened"));
		if (Eco->GetLevel(TEXT("tut_night")) == 0) { TutStep = 0; TutT = 3.f; }
	}
	if (bNight)
	{
		if (const ALunarScribe* Sc = ALunarScribe::Get(GetWorld())) { bScribeSeen |= Sc->bActive; bKnock |= Sc->KnockT >= 0.f; }
		bOutage |= Eco->bEmergency;
		if (ALunarStation::BaseDoorOpen(GetWorld())) { DoorOpenS += Dt; }
		MinHP = FMath::Min(MinHP, Me->HP);
	}
	if (!bNight && bWasNight) // svítání: řádky do protokolu směny
	{
		ReportLines.Reset(); ReportDay = DN->GetDay();
		auto Add = [&](const FString& L, bool bBad) { ReportLines.Add(TPair<FString, bool>(L, bBad)); };
		Add(FString::Printf(TEXT("Doručeno prachu     %.1f kg"), Eco->GetDeliveredDust() - Dust0), false);
		Add(FString::Printf(TEXT("Neutěsněno          %d min"), FMath::RoundToInt(DoorOpenS / 60.f)), DoorOpenS > 60.f);
		Add(FString::Printf(TEXT("Výpadek proudu      %s"), bOutage ? TEXT("ANO") : TEXT("ne")), bOutage);
		if (bKnock) { Add(Eco->GetLevel(TEXT("knock_opened")) > Opened0 ? TEXT("Klepání na komoru   OTEVŘENO") : TEXT("Klepání na komoru   neotevřeno"), true); }
		if (bScribeSeen) { Add(TEXT("Kamery: pohyb bez tepla, 3 m vysoký"), true); }
		const int32 Shots = FMath::Max(0, Film0 - Eco->GetLevel(TEXT("film")));
		if (Shots > 0) { Add(FString::Printf(TEXT("Pořízeno fotek      %d"), Shots), false); }
		Add(FString::Printf(TEXT("Nejnižší životy     %d"), FMath::CeilToInt(MinHP)), MinHP < 40.f);
		if (DN->GetDay() >= 4 && FMath::FRand() < 0.3f) { Add(TEXT("POSÁDKA NA PALUBĚ   5"), true); }   // řádek, který tam nemá co dělat
		else { Add(TEXT("Posádka na palubě   1"), false); }
	}
	bWasNight = bNight;
	if (TutStep >= 0 && (TutT -= Dt) <= 0.f) // návod první noci: hlášky systému stanice jedna po druhé
	{
		static const TCHAR* Tut[6] = {
			TEXT("SYSTÉM STANICE: První noc. Zavři oba vchody (E u dveří). Přední má komoru: venkovní se otevře, až když jsou vnitřní zavřené."),
			TEXT("SYSTÉM STANICE: Kyslík se doplňuje jen v základně se zavřenými vchody. Láhev O2 je v panelu dole."),
			TEXT("SYSTÉM STANICE: Pavouci jdou na otevřené dveře. [L] baterka, PMB zbraň. V nouzi se schovej do skříňky (E)."),
			TEXT("SYSTÉM STANICE: Shift = sprint (výdrž). Oči v panelu = mysl: zvon ji bere, prášky [6] vrátí."),
			TEXT("SYSTÉM STANICE: Prach na hledí otřeš [V]. Ve tmě poslouchej: co neuvidíš, často uslyšíš."),
			TEXT("SYSTÉM STANICE: Terminál v hale u nástěnky ti řekne víc. Napiš POMOC.") };
		Eco->ShowMessage(FText::FromString(Tut[TutStep]), 8.f, TEXT("blip_base"));
		if (++TutStep >= 6) { TutStep = -1; Eco->SetLevel(TEXT("tut_night"), 1); } else { TutT = 10.f; }
	}
}

bool ALunarTerminal::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !GEngine) { return false; }
	UFont* F = ALunarHUD::TermFont();
	const float S = C->SizeY / 720.f, SX = C->SizeX, SY = C->SizeY;
	if (!bOpen)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const APawn* Me = PC ? PC->GetPawn() : nullptr;
		ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		if (Me && Eco && Eco->StationMenu == 0 && bBuilt && FVector::Dist2D(Me->GetActorLocation(), Front) < 170.f) { H->DrawText(TEXT("[E] Terminál"), TAmber, SX * 0.5f - 60.f * S, SY * 0.62f, F, 0.7f * S); }
		return false;
	}
	const float On = FMath::Clamp(OpenT / 0.35f, 0.f, 1.f), Fl = 0.96f + 0.04f * FMath::FRand();
	H->DrawRect(FLinearColor(0.01f, 0.008f, 0.004f, 1.f), 0, 0, SX, SY);
	const float Kh = FMath::Max(0.01f, On * On);                                                      // zapnutí: rozevření z čáry
	const float X0 = 70.f * S, Y0 = 50.f * S + (SY - 100.f * S) * 0.5f * (1.f - Kh), W = SX - 140.f * S, Hh = (SY - 100.f * S) * Kh;
	H->DrawRect(FLinearColor(0.06f, 0.035f, 0.01f, 1.f), X0, Y0, W, Hh);
	if (On < 1.f) { H->DrawRect(FLinearColor(1.f, 0.8f, 0.5f, 1.f - On), X0, Y0, W, Hh); return true; }
	const float Ls = 0.62f * S, LineH = 24.f * S;
	H->DrawText(TEXT("LUNAR DUST CO. // TERMINÁL HALY // UŽIVATEL: ZAMETAČ"), TAmber * Fl, X0 + 24.f * S, Y0 + 14.f * S, F, 0.7f * S);
	H->DrawRect(TDim, X0 + 24.f * S, Y0 + 44.f * S, W - 48.f * S, 2.f * S);
	TArray<FString> Show = Lines; if (Queue.Num()) { Show.Add(Typing); }
	const bool bCam = CamT > 0.f; ALunarStation* St = TmHouse(GetWorld());
	const int32 MaxL = FMath::Max(4, static_cast<int32>((Hh - 120.f * S - (bCam ? 230.f * S : 0.f)) / LineH));
	const int32 From = FMath::Max(0, Show.Num() - MaxL);
	float Y = Y0 + 56.f * S;
	for (int32 I = From; I < Show.Num(); ++I)
	{
		const FString& L = Show[I];
		const bool bGhost = L.StartsWith(TEXT("***")) || L.StartsWith(TEXT("???")), bMine = L.StartsWith(TEXT("> "));
		const FLinearColor Col = bGhost ? TRed : bMine ? TAmber : TPhos;
		const float Jit = bGhost ? FMath::FRandRange(-1.5f, 1.5f) * S : 0.f;
		H->DrawText(L, FLinearColor(0.f, 0.f, 0.f, 0.6f), X0 + 26.f * S + Jit + 1.5f * S, Y + 1.5f * S, F, Ls);
		H->DrawText(L, Col * Fl, X0 + 26.f * S + Jit, Y, F, Ls);
		Y += LineH;
	}
	if (bCam && St) // dva živé obrazy z kamer nad vchody
	{
		for (int32 K = 0; K < FMath::Min(2, St->Cams.Num()); ++K)
		{
			if (UTextureRenderTarget2D* RT = St->Cams[K] ? Cast<UTextureRenderTarget2D>(St->Cams[K]->TextureTarget) : nullptr)
			{
				const float CX = X0 + 26.f * S + K * 380.f * S, CY = Y + 6.f * S;
				St->Cams[K]->CaptureScene();
				H->DrawRect(TDim, CX - 3.f * S, CY - 3.f * S, 366.f * S, 214.f * S);
				H->DrawTexture(RT, CX, CY, 360.f * S, 208.f * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 0.85f, 0.6f));
				H->DrawText(K == 0 ? TEXT("KAM 1 / VCHOD") : TEXT("KAM 2 / SERVIS"), TAmber, CX + 8.f * S, CY + 6.f * S, F, 0.55f * S);
			}
		}
	}
	const FString Prompt = TEXT("> ") + Input + (FMath::Fmod(OpenT, 1.f) < 0.5f ? TEXT("_") : TEXT(""));
	H->DrawText(Prompt, TAmber * Fl, X0 + 26.f * S, Y0 + Hh - 46.f * S, F, 0.7f * S);
	H->DrawText(TEXT("ESC zavřít"), TDim, X0 + W - 130.f * S, Y0 + Hh - 40.f * S, F, 0.5f * S);
	for (float Yy = Y0; Yy < Y0 + Hh; Yy += 3.f * S) { H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.22f), X0, Yy, W, S); }   // scanlines
	const float Band = Y0 + FMath::Fmod(OpenT * 120.f * S, Hh);
	H->DrawRect(FLinearColor(1.f, 0.75f, 0.35f, 0.04f), X0, Band, W, 40.f * S);
	for (int32 K = 0; K < 8; ++K) { const float E = (4.f + K * 7.f) * S; H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.07f), X0, Y0, E, Hh); H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.07f), X0 + W - E, Y0, E, Hh); }   // zaoblené okraje obrazovky
	return true;
}

// lunar.termtest [shot]: hráč k terminálu, příkazy, kamery, UŽIVATEL ???, ranní protokol
static FAutoConsoleCommandWithWorldAndArgs GTermTest(TEXT("lunar.termtest"), TEXT("Hall terminal test"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarTerminal* Tm = ALunarTerminal::Get(W); APlayerController* PC = W->GetFirstPlayerController(); APawn* Me = PC ? PC->GetPawn() : nullptr;
			if (!Tm || !Me) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/term_%02d_%s.png"), N, Nm), true, false); };
			ALunarStation* St = TmHouse(W);
			if (N == 1 && St) { const FTransform T = FTransform(FRotator(0.f, 90.f, 0.f), FVector(-170.f, LunarBase::HallY - 520.f, 0.f)) * St->GetActorTransform(); const FVector P = T.TransformPosition(FVector(0, -260, 120)); Me->SetActorLocation(P); }
			if (N == 2 && St) { const FTransform T = FTransform(FRotator(0.f, 90.f, 0.f), FVector(-170.f, LunarBase::HallY - 520.f, 0.f)) * St->GetActorTransform(); const float Yw = (T.TransformPosition(FVector(0, 0, 100)) - Me->GetActorLocation()).Rotation().Yaw; PC->SetControlRotation(FRotator(-12.f, Yw, 0.f)); Me->SetActorRotation(FRotator(0.f, Yw, 0.f)); }
			if (N == 3) { Shot(TEXT("desk")); UE_LOG(LogTemp, Display, TEXT("Lunar: termtest me=%s yaw=%.0f"), *Me->GetActorLocation().ToCompactString(), PC->GetControlRotation().Yaw); }
			if (N == 4) { Tm->Open(); }
			if (N == 5) { Tm->Submit(TEXT("POMOC")); }
			if (N == 6) { Tm->Submit(TEXT("ZAZNAM TOMAS")); Tm->Submit(TEXT("DVERE")); }
			if (N == 7) { Shot(TEXT("text")); Tm->Submit(TEXT("KAMERY")); }
			if (N == 8) { Shot(TEXT("cams")); Tm->Submit(TEXT("POSADKA")); Tm->GhostNow(); }
			if (N == 13) { Shot(TEXT("ghost")); }
			if (N == 14) { Tm->Close(); }
			if (N == 15) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));
