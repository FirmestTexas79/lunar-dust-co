#include "Lunar/LunarFear.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarDig.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "TimerManager.h"

namespace
{
	ALunarPlanet* FrPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; }
	FName PileKey(int32 K, const TCHAR* C) { return FName(*FString::Printf(TEXT("pile%d_%s"), K, C)); }
}

ALunarFear::ALunarFear()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarFear* ALunarFear::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarFear>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarFear>(const_cast<UWorld*>(W)) : nullptr;
}

int32 ALunarFear::Sweeper(const UWorld* W)
{
	const ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	return 212 + (Eco ? Eco->GetLevel(TEXT("deaths")) : 0);
}

float ALunarFear::FlashMul(const UWorld* W)
{
	const ALunarFear* F = Get(W);
	if (!F) { return 1.f; }
	if (F->BlackT > 0.f) { return F->BlackT < 0.6f && FMath::FRand() < 0.5f ? 0.4f : 0.f; }   // naskakuje
	if (F->GlitchT > 0.f) { return FMath::FRand() < 0.45f ? 0.03f : 1.f; }
	return 1.f;
}

void ALunarFear::OnMajor(const UWorld* W)
{
	if (ALunarFear* F = Get(W)) { F->BlackT = FMath::FRandRange(4.f, 7.f); }
}

void ALunarFear::OnDeath(const UWorld* W, const FVector& At)
{
	ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	ALunarPlanet* Pl = FrPlanet(W);
	if (!Eco || !Pl) { return; }
	Eco->SetLevel(TEXT("deaths"), Eco->GetLevel(TEXT("deaths")) + 1);
	if (Pl->IsInBase(At) || Pl->IsOnPad(At)) { return; }   // v základně prach nezůstane (na podlaze se nekreslí)
	const int32 N = Eco->GetLevel(TEXT("pile_n")), K = N % 3;
	Eco->SetLevel(TEXT("pile_n"), N + 1);
	Eco->SetLevel(PileKey(K, TEXT("x")), FMath::RoundToInt(At.X)); Eco->SetLevel(PileKey(K, TEXT("y")), FMath::RoundToInt(At.Y)); Eco->SetLevel(PileKey(K, TEXT("z")), FMath::RoundToInt(At.Z));
	Eco->SetLevel(PileKey(K, TEXT("on")), Sweeper(W) - 1);   // číslo zametače, který tu padl
	if (ALunarFear* F = Get(W))
	{
		F->Piles.RemoveAll([K](const FPile& P) { return P.Slot == K; });
		const int32 T = Pl->PaintKind(At, 60.0, ALunarPlanet::KAsh);
		if (T > 0) { F->Piles.Add({ At, T, K }); }
	}
}

void ALunarFear::SetPost(FPost& P, bool bDead)
{
	P.bDead = bDead;
	LunarVisual::Tint(P.Box, bDead ? FLinearColor(0.35f, 0.05f, 0.03f) : FLinearColor(0.1f, 0.9f, 0.35f), bDead ? 0.5f : 3.f);
	P.Light->SetLightColor(bDead ? FLinearColor(1.f, 0.1f, 0.05f) : FLinearColor(0.3f, 1.f, 0.5f));
	P.Light->SetIntensity(bDead ? 150.f : 1500.f);
}

void ALunarFear::Init()
{
	ALunarPlanet* Pl = FrPlanet(GetWorld());
	if (!Pl || Pl->GetCells() <= 0) { return; }
	bInit = true;
	static const double Spots[4][2] = { { 0.75, 0.3 }, { 1.05, 2.4 }, { 1.4, -1.9 }, { 1.75, 1.2 } };   // úhel od pólu, azimut
	for (const auto& Sp : Spots)
	{
		FPost P;
		P.Up = FVector(FMath::Sin(Sp[0]) * FMath::Cos(Sp[1]), FMath::Sin(Sp[0]) * FMath::Sin(Sp[1]), FMath::Cos(Sp[0]));
		P.Pos = Pl->SurfacePoint(P.Up);
		const FRotator R = FRotationMatrix::MakeFromZ(P.Up).Rotator();
		auto Mesh = [&](const TCHAR* M, float H, const FVector& S, const FLinearColor& C) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* X = NewObject<UStaticMeshComponent>(this);
			X->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, M)); X->SetupAttachment(RootComponent);
			X->SetWorldLocationAndRotation(P.Pos + P.Up * H, R); X->SetWorldScale3D(S);
			X->SetCollisionProfileName(TEXT("BlockAll")); X->RegisterComponent(); LunarVisual::Tint(X, C); PostMeshes.Add(X); return X;
		};
		Mesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), 100.f, FVector(0.12f, 0.12f, 2.f), FLinearColor(0.35f, 0.36f, 0.4f));
		Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"), 150.f, FVector(0.3f, 0.06f, 0.1f), FLinearColor(1.f, 0.38f, 0.04f));   // oranžový pruh
		P.Box = Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"), 212.f, FVector(0.32f, 0.24f, 0.36f), FLinearColor(0.1f, 0.9f, 0.35f));
		P.Light = NewObject<UPointLightComponent>(this); P.Light->SetupAttachment(RootComponent);
		P.Light->SetWorldLocation(P.Pos + P.Up * 260.f); P.Light->SetAttenuationRadius(1100.f); P.Light->SetCastShadows(false); P.Light->RegisterComponent();
		PostLights.Add(P.Light);
		Posts.Add(P);
		SetPost(Posts.Last(), false);
	}
	Heart = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Cine_Heart_Loop"), 0.8f, 0.f);
}

bool ALunarFear::Fire(int32 Kind, APawn* Me)
{
	UWorld* W = GetWorld();
	ALunarDig* Dg = ALunarDig::Get(W);
	const AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
	ALunarPlanet* Pl = FrPlanet(W);
	const bool bOut = Pl && !Pl->IsInBase(Me->GetActorLocation());
	switch (Kind)
	{
	case 0: // svítilna zabliká
		if (!Ch || !Ch->bFlash || !ALunarDread::Ask(W, EDread::Minor, TEXT("svítilna bliká"))) { return false; }
		GlitchT = FMath::FRandRange(2.5f, 4.5f); LunarAudio::Play2D(this, TEXT("SFX_Amb_Flicker"), 0.7f); return true;
	case 1: // kroky za zády
	{
		if (!ALunarDread::Ask(W, EDread::Minor, TEXT("kroky za zády"))) { return false; }
		const FVector Back = Me->GetActorLocation() - Me->GetActorForwardVector() * FMath::FRandRange(500.f, 900.f) + Me->GetActorRightVector() * FMath::FRandRange(-250.f, 250.f);
		LunarAudio::PlayAt(this, bOut ? TEXT("SFX_Amb_Steps") : (FMath::RandBool() ? TEXT("SFX_Amb_Steps") : TEXT("SFX_Amb_Knock")), Back, 0.9f, 2000.f);
		return true;
	}
	case 2: // detektor pípá u ničeho
		if (!Dg || !Dg->IsMagnetOut() || !bOut || !ALunarDread::Ask(W, EDread::Minor, TEXT("detektor: falešný signál"))) { return false; }
		Dg->FakeAt = Me->GetActorLocation() + Me->GetActorForwardVector() * 1500.f + Me->GetActorRightVector() * FMath::FRandRange(-600.f, 600.f); Dg->FakeT = 90.f; return true;
	case 3: // mapa ukáže druhého zametače v základně
		if (!ALunarDread::Ask(W, EDread::Minor, TEXT("mapa: někdo v základně"))) { return false; }
		LieMap = 100.f; return true;
	case 4: // terminál hlásí dvě osoby
		if (!ALunarDread::Ask(W, EDread::Minor, TEXT("terminál: 2 osoby"))) { return false; }
		LieTerm = 240.f; return true;
	default: return false;
	}
}

void ALunarFear::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bInit) { Init(); return; }
	UWorld* W = GetWorld();
	ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = W->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
	ALunarPlanet* Pl = FrPlanet(W);
	const ALunarDread* Dr = ALunarDread::Get(W);
	if (!Eco || !Me || !DN || !Pl) { return; }
	GlitchT = FMath::Max(0.f, GlitchT - Dt); BlackT = FMath::Max(0.f, BlackT - Dt);
	LieMap = FMath::Max(0.f, LieMap - Dt); LieTerm = FMath::Max(0.f, LieTerm - Dt);
	const bool bMenu = Eco->IsMenuOpen() || ALunarDayOne::IsActive(W);
	// prach padlých zametačů: po načtení znovu nakreslit, sebraný kartáčkem = zpráva
	if (!bPainted)
	{
		bPainted = true;
		for (int32 K = 0; K < 3; ++K)
		{
			if (Eco->GetLevel(PileKey(K, TEXT("on"))) <= 0) { continue; }
			const FVector P(Eco->GetLevel(PileKey(K, TEXT("x"))), Eco->GetLevel(PileKey(K, TEXT("y"))), Eco->GetLevel(PileKey(K, TEXT("z"))));
			const int32 T = Pl->PaintKind(P, 60.0, ALunarPlanet::KAsh);
			if (T > 0) { Piles.Add({ P, T, K }); } else { Eco->SetLevel(PileKey(K, TEXT("on")), 0); }
		}
	}
	PileCheck -= Dt;
	if (PileCheck <= 0.f)
	{
		PileCheck = 1.f;
		for (int32 I = Piles.Num() - 1; I >= 0; --I)
		{
			if (Pl->CountKind(Piles[I].P, 80.0, ALunarPlanet::KAsh) * 100 > Piles[I].Total * 20) { continue; }
			const int32 Who = Eco->GetLevel(PileKey(Piles[I].Slot, TEXT("on")));
			Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Kartáček nabral jemný prach. Je v něm kousek visačky: ZAMETAČ %d. Ten prach jsi byl ty."), Who)), 7.f);
			LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.6f, 0.75f);
			Eco->SetLevel(PileKey(Piles[I].Slot, TEXT("on")), 0);
			Piles.RemoveAt(I);
		}
	}
	// nabíjecí sloupky: každou noc některý odejde
	const bool bDark = DN->IsDark();
	if (bDark && !bWasDark) { for (FPost& P : Posts) { SetPost(P, FMath::FRand() < 0.35f); } }
	if (!bDark && bWasDark) { for (FPost& P : Posts) { SetPost(P, false); } }
	bWasDark = bDark;
	ChargeAt = -1;
	for (int32 I = 0; I < Posts.Num(); ++I)
	{
		FPost& P = Posts[I];
		if (P.bDead) { P.Light->SetIntensity(FMath::FRand() < 0.03f ? 900.f : 120.f); }
		if (FVector::Dist(Me->GetActorLocation(), P.Pos) < 320.f) { ChargeAt = I; if (!P.bDead) { Me->Battery = FMath::Min(100.f, Me->Battery + 10.f * Dt); } }
	}
	if (bMenu) { LunarAudio::SetDuck(1.f); return; }
	// ticho před bouří a tep
	const float T = Dr ? Dr->Tension : 0.f;
	const bool bStorm = Dr && bDark && Dr->Relax <= 0.f && Dr->Majors < Dr->MajorCap;
	LunarAudio::SetDuck(bStorm ? 1.f - FMath::Clamp((T - 0.62f) / 0.1f, 0.f, 1.f) : 1.f);
	const float Hv = FMath::Clamp((T - 0.55f) / 0.35f, 0.f, 1.f) * (bDark ? 1.f : 0.4f) + (Me->HP < 30.f ? 0.5f : 0.f);
	if (Heart) { LunarAudio::SetOn(Heart, Hv > 0.03f, 1.f); Heart->AdjustVolume(0.5f, FMath::Clamp(Hv, 0.001f, 1.f)); Heart->SetPitchMultiplier(0.9f + 0.35f * FMath::Clamp(Hv, 0.f, 1.f)); }
	// drobné lži a leknutí: jednou za 15-35 s v noci se zkusí jedna (režie rozhodne, jestli smí)
	RollT -= Dt;
	if (RollT <= 0.f)
	{
		RollT = FMath::FRandRange(15.f, 35.f);
		if (bDark && DN->GetDay() >= 2)
		{
			int32 Order[5] = { 0, 1, 2, 3, 4 };
			for (int32 K = 4; K > 0; --K) { Swap(Order[K], Order[FMath::RandRange(0, K)]); }
			for (const int32 K : Order) { if ((K >= 3 && DN->GetDay() < 3)) { continue; } if (Fire(K, Me)) { break; } }
		}
	}
}

void ALunarFear::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || ChargeAt < 0) { return; }
	const float S = C->SizeY / 720.f;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	const FString L = Posts[ChargeAt].bDead ? FString(TEXT("NABÍJECÍ SLOUPEK  -  MRTVÝ")) : FString::Printf(TEXT("NABÍJENÍ BATERIE  %d %%"), Me ? FMath::RoundToInt(Me->Battery) : 0);
	const FLinearColor Col = Posts[ChargeAt].bDead ? FLinearColor(1.f, 0.25f, 0.15f) : FLinearColor(0.4f, 1.f, 0.55f);
	H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), C->SizeX * 0.5f - 170.f * S, C->SizeY * 0.68f - 6.f * S, 340.f * S, 34.f * S);
	H->DrawText(L, Col, C->SizeX * 0.5f - 158.f * S, C->SizeY * 0.68f, ALunarHUD::TermFont(), 0.6f * S);
}

void ALunarFear::TestEvent(int32 Kind)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (APawn* Me = PC ? PC->GetPawn() : nullptr)
	{
		if (ALunarDread* D = ALunarDread::Get(GetWorld())) { D->Tension = 0.5f; D->Relax = 0.f; D->MinorCool = 0.f; }
		const bool bOk = Kind == 9 ? (OnMajor(GetWorld()), true) : Fire(Kind, Me);
		UE_LOG(LogTemp, Display, TEXT("Lunar: fear event %d -> %s"), Kind, bOk ? TEXT("ok") : TEXT("odmítnuto"));
	}
}

// lunar.fear <0-4|9|die>: 0 svítilna bliká, 1 kroky, 2 falešný detektor, 3 lež na mapě, 4 lež v terminálu, 9 tma (velká událost), die = smrt
static FAutoConsoleCommandWithWorldAndArgs GFearCmd(TEXT("lunar.fear"), TEXT("lunar.fear <0-4|9|die>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarFear* F = ALunarFear::Get(W);
		if (!F || !A.Num()) { return; }
		if (A[0] == TEXT("die")) { if (APlayerController* PC = W->GetFirstPlayerController()) { if (AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn())) { Me->Hurt(500.f); } } return; }
		F->TestEvent(FCString::Atoi(*A[0]));
	}));

// lunar.feartest: noc, všechny drobné události, tma, smrt a probuzení dalšího zametače (log „fear“, screenshoty fear_*.png)
static FAutoConsoleCommandWithWorld GFearTest(TEXT("lunar.feartest"), TEXT("Fear test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarFear* F = ALunarFear::Get(W);
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/fear_%02d_%s.png"), N, Nm), true, false); };
			if (!F || !Me) { return; }
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.night")); }
			if (N == 3) { Me->bFlash = true; }
			if (N >= 4 && N <= 8) { F->TestEvent(N - 4); }
			if (N == 9) { F->TestEvent(9); UE_LOG(LogTemp, Display, TEXT("Lunar: fear flashmul %.2f lie map %.0f term %.0f"), ALunarFear::FlashMul(W), F->LieMap, F->LieTerm); }
			if (N == 10) { Shot(TEXT("dark")); GEngine->Exec(W, TEXT("lunar.fear die")); }
			if (N == 16) { Shot(TEXT("wake")); UE_LOG(LogTemp, Display, TEXT("Lunar: fear sweeper now %d"), ALunarFear::Sweeper(W)); }
			if (N == 17) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));
