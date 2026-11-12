#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarEconomySubsystem.h"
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
	for (const FDef& D : Defs)
	{
		UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this);
		B->SetStaticMesh(Astro ? Astro : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		B->SetupAttachment(RootComponent); B->RegisterComponent();
		const FVector Face = Me ? (Me->GetActorLocation() - D.At).GetSafeNormal2D() : FVector::ForwardVector;
		B->SetWorldLocationAndRotation(D.At, FRotator(0.f, Face.Rotation().Yaw, 0.f));
		B->SetWorldScale3D(Astro ? FVector(0.85f) : FVector(0.6f, 0.6f, 1.8f));
		B->SetCollisionProfileName(TEXT("BlockAll"));
		LunarVisual::Tint(B, D.Col, 0.f);
		Bodies.Add(B);
		Crew.Add({ D.Name, D.Snd, D.Task, D.At, false, B });
	}
}

void ALunarDayOne::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (bPending && !bActive && Eco && !Eco->IsMenuOpen()) { bPending = false; Begin(); }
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
