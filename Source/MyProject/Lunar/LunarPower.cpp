#include "Lunar/LunarPower.h"
#include "Lunar/LunarFault.h"
#include "Lunar/LunarHomeDust.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarContract.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "TimerManager.h"

double LunarPower::EnergyCap(const ULunarEconomySubsystem* Eco) { return BatCap[FMath::Clamp(Eco ? Eco->GetLevel(TEXT("pw_bat")) : 0, 0, 3)]; }
double LunarPower::O2Cap(const ULunarEconomySubsystem* Eco) { return TankCap[FMath::Clamp(Eco ? Eco->GetLevel(TEXT("pw_tank")) : 0, 0, 2)]; }

namespace
{
	ALunarPlanet* PwPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; }
	UMaterialInstanceDynamic* PwGlowMat(UObject* Outer, UStaticMeshComponent* C, const FLinearColor& Col)
	{
		UMaterialInstanceDynamic* M = LunarVisual::Solid() ? UMaterialInstanceDynamic::Create(LunarVisual::Solid(), Outer) : nullptr;
		if (M && C) { M->SetVectorParameterValue(TEXT("Color"), Col); M->SetScalarParameterValue(TEXT("Glow"), 0.f); C->SetMaterial(0, M); }
		return M;
	}
}

ALunarPower::ALunarPower()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarPower* ALunarPower::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarPower>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPower>(const_cast<UWorld*>(W)) : nullptr;
}

UStaticMeshComponent* ALunarPower::Part(const TCHAR* Mesh, const FVector& Loc, float Yaw, const FVector& Scale, bool bCollide)
{
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Mesh);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(SM ? SM : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	C->SetupAttachment(RootComponent);
	C->SetWorldTransform(FTransform(FRotator(0.f, Yaw, 0.f), Loc, Scale) * RoomTf);
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

// místnost ENERGIE: levý šestiúhelník základny (středem x = -HexX), stroje u zadní stěny, reaktor vpředu, panely na střeše
void ALunarPower::Build()
{
	ALunarPlanet* Pl = PwPlanet(GetWorld());
	if (!Pl || Pl->GetCells() <= 0) { return; }
	bBuilt = true;
	RoomTf = FTransform(Pl->PoleTop() + FVector(-LunarBase::HexX, 0.0, 0.0));
	Part(TEXT("/Game/Art/Meshes/SM_Pw_RTG.SM_Pw_RTG"), FVector(-820.f, -660.f, 0.f), 90.f);
	UStaticMeshComponent* Ref = Part(TEXT("/Game/Art/Meshes/SM_Pw_Refinery.SM_Pw_Refinery"), FVector(-60.f, -690.f, 0.f), 90.f);
	UStaticMeshComponent* Con = Part(TEXT("/Game/Art/Meshes/SM_Pw_Console.SM_Pw_Console"), FVector(330.f, -650.f, 0.f), 90.f);
	ConsolePos = RoomTf.TransformPosition(FVector(330.f, -580.f, 100.f));
	auto Glow = [&](UStaticMeshComponent* Parent, const TCHAR* Mesh, const FVector& Rel, const FVector& Sc) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh)); C->SetupAttachment(Parent);
		C->SetRelativeLocation(Rel); C->SetRelativeScale3D(Sc); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		C->RegisterComponent(); return C;
	};
	Melt = Glow(Ref, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(78.f, 0.f, 115.f), FVector(0.02f, 0.62f, 0.34f));
	MMelt = PwGlowMat(this, Melt, FLinearColor(1.f, 0.42f, 0.08f));
	MeltLight = NewObject<UPointLightComponent>(this); MeltLight->SetupAttachment(Melt); MeltLight->SetRelativeLocation(FVector(800.f, 0.f, 0.f));
	MeltLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f)); MeltLight->SetAttenuationRadius(500.f); MeltLight->SetCastShadows(false); MeltLight->SetIntensity(0.f); MeltLight->RegisterComponent();
	Screen = Glow(Con, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(8.f, 0.f, 130.f), FVector(0.01f, 0.54f, 0.38f));
	MScreen = PwGlowMat(this, Screen, FLinearColor(0.2f, 0.9f, 1.f));
	ReactorMesh = Part(TEXT("/Game/Art/Meshes/SM_Pw_Reactor.SM_Pw_Reactor"), FVector(480.f, 830.f, 0.f), -120.f);   // u pravé šikmé zdi, ne uprostřed
	Core = Glow(ReactorMesh, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(58.f, 0.f, 130.f), FVector(0.03f, 0.3f, 1.1f));
	MCore = PwGlowMat(this, Core, FLinearColor(0.15f, 1.f, 0.85f));
	CoreLight = NewObject<UPointLightComponent>(this); CoreLight->SetupAttachment(Core); CoreLight->SetRelativeLocation(FVector(1500.f, 0.f, 0.f));
	CoreLight->SetLightColor(FLinearColor(0.2f, 1.f, 0.85f)); CoreLight->SetAttenuationRadius(700.f); CoreLight->SetCastShadows(false); CoreLight->SetIntensity(0.f); CoreLight->RegisterComponent();
	Hum = LunarAudio::MakeLoop(Ref, TEXT("SFX_Quake_Loop"), 0.25f, 1800.f);
}

void ALunarPower::Refresh(ULunarEconomySubsystem* Eco)
{
	const int32 Bat = Eco->GetLevel(TEXT("pw_bat")), Tank = Eco->GetLevel(TEXT("pw_tank")), Sol = Eco->GetLevel(TEXT("pw_solar")), Rea = Eco->GetLevel(TEXT("pw_reactor"));
	if (Bat != BuiltBat) // regály baterií: první u zadní stěny, další podél levé stěny
	{
		for (UStaticMeshComponent* C : BatRacks) { C->DestroyComponent(); } BatRacks.Reset(); BatLeds.Reset();
		static const FVector Pos[4] = { FVector(-470.f, -700.f, 0.f), FVector(-900.f, -330.f, 0.f), FVector(-900.f, -10.f, 0.f), FVector(-900.f, 310.f, 0.f) };
		static const float Yaw[4] = { 90.f, 0.f, 0.f, 0.f };
		for (int32 K = 0; K <= Bat; ++K)
		{
			UStaticMeshComponent* R = Part(TEXT("/Game/Art/Meshes/SM_Pw_Battery.SM_Pw_Battery"), Pos[K], Yaw[K]);
			BatRacks.Add(R);
			for (int32 L = 0; L < 4; ++L)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); C->SetupAttachment(R);
				C->SetRelativeLocation(FVector(37.f, 20.f, 35.f + 45.f * L)); C->SetRelativeScale3D(FVector(0.02f, 0.7f, 0.07f));
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->RegisterComponent();
				PwGlowMat(this, C, FLinearColor(0.2f, 1.f, 0.4f));
				BatLeds.Add(C);
			}
		}
		BuiltBat = Bat;
	}
	if (Tank != BuiltTank)
	{
		for (UStaticMeshComponent* C : TankRacks) { C->DestroyComponent(); } TankRacks.Reset();
		static const FVector Pos[3] = { FVector(-870.f, 660.f, 0.f), FVector(-725.f, 745.f, 0.f), FVector(-150.f, 1075.f, 0.f) };   // u levé šikmé zdi (TECHNIKA: všechno u stěn)
		static const float Yaw[3] = { -60.f, -60.f, -60.f };
		for (int32 K = 0; K <= Tank; ++K) { TankRacks.Add(Part(TEXT("/Game/Art/Meshes/SM_Pw_O2Tank.SM_Pw_O2Tank"), Pos[K], Yaw[K])); }
		O2Gauge = NewObject<UStaticMeshComponent>(this);
		O2Gauge->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); O2Gauge->SetupAttachment(TankRacks[0]);
		O2Gauge->SetRelativeLocation(FVector(22.f, 55.f, 140.f)); O2Gauge->SetRelativeScale3D(FVector(0.02f, 0.12f, 0.12f));
		O2Gauge->SetCollisionEnabled(ECollisionEnabled::NoCollision); O2Gauge->RegisterComponent();
		LunarVisual::Tint(O2Gauge, FLinearColor(0.2f, 0.6f, 1.f), 4.f);
		BuiltTank = Tank;
	}
	if (Sol != BuiltSolar) // panely na střeše levého šestiúhelníku (střecha asi 5 m)
	{
		for (UStaticMeshComponent* C : Solars) { C->DestroyComponent(); } Solars.Reset();
		static const FVector Pos[6] = { FVector(-450.f, -350.f, 520.f), FVector(0.f, -350.f, 520.f), FVector(450.f, -350.f, 520.f), FVector(-450.f, 350.f, 520.f), FVector(0.f, 350.f, 520.f), FVector(450.f, 350.f, 520.f) };
		for (int32 K = 0; K < FMath::Min(Sol, 6); ++K) { Solars.Add(Part(TEXT("/Game/Art/Meshes/SM_Pw_Solar.SM_Pw_Solar"), Pos[K], 180.f, FVector(1.6f), false)); }
		BuiltSolar = Sol;
	}
	if (Rea != BuiltReactor) { ReactorMesh->SetVisibility(Rea > 0, true); ReactorMesh->SetCollisionEnabled(Rea > 0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); BuiltReactor = Rea; }
}

void ALunarPower::Persist(ULunarEconomySubsystem* Eco)
{
	Eco->SetLevel(TEXT("pw_e"), FMath::RoundToInt(Eco->Energy * 100.0)); Eco->SetLevel(TEXT("pw_o2"), FMath::RoundToInt(Eco->BaseO2 * 100.0));
	Eco->SetLevel(TEXT("pw_rk"), FMath::RoundToInt(Eco->RefineKg * 100.0)); Eco->SetLevel(TEXT("pw_ri"), FMath::RoundToInt(Eco->RefineIronKg * 100.0));
	Eco->SetLevel(TEXT("pw_fk"), FMath::RoundToInt(Eco->ReactorKg * 100.0));
}

bool ALunarPower::Buy(int32 What)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (!Eco) { return false; }
	int32 Cost = 0; FName Lvl; int32 Max = 0;
	switch (What)
	{
	case 0: Lvl = TEXT("pw_bat"); Max = 3; Cost = Eco->GetLevel(Lvl) < Max ? LunarPower::BatCost[Eco->GetLevel(Lvl)] : 0; break;
	case 1: Lvl = TEXT("pw_tank"); Max = 2; Cost = Eco->GetLevel(Lvl) < Max ? LunarPower::TankCost[Eco->GetLevel(Lvl)] : 0; break;
	case 2: Lvl = TEXT("pw_ref"); Max = 2; Cost = Eco->GetLevel(Lvl) < Max ? LunarPower::RefCost[Eco->GetLevel(Lvl)] : 0; break;
	case 3: Lvl = TEXT("pw_reactor"); Max = 1; Cost = LunarPower::ReactorCost; break;
	case 4: Lvl = TEXT("pw_solar"); Max = LunarPower::SolarMax; Cost = LunarPower::SolarCost; if (!DN || DN->GetDay() < LunarPower::SolarDay) { return false; } break;
	default: return false;
	}
	if (Eco->GetLevel(Lvl) >= Max || Eco->GetCredits() < Cost) { return false; }
	Eco->AddCredits(-Cost); Eco->SetLevel(Lvl, Eco->GetLevel(Lvl) + 1);
	LunarAudio::Play2D(this, TEXT("SFX_Upgrade"));
	Refresh(Eco);
	return true;
}

double ALunarPower::PourHere()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	return Eco ? Eco->Pour(1.0) : 0.0;
}

void ALunarPower::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (!bBuilt) { Build(); return; }
	if (!Eco || !DN) { return; }
	if (!bLoaded) // ze savu (nebo první start: plné baterie z půlky, 6 kg kyslíku)
	{
		bLoaded = true;
		if (Eco->GetLevel(TEXT("pw_init")) == 0) { Eco->SetLevel(TEXT("pw_init"), 1); Eco->Energy = 15.0; Eco->BaseO2 = 6.0; Persist(Eco); }
		else
		{
			Eco->Energy = Eco->GetLevel(TEXT("pw_e")) / 100.0; Eco->BaseO2 = Eco->GetLevel(TEXT("pw_o2")) / 100.0;
			Eco->RefineKg = Eco->GetLevel(TEXT("pw_rk")) / 100.0; Eco->RefineIronKg = Eco->GetLevel(TEXT("pw_ri")) / 100.0; Eco->ReactorKg = Eco->GetLevel(TEXT("pw_fk")) / 100.0;
		}
	}
	Refresh(Eco);
	T += Dt;
	const bool bFrozen = Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld());
	const double Cap = LunarPower::EnergyCap(Eco), O2Cap = LunarPower::O2Cap(Eco);
	// výroba
	GenRTG = LunarPower::RTG * (ALunarFault::IsBroken(GetWorld(), 2) ? 0.25 : 1.0);   // noční porucha: přerušený kabel RTG
	GenSolar = !DN->IsDark() ? LunarPower::SolarKW * Eco->GetLevel(TEXT("pw_solar")) : 0.0;
	bBurning = Eco->GetLevel(TEXT("pw_reactor")) > 0 && Eco->ReactorKg > 0.0005 && Eco->Energy < Cap - 0.05;
	GenReactor = bBurning ? LunarPower::ReactorBurn * LunarPower::ReactorKWhPerKg * 60.0 : 0.0;
	// spotřeba
	const float Clog = ALunarHomeDust::Clog(GetWorld());   // prach v hale ucpává filtry
	LoadBase = Eco->bPowerOut ? LunarPower::EmergencyLoad : LunarPower::BaseLoad * (DN->IsDark() ? 1.8 : 1.0) + 0.4 * Clog;   // v noci svítí všechna světla
	LoadRobots = Eco->bEmergency ? 0.0 : LunarPower::RobotLoad * ALunarRobots::Owned(GetWorld(), 0);
	bRefining = !Eco->bEmergency && Eco->Energy > 2.0 && Eco->RefineKg + Eco->RefineIronKg > 0.0005 && Eco->BaseO2 < O2Cap - 0.005;   // rezerva 2 kWh: rafinérie základnu nevybije
	const double Rate = LunarPower::RefRate[FMath::Clamp(Eco->GetLevel(TEXT("pw_ref")), 0, 2)] * (1.0 - 0.4 * Clog);
	LoadRefinery = bRefining ? Rate * LunarPower::RefKWhPerKg * 60.0 : 0.0;
	Gen = GenRTG + GenSolar + GenReactor; Load = LoadBase + LoadRobots + LoadRefinery;
	if (!bFrozen)
	{
		if (bBurning) { Eco->ReactorKg = FMath::Max(0.0, Eco->ReactorKg - LunarPower::ReactorBurn * Dt); }
		if (bRefining)
		{
			double Take = Rate * Dt;
			const double I = FMath::Min(Take, Eco->RefineIronKg); Eco->RefineIronKg -= I; Take -= I;
			const double R = FMath::Min(Take, Eco->RefineKg); Eco->RefineKg -= R;
			Eco->BaseO2 = FMath::Min(O2Cap, Eco->BaseO2 + I * LunarPower::YieldIron + R * LunarPower::YieldRegolith);
		}
		Eco->Energy = FMath::Clamp(Eco->Energy + (Gen - Load) * Dt / 60.0, 0.0, Cap);
		LeakMsgT -= Dt;
		if (ALunarStation::BaseDoorOpen(GetWorld()) && Eco->BaseO2 > 0.0)   // otevřený vchod: vzduch utíká
		{
			Eco->BaseO2 = FMath::Max(0.0, Eco->BaseO2 - LunarPower::LeakKgS * Dt);
		}
		if (Eco->Energy <= 0.0 && !Eco->bPowerOut)
		{
			Eco->bPowerOut = true; Eco->bEmergency = true;
			LunarAudio::Play2D(this, TEXT("SFX_PowerDown"), 0.9f, 0.8f);
			Eco->ShowMessage(FText::FromString(TEXT("BATERIE ZÁKLADNY JSOU PRÁZDNÉ. Nouzové napájení: stroje a rafinérie stojí, svítilna se nenabíjí.")), 7.f);
		}
		else if (Eco->bPowerOut && Eco->Energy >= 3.0)
		{
			Eco->bPowerOut = false; Eco->bEmergency = false;
			LunarAudio::Play2D(this, TEXT("SFX_PowerUp"), 0.8f);
			Eco->ShowMessage(FText::FromString(TEXT("Baterie se nabily. Napájení základny obnoveno.")), 4.f);
		}
	}
	// stroje: tavenina, jádro, LED baterií, obrazovka, hučení
	if (MMelt) { MMelt->SetScalarParameterValue(TEXT("Glow"), bRefining ? 6.f + 3.f * FMath::Sin(T * 7.f) * FMath::Sin(T * 2.3f) : 0.3f); }
	if (MeltLight) { MeltLight->SetIntensity(bRefining ? 1800.f + 600.f * FMath::Sin(T * 9.f) : 0.f); }
	if (MCore) { MCore->SetScalarParameterValue(TEXT("Glow"), bBurning ? 10.f + 4.f * FMath::Sin(T * 3.f) : Eco->ReactorKg > 0.0005 ? 2.f : 0.f); }
	if (CoreLight) { CoreLight->SetIntensity(bBurning ? 2500.f + 800.f * FMath::Sin(T * 3.f) : 0.f); }
	if (MScreen) { MScreen->SetScalarParameterValue(TEXT("Glow"), Eco->bPowerOut ? (FMath::Fmod(T, 1.f) < 0.5f ? 3.f : 0.f) : 4.f); }
	if (Hum) { LunarAudio::SetOn(Hum, bRefining && !bFrozen, 0.6f); }
	const int32 Lit = FMath::CeilToInt(BatLeds.Num() * (Cap > 0.0 ? Eco->Energy / Cap : 0.0));
	for (int32 K = 0; K < BatLeds.Num(); ++K) { BatLeds[K]->SetVisibility(K < Lit || (K == Lit && FMath::Fmod(T, 0.8f) < 0.4f && Gen > Load)); }
	// [E] u pultu = menu ENERGIE, u násypky = vysypat do rafinérie
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	bNear = false;
	if (Me && Eco->StationMenu == 0 && !bFrozen && !Eco->bDriving)
	{
		const float DCon = FVector::Dist(Me->GetActorLocation(), ConsolePos), DRef = FVector::Dist(Me->GetActorLocation(), RoomTf.TransformPosition(FVector(-60.f, -560.f, 100.f)));
		if (DCon < 230.f) { bNear = true; if (PC->WasInputKeyJustPressed(EKeys::E)) { LunarStationUi::Open(Eco, PC, 7); } }
		else if (DRef < 230.f && PC->WasInputKeyJustPressed(EKeys::E))
		{
			const double Kg = PourHere();
			Eco->ShowMessage(FText::FromString(Kg < 0.01 ? FString(TEXT("V nástrojích nemáš žádný prach.")) : FString::Printf(TEXT("Do rafinérie: %.1f kg prachu (asi %.2f kg kyslíku)."), Kg, Kg * LunarPower::YieldRegolith)), 4.f);
		}
	}
	SaveT -= Dt;
	if (SaveT <= 0.f) { SaveT = 2.f; Persist(Eco); }
}

void ALunarPower::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	const ALunarPlanet* Pl = PwPlanet(GetWorld());
	if (!C || !Eco || !Me || !Pl || !bLoaded || Eco->StationMenu != 0) { return; }
	const double Cap = LunarPower::EnergyCap(Eco), O2Cap = LunarPower::O2Cap(Eco);
	const bool bLow = Eco->Energy < Cap * 0.15 || Eco->BaseO2 < 1.5;
	if (Pl->IsInBase(Me->GetActorLocation()) || bLow) // malý panel nad nádrží: elektřina a kyslík základny
	{
		const float X = ALunarHUD::LeftX, Y = 720.f - 24.f - 88.f - 30.f - 12.f - 52.f;   // vlevo dole nad panelem skafandru (720p)
		const double Net = Gen - Load;
		const bool bPwLow = Eco->bPowerOut || Eco->Energy < Cap * 0.15, bO2Low = Eco->BaseO2 < 1.5;
		H->HoloPanel(X, Y, 250.f, 52.f, TEXT("ZÁKLADNA"), bPwLow || bO2Low ? LunarHolo::HDanger : LunarHolo::HCyan);
		H->HoloText(TEXT("PROUD"), X + 10.f, Y + 5.f, LunarHolo::HCyanDim, 0.42f);
		H->HoloBar(X + 72.f, Y + 10.f, 62.f, 6.f, static_cast<float>(Eco->Energy / FMath::Max(Cap, 1.0)), bPwLow ? LunarHolo::HDanger : LunarHolo::HAmber, 0.f, 5.f);
		H->HoloText(FString::Printf(TEXT("%.1f kWh %+.1f kW"), Eco->Energy, Net), X + 142.f, Y + 4.f, bPwLow ? LunarHolo::HDanger : LunarHolo::HBone, 0.42f);
		H->HoloText(TEXT("KYSLÍK"), X + 10.f, Y + 27.f, LunarHolo::HCyanDim, 0.42f);
		H->HoloBar(X + 72.f, Y + 32.f, 62.f, 6.f, static_cast<float>(Eco->BaseO2 / FMath::Max(O2Cap, 1.0)), bO2Low ? LunarHolo::HDanger : LunarHolo::HCyan, 0.f, 5.f);
		H->HoloText(FString::Printf(TEXT("%.1f kg%s"), Eco->BaseO2, bRefining ? TEXT("  rafinérie") : TEXT("")), X + 142.f, Y + 26.f, bO2Low ? LunarHolo::HDanger : LunarHolo::HBone, 0.42f);
	}
	FString Prompt;
	if (bNear) { Prompt = TEXT("[E] ENERGIE"); }
	else if (FVector::Dist(Me->GetActorLocation(), RoomTf.TransformPosition(FVector(-60.f, -560.f, 100.f))) < 230.f) { Prompt = TEXT("[E] vysypat prach do rafinérie (kyslík)"); }
	if (!Prompt.IsEmpty())
	{
		H->HoloPrompt(Prompt);   // holo výzva (LunarHUD::HoloPrompt)
	}
}

void ALunarPower::TestLayout()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!Me) { return; }
	Me->SetActorLocation(RoomTf.TransformPosition(FVector(0.f, 450.f, 110.f)), false, nullptr, ETeleportType::TeleportPhysics);
	Me->SetActorRotation(FRotator(0.f, -90.f, 0.f)); Me->PlanetLookDown(10.f);
}

// lunar.power fill|empty|info|room
static FAutoConsoleCommandWithWorldAndArgs GPowerCmd(TEXT("lunar.power"), TEXT("lunar.power fill|empty|info|room|rich"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarPower* P = ALunarPower::Get(W);
		ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
		if (!P || !Eco || !A.Num()) { return; }
		if (A[0] == TEXT("fill")) { Eco->Energy = LunarPower::EnergyCap(Eco); Eco->BaseO2 = LunarPower::O2Cap(Eco); }
		else if (A[0] == TEXT("empty")) { Eco->Energy = 0.0; }
		else if (A[0] == TEXT("room")) { P->TestLayout(); }
		else if (A[0] == TEXT("rich")) { for (const TCHAR* L : { TEXT("pw_bat"), TEXT("pw_tank"), TEXT("pw_ref"), TEXT("pw_reactor") }) { Eco->SetLevel(L, 3); } Eco->SetLevel(TEXT("pw_tank"), 2); Eco->SetLevel(TEXT("pw_ref"), 2); Eco->SetLevel(TEXT("pw_reactor"), 1); Eco->SetLevel(TEXT("pw_solar"), 6); Eco->ReactorKg = 3.0; Eco->RefineKg = 20.0; }
		UE_LOG(LogTemp, Display, TEXT("Lunar: power E %.2f/%.0f O2 %.2f/%.0f gen %.2f load %.2f ref %d burn %d hopper %.1f+%.1f fuel %.2f out %d"), Eco->Energy, LunarPower::EnergyCap(Eco), Eco->BaseO2, LunarPower::O2Cap(Eco), P->Gen, P->Load, P->bRefining, P->bBurning, Eco->RefineKg, Eco->RefineIronKg, Eco->ReactorKg, Eco->bPowerOut);
	}));

// lunar.basetest: místnost ENERGIE, skříň SKAFANDR (vše na max), obě menu, denní zakázka se sloupem, výpadek proudu (screenshoty base_*.png)
static FAutoConsoleCommandWithWorld GBaseTest(TEXT("lunar.basetest"), TEXT("Energy / suit / contract test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			ALunarPower* Pw = ALunarPower::Get(W);
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/base_%02d_%s.png"), N, Nm), true, false); };
			if (!Eco || !Me || !Pw) { return; }
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.day")); }
			if (N == 2) { GEngine->Exec(W, TEXT("lunar.power rich")); GEngine->Exec(W, TEXT("lunar.suit max")); Eco->AddCredits(20000); }
			if (N == 3) { Pw->TestLayout(); }
			if (N == 5) { Shot(TEXT("power_room")); GEngine->Exec(W, TEXT("lunar.power info")); }
			if (N == 6) { GEngine->Exec(W, TEXT("lunar.suit room")); }
			if (N == 8) { Shot(TEXT("suit")); }
			if (N == 9) { LunarStationUi::Open(Eco, PC, 7); }
			if (N == 10) { Shot(TEXT("menu_power")); }
			if (N == 11) { LunarStationUi::Close(Eco, PC); LunarStationUi::Open(Eco, PC, 6); }
			if (N == 12) { Shot(TEXT("menu_suit")); }
			if (N == 13) { LunarStationUi::Close(Eco, PC); GEngine->Exec(W, TEXT("lunar.contract zones")); }
			if (N == 14)
			{
				TArray<FVector> Pts;
				if (const ALunarContract* Ct = ALunarContract::Get(W)) { Ct->MapPoints(Pts); UE_LOG(LogTemp, Display, TEXT("Lunar: basetest contract %s / %s"), *Ct->Title(), *Ct->Progress()); }
				const ALunarPlanet* Pl = PwPlanet(W);
				if (Pts.Num() && Pl)
				{
					const FVector U = (Pts[0] - Pl->Center()).GetSafeNormal(), Tn = FVector::CrossProduct(U, FVector::ForwardVector).GetSafeNormal();
					const FVector At = Pl->SurfacePoint((Pts[0] + Tn * 3500.0 - Pl->Center()).GetSafeNormal());
					const FVector Up = (At - Pl->Center()).GetSafeNormal();
					Me->SetActorLocation(At + Up * 200.0, false, nullptr, ETeleportType::TeleportPhysics);
					const FVector Dir = Pts[0] - At;
					Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Dir - Up * FVector::DotProduct(Dir, Up), Up).Rotator()); Me->PlanetLookDown(-8.f);
				}
			}
			if (N == 16) { Shot(TEXT("contract")); }
			if (N == 17) { GEngine->Exec(W, TEXT("lunar.power empty")); Eco->SetLevel(TEXT("pw_reactor"), 0); Eco->SetLevel(TEXT("pw_solar"), 0); Eco->RefineKg = 0.0; }
			if (N == 19) { GEngine->Exec(W, TEXT("lunar.power info")); Shot(TEXT("blackout")); }
			if (N == 20) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));
