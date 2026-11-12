#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/DayNightDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "TimerManager.h"

bool ALunarDayOne::bPending = false;

ALunarDayOne::ALunarDayOne()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarDayOne* ALunarDayOne::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarDayOne>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarDayOne>(const_cast<UWorld*>(W)) : nullptr;
}

bool ALunarDayOne::IsActive(const UWorld* W) { const ALunarDayOne* D = Get(W); return D && D->bActive; }

bool ALunarDayOne::Unlocked()
{
	int32 Mask = 0; GConfig->GetInt(TEXT("Lunar"), TEXT("Ach"), Mask, GGameUserSettingsIni);
	return (Mask & ((1 << 0) | (1 << 3) | (1 << 4) | (1 << 6))) != 0;            // odlet, pohlcen, rozpuštěn, správce
}

void ALunarDayOne::Init(ALunarPlanet* InPlanet) { Planet = InPlanet; if (InPlanet) { SetActorLocation(InPlanet->PoleTop()); } }

void ALunarDayOne::Say(const TCHAR* Snd, const FString& Text, const FVector* At)
{
	if (USoundBase* S = LunarAudio::Load(Snd))
	{
		if (At) { UGameplayStatics::PlaySoundAtLocation(this, S, *At + FVector(0, 0, 150), 1.f, 1.f, 0.f, LunarAudio::Att(2200.f)); }
		else { UGameplayStatics::PlaySound2D(this, S, 0.9f); }
		Sub = S->GetDuration() + 0.8f;
	}
	else { Sub = 6.f; }
	SubText = Text;
}

void ALunarDayOne::Begin()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ALunarStation* House = nullptr; ALunarStation* Garage = nullptr;
	for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3) { House = St; } if (St->Kind == 4) { Garage = St; } }
	if (!Eco || !House) { return; }
	bActive = true; Phase = 0; T = 0.f; VoiceT = 3.f;
	Eco->SetLevel(TEXT("intro"), 2); Eco->SetLevel(TEXT("intro_step"), 0);       // žádný úvodní film, Tomáš je tu doma
	Dust0 = Eco->GetDeliveredDust();
	House->SetPrologue(true);
	const FVector G = House->GetActorLocation();
	const FVector Petr = FVector(FVector2D(House->ShelfAt()), G.Z) + (FVector(G.X - LunarBase::HexX, G.Y, G.Z) - FVector(FVector2D(House->ShelfAt()), G.Z)).GetSafeNormal2D() * 140.0;
	const FVector Mirek = Garage ? Garage->GetActorTransform().TransformPosition(FVector(-230, 300, 0)) : G + FVector(1600, 1600, 0);
	const FVector Lenka = House->PodStand();
	struct FDef { const TCHAR* Name; const TCHAR* Snd; const TCHAR* Task; FVector At; FLinearColor Col; };
	const FDef Defs[3] = { { TEXT("PETR, geolog"), TEXT("VO_D1_Petr"), TEXT("Ohlas se Petrovi u vitríny (sekce NÁKUP)"), Petr, FLinearColor(0.35f, 0.75f, 0.4f) },
		{ TEXT("MIREK, mechanik"), TEXT("VO_D1_Mirek"), TEXT("Ohlas se Mirkovi v garáži"), Mirek, FLinearColor(1.f, 0.45f, 0.1f) },
		{ TEXT("LENKA BLUE, zpěvačka"), TEXT("VO_D1_Lenka"), TEXT("Ohlas se Lence v kapsli 7 (schody v dílně)"), Lenka, FLinearColor(0.2f, 0.45f, 1.f) } };
	UStaticMesh* Astro = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Astronaut.SM_Astronaut"));
	const APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	static const TCHAR* CrewMesh[3] = { TEXT("/Game/Art/Meshes/SM_Crew_Petr.SM_Crew_Petr"), TEXT("/Game/Art/Meshes/SM_Crew_Mirek.SM_Crew_Mirek"), TEXT("/Game/Art/Meshes/SM_Crew_Lenka.SM_Crew_Lenka") };
	for (const FDef& D : Defs)
	{
		UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this);
		UStaticMesh* Own = LoadObject<UStaticMesh>(nullptr, CrewMesh[&D - Defs]);   // Puppet Combo posádka (make_crew_blender.py), jinak tónovaný astronaut
		B->SetStaticMesh(Own ? Own : Astro ? Astro : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		B->SetupAttachment(RootComponent); B->RegisterComponent();
		const FVector Face = Me ? (Me->GetActorLocation() - D.At).GetSafeNormal2D() : FVector::ForwardVector;
		B->SetWorldLocationAndRotation(D.At, FRotator(0.f, Face.Rotation().Yaw, 0.f));
		B->SetWorldScale3D(Own ? FVector(1.f) : Astro ? FVector(0.85f) : FVector(0.6f, 0.6f, 1.8f));
		B->SetCollisionProfileName(TEXT("BlockAll"));
		if (!Own) { LunarVisual::Tint(B, D.Col, 0.f); }
		Bodies.Add(B);
		Crew.Add({ D.Name, D.Snd, D.Task, D.At, false, B });
	}
}

void ALunarDayOne::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (bPending && !bActive && Eco && !Eco->IsMenuOpen()) { bPending = false; Begin(); }
	if (!bActive && Eco && !bPending) { TickEchoes(Dt, Eco); }
	if (!bActive || !Eco) { return; }
	T += Dt; Sub -= Dt;
	const APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	if (Phase == 0)
	{
		if (VoiceT > 0.f && (VoiceT -= Dt) <= 0.f) { Say(TEXT("VO_D1_Tomas_1"), TEXT("TOMÁŠ (ty, vysílačka): Tady velitel Tomáš. Den jedna, posádko. Vítejte na Jižním pólu. Než se setmí, ať je hala čistá a všichni se mi ohlásí.")); }
		for (FCrew& C : Crew)
		{
			if (C.bMet || !Me || FVector::Dist(Me->GetActorLocation(), C.At) > 320.f || Sub > 0.f) { continue; }
			C.bMet = true;
			static const TCHAR* Txt[3] = { TEXT("PETR: Veliteli, tady Petr. U vitríny mám vzorky z meteoritu. Houby. Ony svítí! Pojď se podívat, tohle musíš vidět."),
				TEXT("MIREK: Mirek z garáže. Zametač jede jako hodinky. Kdo mi zase vzal klíč od kapsle sedm?"), TEXT("LENKA: Lenka z kapsle. Večer tu budu zpívat. Kdo přijde, dostane kafe. A Tome... zavři za sebou.") };
			const int32 I = static_cast<int32>(&C - Crew.GetData());
			Say(*C.Snd, Txt[I], &C.At);
		}
		bDust = Eco->GetDeliveredDust() > Dust0 + 0.01;
		bool bAll = bDust; for (const FCrew& C : Crew) { bAll &= C.bMet; }
		if (bAll && Sub <= 0.f) { Phase = 1; EndT = 0.f; }
	}
	else if (Phase == 1) // zvon: posádka mizí jeden po druhém, Tomáš ztichne
	{
		const float Was = EndT; EndT += Dt;
		for (const float At : { 0.f, 3.f, 6.f }) { if (Was <= At && EndT > At) { LunarAudio::Play2D(this, TEXT("SFX_BellNear"), 0.9f, 0.85f); } }
		if (Was <= 4.f && EndT > 4.f) { Say(TEXT("VO_D1_Tomas_2"), TEXT("TOMÁŠ: Slyšeli jste to? Ten zvon... Zavřete dveře. Oboje. A nikdo nechoďte ven.")); Eco->bEmergency = true; }
		for (int32 I = 0; I < Crew.Num(); ++I) { if (Crew[I].Mesh && EndT > 7.f + I * 2.5f) { Crew[I].Mesh->SetVisibility(false); } }
		if (EndT > 16.f) { Phase = 2; EndT = 0.f; Eco->bEmergency = false; if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetIgnoreMoveInput(true); } }
	}
	else { EndT += Dt; }
}

bool ALunarDayOne::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!bActive || !C || !GEngine) { return false; }
	UFont* F = GEngine->GetLargeFont();
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	float Tw = 0.f, Th = 0.f;
	if (Phase == 2) // tma, „o 212 dní později“, titulky, menu
	{
		H->DrawRect(FLinearColor(0, 0, 0, FMath::Clamp(EndT / 2.f, 0.f, 1.f)), 0, 0, SX, SY);
		if (EndT > 3.f && EndT < 11.f)
		{
			const FString Big = TEXT("O 212 DNÍ POZDĚJI");
			H->GetTextSize(Big, Tw, Th, F, 1.6f * S);
			H->DrawText(Big, FLinearColor(0.9f, 0.9f, 0.85f, FMath::Clamp(FMath::Min(EndT - 3.f, 11.f - EndT), 0.f, 1.f)), (SX - Tw) * 0.5f, SY * 0.45f, F, 1.6f * S);
		}
		static const TCHAR* Cr[] = { TEXT("THE LAST SWEEP"), TEXT(""), TEXT("hra pro předmět Teorie počítačových her"), TEXT("Univerzita Hradec Králové, 2026"), TEXT(""),
			TEXT("Design, kód a příběh"), TEXT("Samuel Matasovský"), TEXT(""), TEXT("Tým"), TEXT("[jméno člena týmu]"), TEXT("[jméno člena týmu]"), TEXT(""),
			TEXT("Modely: Blender  /  Hlasy: ElevenLabs  /  Engine: Unreal Engine 5.8"), TEXT(""), TEXT("Na památku posádky Jižního pólu"),
			TEXT("Tomáš K., velitel  (†212)"), TEXT("Petr, geolog"), TEXT("Mirek, mechanik"), TEXT("Lenka Blue, zpěvačka"), TEXT(""), TEXT(""), TEXT("Děkujeme za hraní."), TEXT("Zavřete za sebou dveře. Oboje.") };
		if (EndT > 11.f)
		{
			const float Y0 = SY - (EndT - 11.f) * 60.f * S;
			for (int32 I = 0; I < UE_ARRAY_COUNT(Cr); ++I)
			{
				const float Sc = I == 0 ? 1.4f : 0.75f;
				H->GetTextSize(Cr[I], Tw, Th, F, Sc * S);
				H->DrawText(Cr[I], I == 0 ? FLinearColor(1.f, 0.55f, 0.15f) : FLinearColor(0.85f, 0.85f, 0.8f), (SX - Tw) * 0.5f, Y0 + I * 40.f * S, F, Sc * S);
			}
			if (Y0 + UE_ARRAY_COUNT(Cr) * 40.f * S < -40.f && !bTestNoEnd) { GConfig->SetInt(TEXT("Lunar"), TEXT("DayOne"), 1, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); bActive = false; UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true))); }
		}
		return true;
	}
	// úkoly vpravo nahoře pod kompasem a jména nad posádkou
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const float X = SX - 430.f * S; float Y = 150.f * S;
	H->DrawRect(FLinearColor(0, 0, 0, 0.55f), X - 12 * S, Y - 10 * S, 420 * S, (46.f + 30.f * (Crew.Num() + 1)) * S);
	H->DrawText(TEXT("DEN 1   /   O 212 DNÍ DŘÍV"), FLinearColor(1.f, 0.6f, 0.2f), X, Y, F, 0.72f * S); Y += 36 * S;
	auto Row = [&](const FString& Tx, bool bDone) { H->DrawText((bDone ? TEXT("[x]  ") : TEXT("[ ]  ")) + Tx, bDone ? FLinearColor(0.45f, 0.75f, 0.45f) : FLinearColor(0.9f, 0.9f, 0.85f), X, Y, F, 0.56f * S); Y += 30 * S; };
	for (const FCrew& Cw : Crew) { Row(Cw.Task, Cw.bMet); }
	Row(TEXT("Vysyp prach do PŘIJÍMAČE v hale"), bDust);
	for (const FCrew& Cw : Crew)
	{
		if (!Cw.Mesh || !Cw.Mesh->IsVisible()) { continue; }
		const FVector P = H->Project(Cw.At + FVector(0, 0, 215));
		if (P.Z <= 0.f) { continue; }
		H->GetTextSize(Cw.Name, Tw, Th, F, 0.55f * S);
		H->DrawText(Cw.Name, FLinearColor(0.95f, 0.95f, 0.9f), P.X - Tw * 0.5f, P.Y, F, 0.55f * S);
	}
	if (Sub > 0.f && !SubText.IsEmpty()) // titulky dole
	{
		TArray<FString> Ws; SubText.ParseIntoArray(Ws, TEXT(" "));
		FString Ln; TArray<FString> Ls;
		for (const FString& W : Ws) { H->GetTextSize(Ln + TEXT(" ") + W, Tw, Th, F, 0.7f * S); if (Tw > SX * 0.62f && !Ln.IsEmpty()) { Ls.Add(Ln); Ln.Empty(); } Ln = Ln.IsEmpty() ? W : Ln + TEXT(" ") + W; }
		if (!Ln.IsEmpty()) { Ls.Add(Ln); }
		float Ly = SY * 0.72f;
		for (const FString& L : Ls) { H->GetTextSize(L, Tw, Th, F, 0.7f * S); H->DrawRect(FLinearColor(0, 0, 0, 0.55f), (SX - Tw) * 0.5f - 8 * S, Ly - 2 * S, Tw + 16 * S, 30 * S); H->DrawText(L, FLinearColor(0.95f, 0.95f, 0.9f), (SX - Tw) * 0.5f, Ly, F, 0.7f * S); Ly += 32 * S; }
	}
	(void)Eco;
	return false;
}

// lunar.dayonetest [shot]: kapitola hned, posádka splněná, zvon, tma a titulky (záběry).
static FAutoConsoleCommandWithWorldAndArgs GDayOneTest(TEXT("lunar.dayonetest"), TEXT("Day one chapter: start, complete, bell, credits"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static bool bShot = false; N = 0; bShot = Args.Contains(TEXT("shot"));
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarDayOne* D = ALunarDayOne::Get(W);
			if (!D) { UE_LOG(LogTemp, Display, TEXT("Lunar: dayonetest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/dayone_%02d_%s.png"), N, Nm), true, false); } };
			if (N == 1) { D->bTestNoEnd = true; D->Begin(); UE_LOG(LogTemp, Display, TEXT("Lunar: dayonetest active=%d"), D->bActive); }
			if (N == 3) { Shot(TEXT("start")); }
			if (N == 4) { D->Phase = 1; D->EndT = 0.f; UE_LOG(LogTemp, Display, TEXT("Lunar: dayonetest bell")); }
			if (N == 16) { UE_LOG(LogTemp, Display, TEXT("Lunar: dayonetest phase=%d"), D->Phase); }
			if (N == 18) { Shot(TEXT("later")); }
			if (N == 26) { Shot(TEXT("credits")); }
			if (N == 28) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

bool ALunarDayOne::CrewSpots(FVector Out[4], float OutYaw[4]) const
{
	ALunarStation* House = nullptr; ALunarStation* Garage = nullptr;
	for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3) { House = St; } if (St->Kind == 4) { Garage = St; } }
	const ALunarRadio* R = TActorIterator<ALunarRadio>(GetWorld()) ? *TActorIterator<ALunarRadio>(GetWorld()) : nullptr;
	if (!House || !Garage || !R) { return false; }
	const FVector G = House->GetActorLocation();
	const FVector Shelf(FVector2D(House->ShelfAt()), G.Z);
	Out[0] = Shelf + (FVector(G.X - LunarBase::HexX, G.Y, G.Z) - Shelf).GetSafeNormal2D() * 110.0; OutYaw[0] = (Shelf - Out[0]).Rotation().Yaw;   // čelem k vitríně
	Out[1] = Garage->GetActorTransform().TransformPosition(FVector(-230, 300, 0)); OutYaw[1] = Garage->GetActorRotation().Yaw;
	Out[2] = House->PodStand(); OutYaw[2] = House->GetActorRotation().Yaw + 90.f;
	Out[3] = R->GetActorLocation() + R->GetActorForwardVector() * 110.0 - FVector(0, 0, 8); OutYaw[3] = (-R->GetActorForwardVector()).Rotation().Yaw;
	return true;
}

void ALunarDayOne::ForceEcho(int32 I)
{
	FVector At[4]; float Yaw[4];
	if (I < 0 || I > 3 || Echo[I].Mesh || !CrewSpots(At, Yaw)) { return; }
	static const TCHAR* Mesh[4] = { TEXT("SM_Crew_Petr"), TEXT("SM_Crew_Mirek"), TEXT("SM_Crew_Lenka"), TEXT("SM_Crew_Tomas") };
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Mesh[I], Mesh[I]));
	if (!SM) { return; }
	UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this);
	B->SetStaticMesh(SM); B->SetupAttachment(RootComponent); B->RegisterComponent();
	B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetCastShadow(false);
	B->SetWorldLocationAndRotation(At[I], FRotator(0.f, Yaw[I], 0.f));
	Bodies.Add(B);
	Echo[I] = { B, At[I], Yaw[I], 0.f, -1.f };
	LunarAudio::PlayAt(this, TEXT("SFX_Amb_Whisper"), At[I], 0.5f, 1500.f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: echo %d at %s"), I, *At[I].ToCompactString());
}

void ALunarDayOne::TickEchoes(float Dt, ULunarEconomySubsystem* Eco)
{
	const APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	if (!Me) { return; }
	if ((EchoScan -= Dt) <= 0.f) // jednou za 2 s: odemčené a dosud neviděné ozvěny se v noci objeví, když jsi daleko
	{
		EchoScan = 2.f;
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		const int32 Lost = Eco->GetLevel(TEXT("lost")), Seen = Eco->GetLevel(TEXT("echo"));
		static const int32 Pair[4] = { 2, 6, 4, 0 };   // bity věcí: Petr 2+3, Mirek 6+7, Lenka 4+5, Tomáš 0+1
		FVector At[4]; float Yaw[4];
		if (DN && DN->IsDark() && CrewSpots(At, Yaw))
		{
			for (int32 I = 0; I < 4; ++I)
			{
				const bool bUnlocked = ((Lost >> Pair[I]) & 3) == 3;
				if (bUnlocked && !(Seen & (1 << I)) && !Echo[I].Mesh && FVector::Dist(Me->GetActorLocation(), At[I]) > 1200.f) { ForceEcho(I); }
			}
		}
	}
	static const TCHAR* Gone[4] = { TEXT("Petr se otočil, jako by tě slyšel. Pak se rozsypal v šedý prach."),
		TEXT("Mirek pustil zametač, který nedržel. Rozpadl se dřív, než dopadl."),
		TEXT("Lenka se otočila k zrcátku. Píseň dozněla a z kapsle zbyl jen prach."),
		TEXT("Tomáš řekl do rádia tvoje jméno. Pak už tam stál jen prach.") };
	for (int32 I = 0; I < 4; ++I)
	{
		FEcho& E = Echo[I];
		if (!E.Mesh) { continue; }
		E.T += Dt;
		const float S = FMath::FloorToFloat(E.T * 12.f) / 12.f;   // trhaně jako loutka (12 snímků za sekundu)
		const FVector Fwd = FRotator(0.f, E.Yaw, 0.f).Vector();
		FVector P = E.At; float Yaw = E.Yaw, Pitch = 0.f, Roll = 0.f;
		if (I == 0) // Petr: nakloní se k vitríně (ochutná), otočí se a jde do zdi, u ní narazí a přešlapuje
		{
			const float C = FMath::Fmod(S, 9.f);
			if (C < 2.f) { Pitch = -18.f * FMath::Sin(C * PI / 2.f); }
			else if (C < 3.f) { Yaw += 180.f * (C - 2.f); }
			else { Yaw += 180.f; P -= Fwd * FMath::Min(C - 3.f, 2.5f) * 60.f; if (C > 5.5f) { Pitch = 6.f; Roll = FMath::Sin(C * 14.f) * 3.f; } }
		}
		else if (I == 1) { P += FRotator(0.f, E.Yaw + 90.f, 0.f).Vector() * FMath::Sin(S * 0.9f) * 110.f; Pitch = 10.f; Yaw += FMath::Cos(S * 0.9f) > 0.f ? 90.f : -90.f; }   // Mirek: sem a tam se zametačem
		else if (I == 2) { Roll = FMath::Sin(S * 1.6f) * 5.f; if (FMath::Fmod(S, 10.f) > 7.f) { Yaw += 180.f; } }   // Lenka: zpívá a houpe se, občas se otočí k zrcátku
		else { Pitch = -8.f + FMath::Sin(S * 0.7f) * 4.f; Roll = FMath::Sin(S * 0.5f) * 3.f; }   // Tomáš: nahnutý k rádiu
		const float D = FVector::Dist2D(Me->GetActorLocation(), P);
		if (E.Gone < 0.f && D < 380.f) { E.Gone = 0.f; LunarAudio::PlayAt(this, TEXT("SFX_Cine_Crack"), P, 0.6f, 2000.f); Yaw = (Me->GetActorLocation() - P).Rotation().Yaw; }
		FVector Scale(1.f);
		if (E.Gone >= 0.f) // rozpad: blikání, sesedá se a rozšiřuje do prachu
		{
			E.Gone += Dt; Yaw = (Me->GetActorLocation() - P).Rotation().Yaw;
			const float A = FMath::Clamp(E.Gone / 1.6f, 0.f, 1.f);
			Scale = FVector(1.f + A * 0.6f, 1.f + A * 0.6f, FMath::Max(1.f - A, 0.02f));
			E.Mesh->SetVisibility(FMath::Frac(E.Gone * 9.f) > A * 0.6f);
			if (E.Gone > 1.6f)
			{
				E.Mesh->DestroyComponent(); Bodies.Remove(E.Mesh); E = FEcho();
				Eco->SetLevel(TEXT("echo"), Eco->GetLevel(TEXT("echo")) | (1 << I));
				Eco->ShowMessage(FText::FromString(Gone[I]), 7.f);
				continue;
			}
		}
		E.Mesh->SetWorldLocationAndRotation(P, FRotator(Pitch, Yaw, Roll));
		E.Mesh->SetWorldScale3D(Scale);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GEchoCmd(TEXT("lunar.echo"), TEXT("lunar.echo <0-3> - ozvěna posádky hned (Petr, Mirek, Lenka, Tomáš)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ALunarDayOne* D = ALunarDayOne::Get(W)) { D->ForceEcho(A.Num() ? FCString::Atoi(*A[0]) : 0); } }));
