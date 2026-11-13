#include "Lunar/LunarDiary.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarIntro.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/DayNightDirector.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FName DyMask(TEXT("diary"));
	struct FEntry { const TCHAR* Title; const TCHAR* Text; };
	// pořadí = pořadí v deníku; podmínky v ALunarDiary::Cond
	const FEntry DyEntries[] = {
		{ TEXT("Den 1. Nástup"), TEXT("Smlouva na devadesát dní: zametat prach na Měsíci, placeno od kila. Základna je prázdná, ale jídlo v automatu je čerstvé. Kdo ho tam doplňuje? Prý jsem tu poslední. Hlavně neztratit klíče.") },
		{ TEXT("První noc"), TEXT("Jakmile zapadlo Slunce, něco začalo klapat. Spousta nohou. Na Měsíci prý nic nežije. Prý.") },
		{ TEXT("Houba z meteoritu"), TEXT("Z meteoritu vyrostla houba. Svítí a je teplá. Dal jsem ji do vitríny k ostatním vzorkům. Nebudu ji jíst. Rozhodně ji nebudu jíst.") },
		{ TEXT("Někdo na obzoru"), TEXT("Na obzoru někdo stál. Vysoký. Moc vysoký. Mrkl jsem a byl blíž. Vysílačka u toho chvíli opakovala moje vlastní kroky.") },
		{ TEXT("Ruka a hvězdy"), TEXT("Chytil mě. Pamatuju si ruku a hvězdy tam, kde by měl mít obličej. Probudil jsem se bez prachu a bez kusu výplaty. A nemůžu si vzpomenout na mámino jméno. Určitě to přejde.") },
		{ TEXT("Sklep"), TEXT("Pod základnou je výtah, pod výtahem sklep, ve sklepě klec a v kleci zpěvačka v modrých flitrech. Říká, že ji tam zavřel Tomáš. Normální úterý.") },
		{ TEXT("Kazeta z garáže"), TEXT("Takže Tomáš byl správce. A klec nebyl trest, byla to karanténa. Před čím? Před písní? Před zvonem?") },
		{ TEXT("Kazeta z haly"), TEXT("Zkoušel jsem si vzpomenout na mámino jméno. Pořád nic. Začal jsem si u práce pobrukovat.") },
		{ TEXT("Kazeta z pláně"), TEXT("Vysávám je. Celou dobu je vysávám, lisuju do kostek a prodávám po kilech. A firma mi za to platí bonusy.") },
		{ TEXT("Prázdná klec"), TEXT("Zhasla světla, a když se rozsvítila, klec byla prázdná. Zamčená zevnitř. Na podlaze trocha modrého třpytu. Zametl jsem ho. Zvyk.") },
		{ TEXT("Útržek u vitríny"), TEXT("„Vzorky z meteoritů NEJÍST. Petr jeden v noci ochutnal a pak šel spát do chodby, která tady není. Ráno jsme našli jen jeho skafandr.“  Kdo tu sakra byl Petr?") },
		{ TEXT("Útržek u páky"), TEXT("„Když v noci zvoní, stáhni nouzovou páku. Tma uvnitř je lepší než to, co je venku. Ve tmě tě nehledá.“  Někdo to psal hodně roztřeseně.") },
		{ TEXT("Útržek od údržby"), TEXT("„Údržba: tlačítko ve skříňce za VYLEPŠENÍM jede jen dolů. Nápis na něm je hloupý, ale funguje. NEKRMIT.“  Co nekrmit?") },
		{ TEXT("Útržek z garáže"), TEXT("„Na odvrácené straně je trůn. Kdo ho vyčistí, dostane od firmy prémii 8 000. Zatím si pro ni nikdo nepřišel.“  Prémie je prémie.") },
		{ TEXT("Útržek ze skříně"), TEXT("„Ve skříni nedýchej. Slyší dech. Slyší i srdce, ale s tím nic neuděláš.“  Psáno zevnitř, na dvířkách.") },
	};
	const FName DyNotes(TEXT("notes"));
	constexpr int32 DyNote0 = 10;   // první útržek v DyEntries
	constexpr int32 DyN = UE_ARRAY_COUNT(DyEntries);
	const FLinearColor DyPaper(0.78f, 0.72f, 0.58f), DyInk(0.07f, 0.055f, 0.04f), DyFaded(0.32f, 0.27f, 0.2f), DyRed(0.5f, 0.06f, 0.04f);
}

ALunarDiary::ALunarDiary() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = false; }

ALunarDiary* ALunarDiary::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarDiary>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarDiary>(const_cast<UWorld*>(W)) : nullptr;
}

int32 ALunarDiary::Mask() const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	return Eco ? Eco->GetLevel(DyMask) : 0;
}

bool ALunarDiary::Cond(int32 Id) const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const ALunarBasement* Bs = ALunarBasement::Get(GetWorld());
	auto Lv = [&](const TCHAR* N) { return Eco ? Eco->GetLevel(FName(N)) : 0; };
	switch (Id)
	{
	case 0: return true;
	case 1: return DN && DN->IsNight();
	case 2: return Lv(TEXT("shrooms")) > 0;
	case 3: return Lv(TEXT("bell_met")) > 0 || Lv(TEXT("bell_contacts")) > 0;
	case 4: return Lv(TEXT("bell_contacts")) > 0;
	case 5: return (Bs && Bs->bUnlocked) || Lv(TEXT("cellar_open")) > 0;
	case 6: case 7: case 8: return (Lv(TEXT("lenka_tapes")) & (1 << (Id - 6))) != 0;
	case 9: return Lv(TEXT("lenka_free")) > 0;
	case 10: case 11: case 12: case 13: case 14: return (Lv(TEXT("notes")) & (1 << (Id - DyNote0))) != 0;
	default: return false;
	}
}

void ALunarDiary::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->WasInputKeyJustPressed(EKeys::J)) { bOpen = !bOpen; Scroll = 0.f; NewestId = -1; LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 1.8f); }
	if (bOpen && PC && (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::BackSpace))) { bOpen = false; }
	if (bOpen && PC) { Scroll += (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f) - (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f); Scroll = FMath::Max(0.f, Scroll); }
	if (!bNotesPlaced && GetWorld()->GetTimeSeconds() > 2.5f) { PlaceNotes(); }
	if (Reading >= 0) { ReadT += Dt; if (ReadT > 0.4f && PC && (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::BackSpace) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))) { Reading = -1; } }
	PollT -= Dt;
	if (const ALunarIntro* In = ALunarIntro::Get(GetWorld()); In && In->InFilm()) { return; } // během úvodu nic nehlásit
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (PollT > 0.f || !Eco) { return; }
	PollT = 1.f;
	int32 M = Eco->GetLevel(DyMask);
	const bool bSilent = bFirst && M != 0; // po načtení hry: dohnat zápisy bez hlášení
	bFirst = false;
	for (int32 I = 0; I < DyN; ++I)
	{
		if ((M & (1 << I)) || !Cond(I)) { continue; }
		M |= 1 << I; Eco->SetLevel(DyMask, M);
		if (!bSilent) { NewestId = I; Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Nový zápis v deníku: %s   [J]"), DyEntries[I].Title)), 5.f); LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.25f, 2.2f); }
		break; // jeden zápis za vteřinu, ať se hlášení nepřepisují
	}
}

bool ALunarDiary::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (C && GEngine && Reading >= 0 && !bOpen) // čtení útržku: papír uprostřed obrazovky
	{
		UFont* Fn = ALunarHUD::TermFont();
		FRandomStream Rs(Reading * 131 + 7);                                            // každý útržek vypadá jinak, ale pořád stejně
		const float S = C->SizeY / 720.f, W = 640.f * S;
		FString Body = DyEntries[DyNote0 + Reading].Text;
		int32 Q = INDEX_NONE; if (Body.FindLastChar(TCHAR(0x201C), Q)) { Body = Body.Left(Q + 1); }          // jen text papíru, bez komentáře hrdiny
		TArray<FString> Words, Lines; Body.ParseIntoArray(Words, TEXT(" "));
		{ FString Ln; for (const FString& Wd : Words) { float Tw = 0.f, Th = 0.f; H->GetTextSize(Ln + TEXT(" ") + Wd, Tw, Th, Fn, 1.0f * S); if (Tw > W - 90.f * S && !Ln.IsEmpty()) { Lines.Add(Ln); Ln.Empty(); } Ln = Ln.IsEmpty() ? Wd : Ln + TEXT(" ") + Wd; } if (!Ln.IsEmpty()) { Lines.Add(Ln); } }
		const float Hh = FMath::Max(360.f * S, (150.f + Lines.Num() * 40.f) * S), X = (C->SizeX - W) * 0.5f, Y = (C->SizeY - Hh) * 0.5f;
		H->DrawRect(FLinearColor(0, 0, 0, 0.72f), 0, 0, C->SizeX, C->SizeY);
		H->DrawRect(FLinearColor(0, 0, 0, 0.5f), X + 10 * S, Y + 12 * S, W, Hh);                                   // stín
		H->DrawRect(FLinearColor(0.86f, 0.83f, 0.73f), X, Y, W, Hh);                                                // papír
		for (int32 K = 0; K < 26; ++K) { const float Tx = X + K * W / 26.f, Th = Rs.FRandRange(2.f, 11.f) * S; H->DrawRect(FLinearColor(0, 0, 0, 0.72f), Tx, Y - 1.f, W / 26.f + 1.f, Th); }   // utržený horní okraj
		for (int32 K = 0; K < 900; ++K) { const float Gx = X + Rs.FRand() * W, Gy = Y + Rs.FRand() * Hh; H->DrawRect(FLinearColor(0.45f, 0.38f, 0.28f, Rs.FRandRange(0.05f, 0.16f)), Gx, Gy, 2.f * S, 2.f * S); } // zrno
		H->DrawRect(FLinearColor(0.6f, 0.55f, 0.45f, 0.35f), X, Y + Hh * Rs.FRandRange(0.4f, 0.6f), W, 2.f * S);   // přeložení
		H->DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.18f), X, Y + Hh * 0.5f + 2.f * S, W, 2.f * S);
		for (float Ly0 = Y + 112.f * S; Ly0 < Y + Hh - 50.f * S; Ly0 += 40.f * S) { H->DrawRect(FLinearColor(0.35f, 0.45f, 0.6f, 0.22f), X + 24 * S, Ly0, W - 48 * S, 1.f * S); }      // linky
		H->DrawRect(FLinearColor(0.75f, 0.2f, 0.2f, 0.3f), X + 60 * S, Y + 70 * S, 1.5f * S, Hh - 90 * S);                                                                        // okraj
		{ const float Cx = X + W * Rs.FRandRange(0.65f, 0.85f), Cy = Y + Hh * Rs.FRandRange(0.55f, 0.8f), R = 46.f * S;                                                       // kroužek od hrnku
		  for (int32 K = 0; K < 72; ++K) { const float A = K * 2.f * PI / 72.f; H->DrawRect(FLinearColor(0.5f, 0.35f, 0.18f, 0.22f), Cx + FMath::Cos(A) * R, Cy + FMath::Sin(A) * R, 4.f * S, 4.f * S); } }
		H->DrawRect(FLinearColor(0.55f, 0.55f, 0.6f), X + 40 * S, Y - 14 * S, 12 * S, 54 * S); H->DrawRect(FLinearColor(0.86f, 0.83f, 0.73f), X + 43 * S, Y - 8 * S, 6 * S, 40 * S); // sponka
		H->DrawText(FString::Printf(TEXT("SPIS %02d / ÚDRŽBA ZÁKLADNY"), Reading + 3), DyFaded, X + 76 * S, Y + 26 * S, Fn, 0.55f * S);
		{ const FString St = Reading % 2 ? TEXT("DŮVĚRNÉ") : TEXT("NEODESÍLAT"); float Sw = 0.f, Sh = 0.f; H->GetTextSize(St, Sw, Sh, Fn, 1.1f * S);   // razítko v rámečku
		  const float Sx = X + W - Sw - 50 * S, Sy = Y + 18 * S; const FLinearColor Rc(0.7f, 0.08f, 0.06f, 0.55f);
		  H->DrawText(St, Rc, Sx, Sy, Fn, 1.1f * S);
		  for (const FVector4f& Rb : { FVector4f(Sx - 8 * S, Sy - 4 * S, Sw + 16 * S, 3 * S), FVector4f(Sx - 8 * S, Sy + Sh + 1 * S, Sw + 16 * S, 3 * S), FVector4f(Sx - 8 * S, Sy - 4 * S, 3 * S, Sh + 8 * S), FVector4f(Sx + Sw + 5 * S, Sy - 4 * S, 3 * S, Sh + 8 * S) }) { H->DrawRect(Rc, Rb.X, Rb.Y, Rb.Z, Rb.W); } }
		float Ly = Y + 80.f * S;
		for (const FString& L : Lines) { H->DrawText(L, DyInk * Rs.FRandRange(0.8f, 1.2f), X + 74.f * S + Rs.FRandRange(-3.f, 3.f) * S, Ly + Rs.FRandRange(-2.f, 2.f) * S, Fn, 1.0f * S); Ly += 40.f * S; }
		H->DrawText(TEXT("[E] odložit   (zapsáno v deníku, J)"), FLinearColor(0.8f, 0.78f, 0.7f), X, Y + Hh + 18.f * S, Fn, 0.7f * S);
		return true;
	}
	if (!bOpen || !C || !GEngine) { return false; }
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarBasement* Bs = ALunarBasement::Get(GetWorld());
	UFont* F = ALunarHUD::TermFont();
	const float S = C->SizeY / 720.f, W = 1040.f * S, Hh = 600.f * S, X = (C->SizeX - W) * 0.5f, Y = (C->SizeY - Hh) * 0.5f, Pg = W * 0.5f;
	auto TW = [&](const FString& T, float Sc) { float Tw = 0.f, Th = 0.f; H->GetTextSize(T, Tw, Th, F, Sc * S); return Tw; };
	// zalomení textu do šířky; vrací y pod posledním řádkem
	auto Para = [&](const FString& T, float Px, float Py, float MaxW, float Sc, const FLinearColor& Col, bool bDraw = true)
	{
		TArray<FString> Words; T.ParseIntoArray(Words, TEXT(" "));
		FString Line; const float Lh = 34.f * Sc * S;
		for (const FString& Wd : Words)
		{
			const FString Try = Line.IsEmpty() ? Wd : Line + TEXT(" ") + Wd;
			if (TW(Try, Sc) > MaxW && !Line.IsEmpty()) { if (bDraw) { H->DrawText(Line, Col, Px, Py, F, Sc * S); } Py += Lh; Line = Wd; }
			else { Line = Try; }
		}
		if (!Line.IsEmpty()) { if (bDraw) { H->DrawText(Line, Col, Px, Py, F, Sc * S); } Py += Lh; }
		return Py;
	};
	H->DrawRect(FLinearColor(0, 0, 0, 0.75f), 0, 0, C->SizeX, C->SizeY);
	H->DrawRect(FLinearColor(0.16f, 0.1f, 0.07f), X - 14 * S, Y - 14 * S, W + 28 * S, Hh + 28 * S);   // desky
	H->DrawRect(DyPaper, X, Y, W, Hh);
	H->DrawRect(FLinearColor(0.6f, 0.54f, 0.42f), X + Pg - 2 * S, Y, 4 * S, Hh);                      // hřbet
	for (float Gy = Y + 70 * S; Gy < Y + Hh - 10 * S; Gy += 22.f * S) { H->DrawRect(FLinearColor(0.55f, 0.6f, 0.68f, 0.18f), X + 20 * S, Gy, W - 40 * S, 1.f * S); } // linky
	// levá strana: úkoly
	float Ly = Y + 22 * S;
	H->DrawText(TEXT("DENÍK"), DyInk, X + 28 * S, Ly, F, 1.f * S);
	H->DrawText(TEXT("[J] zavřít   kolečko: listovat"), DyFaded, X + Pg - 260 * S, Ly + 10 * S, F, 0.5f * S);
	Ly += 56 * S;
	H->DrawText(TEXT("Co dělat"), DyRed, X + 28 * S, Ly, F, 0.72f * S); Ly += 34 * S;
	auto Task = [&](const FString& T, bool bDone, const FString& Hint)
	{
		H->DrawRect(DyInk, X + 30 * S, Ly + 4 * S, 14 * S, 14 * S); H->DrawRect(DyPaper, X + 32 * S, Ly + 6 * S, 10 * S, 10 * S);
		if (bDone) { H->DrawLine(X + 31 * S, Ly + 10 * S, X + 37 * S, Ly + 17 * S, DyRed, 2.5f * S); H->DrawLine(X + 37 * S, Ly + 17 * S, X + 47 * S, Ly + 1 * S, DyRed, 2.5f * S); }
		Ly = Para(T, X + 56 * S, Ly, Pg - 90 * S, 0.68f, bDone ? DyFaded : DyInk);
		if (!Hint.IsEmpty() && !bDone) { Ly = Para(Hint, X + 56 * S, Ly, Pg - 90 * S, 0.56f, DyFaded); }
		Ly += 8 * S;
	};
	const int32 Tapes = Eco ? Eco->GetLevel(FName(TEXT("lenka_tapes"))) : 0, NT = (Tapes & 1) + ((Tapes >> 1) & 1) + ((Tapes >> 2) & 1);
	const bool bCellar = (Bs && Bs->bUnlocked) || (Eco && Eco->GetLevel(FName(TEXT("cellar_open"))));
	const bool bFree = Eco && Eco->GetLevel(FName(TEXT("lenka_free")));
	Task(TEXT("Uklidit Měsíc od prachu a dostat zaplaceno."), false, TEXT("Zóny na mapě (M). Prach vysypat do přijímače, prodat tlačítkem."));
	Task(TEXT("Přežít noc."), false, TEXT("V noci jdou pavouci. Věže pomáhají. Základna je bezpečnější než pláň."));
	{ FString Tx, Hi; bool bD = false; if (ALunarRadio::CurrentTask(GetWorld(), Tx, Hi, bD)) { Task(Tx, bD, Hi + TEXT("  (rádio v hale)")); } } // úkol z ranního hovoru
	if (bCellar) { Task(TEXT("Promluvit s Lenkou ve sklepě."), Eco && Eco->GetLevel(FName(TEXT("lenka_talk"))) > 0, TEXT("Výtah v hale, tlačítko ve skříňce za VYLEPŠENÍM.")); }
	if (Eco && Eco->GetLevel(FName(TEXT("lenka_talk"))) > 0)
	{
		Task(FString::Printf(TEXT("Najít Lenčiny kazety (%d/3)."), NT), NT >= 3, FString::Printf(TEXT("%s%s%s"), (Tapes & 1) ? TEXT("") : TEXT("V garáži. "), (Tapes & 2) ? TEXT("") : TEXT("V hale u výtahu. "), (Tapes & 4) ? TEXT("") : TEXT("Venku, kde svítí modrá.")));
		if (NT >= 3) { Task(TEXT("Vrátit se za Lenkou."), bFree, TEXT("Má ještě co říct.")); }
	}
	// pravá strana: zápisy, nejnovější nahoře (listuje se kolečkem)
	const int32 M = Mask();
	float Ry = Y + 28 * S;
	H->DrawText(TEXT("Zápisy"), DyRed, X + Pg + 28 * S, Ry, F, 0.72f * S); Ry += 40 * S;
	int32 Skip = static_cast<int32>(Scroll);
	for (int32 I = DyN - 1; I >= 0; --I)
	{
		if (!(M & (1 << I))) { continue; }
		if (Skip-- > 0) { continue; }
		if (Ry > Y + Hh - 60 * S) { H->DrawText(TEXT("…"), DyFaded, X + W - 50 * S, Y + Hh - 40 * S, F, 0.8f * S); break; }
		H->DrawText(DyEntries[I].Title, I == NewestId ? DyRed : DyInk, X + Pg + 28 * S, Ry, F, 0.64f * S); Ry += 30 * S;
		FString Body = DyEntries[I].Text;
		if (I >= 6 && I <= 8) { Body = FString(ALunarBasement::TapeText(I - 6)) + TEXT("  ") + Body; }
		Ry = Para(Body, X + Pg + 28 * S, Ry, Pg - 60 * S, 0.6f, DyInk) + 18 * S;
	}
	return true;
}

// ---------- útržky spisů ----------
#include "Lunar/LunarStation.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"

void ALunarDiary::PlaceNotes()
{
	bNotesPlaced = true;
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Pl) { return; }
	const ALunarStation* House = nullptr; for (const ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3) { House = St; } }
	const ALunarBellwether* Bw = ALunarBellwether::Get(GetWorld());
	TArray<ALunarHideSpot*> Hs; for (ALunarHideSpot* S : TActorRange<ALunarHideSpot>(GetWorld())) { Hs.Add(S); }
	const FVector Pole = Pl->PoleTop();
	const FVector Spots[5] = {
		House ? House->ShelfAt() + FVector(0, 0, -120) : Pole,                                                   // pod vitrínou
		Bw ? Bw->LeverLocation() + FVector(90, 60, 0) : Pole,                                                     // u nouzové páky
		House ? House->LockerButton() + FVector(140, -80, -100) : Pole,                                          // před skříňkou za VYLEPŠENÍM
		Pole + LunarBase::Garage + FRotator(0, 90, 0).RotateVector(FVector(-330.0, -300.0, 0.0)),                // garáž, druhý kout
		Hs.IsValidIndex(1) ? Hs[1]->Mouth() - Hs[1]->GetActorUpVector() * 60.0 : Pole };                         // před skříní u plošiny
	for (int32 I = 0; I < 5; ++I)
	{
		FVector At = Spots[I];
		const FVector Up = (At - Pl->Center()).GetSafeNormal();
		FHitResult Hr; FCollisionQueryParams Q(SCENE_QUERY_STAT(NoteGround), true, UGameplayStatics::GetPlayerPawn(this, 0));
		if (GetWorld()->LineTraceSingleByChannel(Hr, At + Up * 150.0, At - Up * 800.0, ECC_Visibility, Q)) { At = Hr.ImpactPoint; }
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		M->SetupAttachment(RootComponent); M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
		M->SetWorldLocationAndRotation(At + Up * 0.6, FRotationMatrix::MakeFromZX(Up, FVector::ForwardVector).Rotator() + FRotator(0, 37.f * I + 11.f, 0));
		M->SetWorldScale3D(FVector(0.21f, 0.297f, 0.004f)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
		M->RegisterComponent();
		LunarVisual::Tint(M, FLinearColor(0.85f, 0.82f, 0.72f), 0.35f);
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(M); L->SetUsingAbsoluteScale(true); L->SetWorldLocation(At + Up * 25.0);
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(1.2f); L->SetAttenuationRadius(110.f); L->SetLightColor(FLinearColor(1.f, 0.85f, 0.6f)); L->SetCastShadows(false);
		L->RegisterComponent();
		Notes.Add(M);
	}
}

FVector ALunarDiary::NotePos(int32 I) const { return Notes.IsValidIndex(I) ? Notes[I]->GetComponentLocation() : FVector::ZeroVector; }

bool ALunarDiary::NotePrompt(const FVector& P, FVector& At, FString& Label) const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	for (int32 I = 0; I < Notes.Num(); ++I)
	{
		if (Eco && (Eco->GetLevel(DyNotes) & (1 << I))) { continue; }
		if (FVector::Dist(P, Notes[I]->GetComponentLocation()) < 230.f) { At = Notes[I]->GetComponentLocation() + FVector(0, 0, 40); Label = TEXT("Přečíst útržek"); return true; }
	}
	return false;
}

bool ALunarDiary::UseNote(const FVector& P)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return false; }
	for (int32 I = 0; I < Notes.Num(); ++I)
	{
		if ((Eco->GetLevel(DyNotes) & (1 << I)) || FVector::Dist(P, Notes[I]->GetComponentLocation()) > 230.f) { continue; }
		Eco->SetLevel(DyNotes, Eco->GetLevel(DyNotes) | (1 << I));
		Notes[I]->SetVisibility(false, true);
		Reading = I; ReadT = 0.f;
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.2f, 2.6f);
		return true;
	}
	return false;
}

// lunar.notetest [shot]: u každého útržku snímek zvenku, sebrání (první se i přečte na obrazovce), nakonec deník.
static FAutoConsoleCommandWithWorldAndArgs GNoteTest(TEXT("lunar.notetest"), TEXT("Headless test of the crew notes"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; static TWeakObjectPtr<ACameraActor> Cam;
		N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarDiary* D = ALunarDiary::Get(W);
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!D || !Me || !E) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const FString& Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/note_%02d_%s.png"), N, *Nm), true, false); } };
			if (N == 1) { E->SetLevel(TEXT("notes"), 0); }
			const int32 I = (N - 2) / 2;
			if (N >= 2 && N < 12)
			{
				const FVector At = D->NotePos(I);
				if (N % 2 == 0)
				{
					if (!Cam.IsValid()) { Cam = W->SpawnActor<ACameraActor>(At, FRotator::ZeroRotator); }
					const FVector From = At + FVector(-110, -60, 120);
					Cam->SetActorLocationAndRotation(From, (At - From).Rotation()); PC->SetViewTargetWithBlend(Cam.Get(), 0.f);
					Me->SetActorLocation(At + FVector(-80, 0, 100));
					UE_LOG(LogTemp, Display, TEXT("Lunar: notetest note %d at (%.0f,%.0f,%.0f)"), I, At.X, At.Y, At.Z); Shot(FString::Printf(TEXT("note%d"), I));
				}
				else { const bool bOk = D->UseNote(Me->GetActorLocation()); UE_LOG(LogTemp, Display, TEXT("Lunar: notetest take %d %s notes=%d"), I, bOk ? TEXT("ok") : TEXT("FAILED"), E->GetLevel(TEXT("notes"))); if (I == 0) { PC->SetViewTargetWithBlend(Me, 0.f); Shot(TEXT("read")); } }
			}
			if (N == 14) { D->bOpen = true; Shot(TEXT("diary")); }
			if (N == 15) { UE_LOG(LogTemp, Display, TEXT("Lunar: notetest done notes=%d diary=%d"), E->GetLevel(TEXT("notes")), E->GetLevel(TEXT("diary"))); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true, 4.f);
	}));
