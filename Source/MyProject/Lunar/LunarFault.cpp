#include "Lunar/LunarFault.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"

namespace
{
	const TCHAR* const FName_[3] = { TEXT("ANTÉNA"), TEXT("KYSLÍKOVÉ NÁDRŽE"), TEXT("KABEL RTG") };
	const TCHAR* const FWhere[3] = { TEXT("za halou vlevo"), TEXT("venku za TECHNIKOU"), TEXT("venku za VÝBAVOU") };
	const TCHAR* const FWhat[3] = { TEXT("Terminál ztratil spojení, ovládá jen dveře."), TEXT("Základně uniká vzduch."), TEXT("Zdroj RTG dává čtvrtinu výkonu.") };
	ALunarStation* FHouse(const UWorld* W) { for (ALunarStation* S : TActorRange<ALunarStation>(const_cast<UWorld*>(W))) { if (S->Kind == 3) { return S; } } return nullptr; }
}

ALunarFault::ALunarFault()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarFault* ALunarFault::Get(const UWorld* W) { return W && TActorIterator<ALunarFault>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarFault>(const_cast<UWorld*>(W)) : nullptr; }
bool ALunarFault::IsBroken(const UWorld* W, int32 Site) { const ALunarFault* F = Get(W); return F && Site >= 0 && Site < 3 && F->bBroken[Site]; }

void ALunarFault::Build()
{
	ALunarStation* St = FHouse(GetWorld());
	if (!St) { return; }
	bBuilt = true;
	using namespace LunarBase;
	const FTransform T = St->GetActorTransform();
	const FVector Loc[3] = { FVector(-1000, -1500, 0), FVector(-HexX - HexAp - 520, -350, 0), FVector(HexX + HexAp + 520, -350, 0) };
	auto Part = [&](const TCHAR* M, const FVector& L, const FVector& Sc, const FLinearColor& C, const FRotator& R = FRotator::ZeroRotator, float Glow = 0.f)
	{
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
		P->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), M, M)));
		P->SetupAttachment(RootComponent); P->RegisterComponent();
		P->SetWorldTransform(FTransform(R, L, Sc) * T); P->SetCastShadow(false);
		LunarVisual::Tint(P, C, Glow); return P;
	};
	const FLinearColor Steel(0.45f, 0.47f, 0.5f), Dark(0.08f, 0.08f, 0.09f), Orange(1.f, 0.38f, 0.04f), White(0.75f, 0.76f, 0.74f);
	// 0 anténa: stožár, talíř, skříňka s panelem
	const FVector A = Loc[0];
	Part(TEXT("Cylinder"), A + FVector(0, 0, 300), FVector(0.22f, 0.22f, 6.f), Steel);
	Dish.Add(Part(TEXT("Sphere"), A + FVector(0, 0, 640), FVector(2.4f, 2.4f, 0.5f), White, FRotator(35, 30, 0)));
	Part(TEXT("Cylinder"), A + FVector(0, 0, 690), FVector(0.05f, 0.05f, 1.4f), Dark, FRotator(35, 30, 0));
	Part(TEXT("Cube"), A + FVector(60, 0, 70), FVector(0.6f, 0.9f, 1.4f), Orange);
	// 1 kyslíkové nádrže: tři lahve, potrubí do zdi, ventil
	const FVector O = Loc[1];
	for (int32 K = 0; K < 3; ++K) { Part(TEXT("Cylinder"), O + FVector(0, -130 + 130 * K, 130), FVector(0.8f, 0.8f, 2.6f), White); Part(TEXT("Cylinder"), O + FVector(0, -130 + 130 * K, 268), FVector(0.4f, 0.4f, 0.2f), Steel); }
	Part(TEXT("Cylinder"), O + FVector(260, 0, 260), FVector(0.12f, 0.12f, 5.2f), Steel, FRotator(90, 0, 0));
	Part(TEXT("Cube"), O + FVector(60, 0, 40), FVector(1.2f, 4.f, 0.2f), Dark);
	// 2 kabel RTG: rozvodná skříň, kabel do zdi a do země
	const FVector R = Loc[2];
	Part(TEXT("Cube"), R + FVector(0, 0, 75), FVector(0.8f, 1.2f, 1.5f), Steel);
	Part(TEXT("Cube"), R + FVector(-41, 0, 110), FVector(0.04f, 0.9f, 0.5f), Orange, FRotator::ZeroRotator, 0.3f);
	Part(TEXT("Cylinder"), R + FVector(-280, 0, 120), FVector(0.1f, 0.1f, 5.4f), Dark, FRotator(90, 0, 0));
	for (int32 K = 0; K < 3; ++K)
	{
		Sites.Add(T.TransformPosition(Loc[K] + FVector(K == 0 ? 120 : K == 1 ? 120 : -120, 0, 0)));
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->RegisterComponent(); L->SetWorldLocation(T.TransformPosition(Loc[K] + FVector(0, 0, K == 0 ? 200 : 160)));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f); L->SetAttenuationRadius(900.f); L->SetCastShadows(false); L->SetLightColor(FLinearColor(1.f, 0.55f, 0.15f));
		Sparks.Add(L);
	}
}

void ALunarFault::Break(int32 Site)
{
	if (Site < 0 || Site > 2 || bBroken[Site]) { return; }
	if (!bBuilt) { Build(); }
	bBroken[Site] = true;
	if (Site == 0 && Dish.Num()) { Dish[0]->AddRelativeRotation(FRotator(-55, 0, 25)); }
	LunarAudio::Play2D(this, TEXT("SFX_Siren"), 0.5f, 1.3f);
	if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		E->ShowMessage(FText::FromString(FString::Printf(TEXT("PORUCHA: %s (%s). %s Oprav to venku: drž [E]."), FName_[Site], FWhere[Site], FWhat[Site])), 10.f);
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: fault break %d"), Site);
}

void ALunarFault::Fix(int32 Site)
{
	if (Site < 0 || Site > 2 || !bBroken[Site]) { return; }
	bBroken[Site] = false;
	if (Site == 0 && Dish.Num()) { Dish[0]->AddRelativeRotation(FRotator(55, 0, -25)); }
	if (Sparks.IsValidIndex(Site)) { Sparks[Site]->SetIntensity(0.f); }
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.8f, 0.8f);
	if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(FString::Printf(TEXT("%s opraveno."), FName_[Site])), 4.f); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: fault fixed %d"), Site);
}

void ALunarFault::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBuilt) { Build(); if (!bBuilt) { return; } }
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!DN || !Eco || !Me) { return; }
	if (DN->IsNight() && NightDay != DN->GetDay()) { NightDay = DN->GetDay(); BreakIn = DN->GetDay() >= 2 ? FMath::FRandRange(40.f, 140.f) : -1.f; }
	if (BreakIn > 0.f && (BreakIn -= Dt) <= 0.f) { BreakIn = -1.f; if (!Eco->IsMenuOpen()) { Break(FMath::RandRange(0, 2)); } }
	// následky
	if (bBroken[1]) { Eco->BaseO2 = FMath::Max(0.0, Eco->BaseO2 - 0.012 * Dt); }
	FxT -= Dt;
	for (int32 K = 0; K < 3; ++K)
	{
		if (!bBroken[K] || !Sparks.IsValidIndex(K)) { continue; }
		const bool bFlash = FMath::FRand() < 0.25f;
		Sparks[K]->SetIntensity(bFlash ? FMath::FRandRange(30.f, 90.f) : (K == 1 ? 6.f : 2.f));
		if (FxT <= 0.f) { LunarFx::Burst(GetWorld(), Sparks[K]->GetComponentLocation(), K == 1 ? FLinearColor(0.85f, 0.9f, 1.f) : FLinearColor(1.f, 0.6f, 0.15f), K == 1 ? 10 : 6); }
	}
	if (FxT <= 0.f) { FxT = 0.35f; }
	// oprava: drž E u porouchaného místa
	Near = -1;
	for (int32 K = 0; K < Sites.Num(); ++K) { if (bBroken[K] && FVector::Dist(Me->GetActorLocation(), Sites[K]) < 300.f) { Near = K; } }
	if (Near >= 0 && PC->IsInputKeyDown(EKeys::E))
	{
		const float Was = Hold; Hold += Dt;
		if (FMath::Fmod(Was, 0.6f) > FMath::Fmod(Hold, 0.6f)) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 1.6f); }
		if (Hold >= 3.5f) { Fix(Near); Hold = 0.f; }
	}
	else { Hold = 0.f; }
}

void ALunarFault::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || Near < 0) { return; }
	const float S = C->SizeY / 720.f; UFont* F = ALunarHUD::TermFont();
	const FString T = Hold > 0.f ? FString::Printf(TEXT("OPRAVUJI: %s"), FName_[Near]) : FString::Printf(TEXT("[E] DRŽ – OPRAVIT: %s"), FName_[Near]);
	float TW = 0.f, TH = 0.f; C->StrLen(F, T, TW, TH); TW *= 0.6f * S;
	const float X = C->SizeX * 0.5f - TW * 0.5f, Y = C->SizeY * 0.62f;
	H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), X - 12.f * S, Y - 6.f * S, TW + 24.f * S, 44.f * S);
	H->DrawText(T, FLinearColor(1.f, 0.62f, 0.16f), X, Y, F, 0.6f * S);
	H->DrawRect(FLinearColor(1.f, 0.62f, 0.16f), X, Y + 28.f * S, TW * FMath::Clamp(Hold / 3.5f, 0.f, 1.f), 5.f * S);
}

static FAutoConsoleCommandWithWorldAndArgs GFaultCmd(TEXT("lunar.fault"), TEXT("lunar.fault break 0|1|2 / fix"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarFault* F = ALunarFault::Get(W);
		if (!F || !A.Num()) { return; }
		if (A[0] == TEXT("break")) { F->Break(A.Num() > 1 ? FCString::Atoi(*A[1]) : 0); } else { for (int32 K = 0; K < 3; ++K) { F->Fix(K); } }
	}));

// lunar.faulttest: rozbije všechna tři místa, vyfotí každé zblízka, opraví podržením E (simulace) a ověří následky
static FAutoConsoleCommandWithWorld GFaultTest(TEXT("lunar.faulttest"), TEXT("Night faults test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarFault* F = ALunarFault::Get(W);
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!F || !Me || !E) { return; }
			if (N == 2) { GEngine->Exec(W, TEXT("lunar.night")); for (int32 K = 0; K < 3; ++K) { F->Break(K); } UE_LOG(LogTemp, Display, TEXT("Lunar: faulttest broken %d%d%d o2=%.2f"), F->bBroken[0], F->bBroken[1], F->bBroken[2], E->BaseO2); }
			const int32 K = (N - 3) / 3, St = (N - 3) % 3;
			if (N >= 3 && K < 3)
			{
				if (St == 0)
				{
					const FVector P = F->SiteAt(K);
					const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
					const FVector Back = Pl ? (P - Pl->PoleTop()).GetSafeNormal2D() : FVector::ForwardVector;
					Me->SetActorLocation(P + Back * 700.f + FVector(0, 0, 120), false, nullptr, ETeleportType::TeleportPhysics);
					Me->SetActorRotation((-Back).Rotation()); PC->SetControlRotation((-Back).Rotation() + FRotator(-8, 0, 0));
				}
				if (St == 2) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/fault_%d.png"), K), true, false); }
			}
			if (N == 13) { UE_LOG(LogTemp, Display, TEXT("Lunar: faulttest o2 after=%.2f"), E->BaseO2); for (int32 Q = 0; Q < 3; ++Q) { F->Fix(Q); } UE_LOG(LogTemp, Display, TEXT("Lunar: faulttest fixed %d%d%d"), F->bBroken[0], F->bBroken[1], F->bBroken[2]); }
			if (N == 15) { GEngine->Exec(W, TEXT("quit")); W->GetTimerManager().ClearTimer(H1); }
		}), 1.f, true);
	}));
