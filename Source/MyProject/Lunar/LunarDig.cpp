#include "Lunar/LunarDig.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarTools.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "TimerManager.h"

namespace
{
	const FName DigLvl(TEXT("dig")), AshLvl(TEXT("ash")), LostLvlD(TEXT("lost"));
	const TCHAR* const AshWho[4] = { TEXT("Petr"), TEXT("Mirek"), TEXT("Lenka"), TEXT("Tomáš") };
	const TCHAR* const StoneLines[5] = {
		TEXT("Kámen se znaky: „NEPOČÍTEJ DNY. ONO JE POČÍTÁ ZA TEBE.“"),
		TEXT("Kámen se znaky: „KAŽDÝ ZAMETAČ ZAMETÁ PO TOM PŘEDCHOZÍM.“"),
		TEXT("Kámen se znaky: „POD PRACHEM JE DALŠÍ PRACH. POD NÍM JSME MY.“"),
		TEXT("Kámen se znaky: „KDYŽ PÍPÁ A NIC TAM NENÍ, NEOTÁČEJ SE.“"),
		TEXT("Kámen se znaky: „212 - 211 - 210 - ...“") };
	const FVector DigWreckDir = ALunarDig::WreckDir();   // ~330 m od základny po povrchu
	ADayNightDirector* DgDirector(UWorld* W) { return W && TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr; }
}

// Test: pohled hráče daným světovým směrem. Na planetě se kamera neřídí ovladačem: otočí se postava a nastaví sklon (PlanetPitch).
static void DgLook(APlayerController* PC, APawn* Me, const FVector& WorldDir)
{
	AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(Me->GetWorld()) ? *TActorIterator<ALunarPlanet>(Me->GetWorld()) : nullptr;
	if (!Ch || !Pl) { PC->SetControlRotation(WorldDir.Rotation()); return; }
	const FVector Up = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal(), D = WorldDir.GetSafeNormal();
	const FVector Flat = (D - Up * FVector::DotProduct(D, Up)).GetSafeNormal();
	if (!Flat.IsNearlyZero()) { Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Flat, Up).Rotator()); }
	Ch->PlanetLookDown(-FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(D, Up), -1.0, 1.0))));   // na planetě: natočení postavy + sklon kamery
}

ALunarDig::ALunarDig()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarDig* ALunarDig::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarDig>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarDig>(const_cast<UWorld*>(W)) : nullptr;
}

ALunarPlanet* ALunarDig::Planet() const
{
	return TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
}

FVector ALunarDig::Gnd(const FVector& Dir, float Off) const
{
	const ALunarPlanet* Pl = Planet();
	const FVector D = Dir.GetSafeNormal();
	return Pl ? Pl->SurfacePoint(D) + D * Off : FVector::ZeroVector;
}

int32 ALunarDig::UrnCount() const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const int32 M = Eco ? Eco->GetLevel(AshLvl) : 0;
	return (M & 1) + ((M >> 1) & 1) + ((M >> 2) & 1) + ((M >> 3) & 1);
}

UStaticMeshComponent* ALunarDig::Part(const TCHAR* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, bool bCollide)
{
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Mesh);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(SM ? SM : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	C->SetupAttachment(RootComponent);
	C->SetWorldTransform(FTransform(Rot, Loc, Scale) * WreckTf);
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->RegisterComponent();
	if (!SM) { LunarVisual::Tint(C, FLinearColor(0.5f, 0.5f, 0.5f)); }
	return C;
}

void ALunarDig::Init()
{
	ALunarPlanet* Pl = Planet();
	if (!Pl || Pl->GetCells() <= 0) { return; }
	bInit = true;
	// vrak: osa modulu míří na „východ“ v tečné rovině, mírně nakloněný (vchod +X níž)
	{
		const FVector Up = DigWreckDir, East = FVector::CrossProduct(FVector::UpVector, Up).GetSafeNormal();
		WreckPos = Gnd(Up, -40.f);
		WreckTf = FTransform(FRotator(-5.f, 0.f, 8.f)) * FTransform(FRotationMatrix::MakeFromZX(Up, East).Rotator(), WreckPos);
	}
	BuildWreck();
	// prach posádky: Petr u podhoubí, Mirek u vraku, Lenka pod oknem kapsle 7, Tomáš na okraji Kráteru ticha
	{
		const FVector Sd = ALunarAmbience::SilenceDir();
		const FVector Edge = Sd.RotateAngleAxisRad(1500.0 / Pl->Radius, FVector::CrossProduct(Sd, FVector::UpVector).GetSafeNormal());
		const double A0 = 1.2, Z0 = 2.2, A2 = 0.42, Z2 = -0.6;   // ponytail: pevné směry; až budou mít podhoubí a kapsle veřejnou polohu, brát ji
		AshPos[0] = Gnd(FVector(FMath::Sin(A0) * FMath::Cos(Z0), FMath::Sin(A0) * FMath::Sin(Z0), FMath::Cos(A0)), 0.f);
		AshPos[1] = WreckTf.TransformPosition(FVector(650.f, -320.f, 0.f));
		AshPos[2] = Gnd(FVector(FMath::Sin(A2) * FMath::Cos(Z2), FMath::Sin(A2) * FMath::Sin(Z2), FMath::Cos(A2)), 0.f);
		AshPos[3] = Gnd(Edge, 0.f);
		AshPos[1] = Gnd(AshPos[1] - Pl->Center(), 0.f);
	}
	// zakopané nálezy: deterministicky, dál než 70 m od základny
	FRandomStream R(211);
	const uint8 Kinds[16] = { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3 };
	for (int32 K = 0; K < 16; ++K)
	{
		FVector D;
		if (Kinds[K] == 3) { D = WreckTf.TransformPosition(FVector(250.f, -700.f, 0.f)) - Pl->Center(); }          // plán magnetu v troskách
		else if (K == 14 || K == 13) { D = WreckTf.TransformPosition(FVector(K == 14 ? -500.f : 900.f, K == 14 ? 600.f : -200.f, 0.f)) - Pl->Center(); } // šrot u vraku
		else { do { D = R.VRand(); } while (D.Z > FMath::Cos(7000.0 / Pl->Radius)); }
		Finds.Add({ Gnd(D, -25.f), Kinds[K] });
		const FString Mesh = Kinds[K] == 1 ? FString::Printf(TEXT("/Game/Art/Meshes/SM_Glyph_%d.SM_Glyph_%d"), K % 4, K % 4) : FString(TEXT("/Game/Art/Meshes/SM_Dig_Box.SM_Dig_Box"));
		UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *Mesh);
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(SM ? SM : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetVisibility(false);
		C->SetWorldScale3D(FVector(SM ? 1.f : 0.3f));
		C->RegisterComponent();
		if (Kinds[K] == 1) { LunarVisual::Tint(C, FLinearColor(0.35f, 0.33f, 0.3f), 0.4f); }
		FindMesh.Add(C);
	}
	GlowL = NewObject<UPointLightComponent>(this);
	GlowL->SetupAttachment(RootComponent); GlowL->SetLightColor(FLinearColor(0.2f, 1.f, 0.85f)); GlowL->SetAttenuationRadius(900.f);
	GlowL->SetIntensity(0.f); GlowL->SetCastShadows(false); GlowL->RegisterComponent();
	UE_LOG(LogTemp, Display, TEXT("Lunar: dig init, wreck %s, finds %d"), *WreckPos.ToString(), Finds.Num());
}

void ALunarDig::BuildWreck()
{
	Part(TEXT("/Game/Art/Meshes/SM_Wreck_Module.SM_Wreck_Module"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), true);
	Part(TEXT("/Game/Art/Meshes/SM_Wreck_Ring.SM_Wreck_Ring"), FVector(950.f, 650.f, -40.f), FRotator(6.f, 40.f, -14.f), FVector(1.f), true);
	Part(TEXT("/Game/Art/Meshes/SM_Wreck_Debris.SM_Wreck_Debris"), FVector(300.f, -750.f, -10.f), FRotator(0.f, 15.f, 0.f), FVector(1.f), true);
	Part(TEXT("/Game/Art/Meshes/SM_Sweeper.SM_Sweeper"), FVector(-750.f, -380.f, -25.f), FRotator(12.f, 130.f, -24.f), FVector(1.15f, 1.f, 0.42f), true); // rozmačkaný Z-1
	Drift = Part(TEXT("/Game/Art/Meshes/SM_Wreck_Drift.SM_Wreck_Drift"), FVector(390.f, 0.f, 30.f), FRotator::ZeroRotator, FVector(1.f), true);
	Plate = Part(TEXT("/Game/Art/Meshes/SM_Wreck_Plate.SM_Wreck_Plate"), FVector(18.f, 0.f, 58.f), FRotator::ZeroRotator, FVector(1.f), true);
	DataMod = Part(TEXT("/Game/Art/Meshes/SM_DataModule.SM_DataModule"), FVector(-250.f, -125.f, 110.f), FRotator(0.f, 20.f, 0.f), FVector(1.f), false);
	Alarm = NewObject<UPointLightComponent>(this); Alarm->SetupAttachment(RootComponent);
	Alarm->SetWorldLocation(WreckTf.TransformPosition(FVector(-200.f, 0.f, 360.f))); Alarm->SetLightColor(FLinearColor(1.f, 0.08f, 0.04f));
	Alarm->SetAttenuationRadius(700.f); Alarm->SetCastShadows(false); Alarm->RegisterComponent();
	Spark = NewObject<UPointLightComponent>(this); Spark->SetupAttachment(RootComponent);
	Spark->SetWorldLocation(WreckTf.TransformPosition(FVector(-120.f, 110.f, 250.f))); Spark->SetLightColor(FLinearColor(0.6f, 0.8f, 1.f));
	Spark->SetAttenuationRadius(400.f); Spark->SetCastShadows(false); Spark->SetIntensity(0.f); Spark->RegisterComponent();
	Flood = NewObject<UPointLightComponent>(this); Flood->SetupAttachment(RootComponent);   // nouzový reflektor u vchodu: na odvrácené straně je tma, vrak je vidět zdálky
	Flood->SetWorldLocation(WreckTf.TransformPosition(FVector(760.f, 260.f, 280.f))); Flood->SetLightColor(FLinearColor(1.f, 0.85f, 0.6f));
	Flood->SetAttenuationRadius(2600.f); Flood->SetIntensity(9000.f); Flood->SetCastShadows(true); Flood->RegisterComponent();
	Part(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(760.f, 260.f, 130.f), FRotator(0.f, 0.f, 6.f), FVector(0.06f, 0.06f, 1.4f), false);   // stojan reflektoru
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (Eco && Eco->GetLevel(TEXT("wreck_drift")) > 0) { Drift->DestroyComponent(); Drift = nullptr; DriftKg = 0.0; }
	if (Eco && Eco->GetLevel(TEXT("wreck_plate")) > 0) { Plate->SetWorldTransform(FTransform(FRotator(-82.f, 0.f, 0.f), FVector(190.f, 0.f, 70.f)) * WreckTf); Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision); PlateT = 99.f; }
	if (Eco && Eco->GetLevel(TEXT("zam211")) > 0) { DataMod->SetVisibility(false); }
}

void ALunarDig::Reward(int32 I)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || !Finds.IsValidIndex(I)) { return; }
	Eco->SetLevel(DigLvl, Eco->GetLevel(DigLvl) | (1 << I));
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.8f, 1.2f);
	switch (Finds[I].Kind)
	{
	case 0:
	{
		const int32 M = Eco->GetLevel(LostLvlD);
		int32 Free[8]; int32 Nf = 0; for (int32 B = 0; B < 8; ++B) { if (!(M & (1 << B))) { Free[Nf++] = B; } }
		if (Nf > 0)
		{
			Eco->SetLevel(LostLvlD, M | (1 << Free[FMath::RandRange(0, Nf - 1)]));
			Eco->ShowMessage(FText::FromString(TEXT("Magnet vytáhl z prachu osobní věc posádky. Odnes ji do krabice ZTRÁTY A NÁLEZY (sekce NÁKUP).")), 6.f);
			break;
		}
		[[fallthrough]];
	}
	case 2: Eco->AddCredits(250); Eco->RecordIncome(250); Eco->ShowMessage(FText::FromString(TEXT("Šrot z předchozí směny: +250 kr")), 4.f); break;
	case 1: Eco->AddCredits(120); Eco->RecordIncome(120); Eco->ShowMessage(FText::FromString(FString(StoneLines[I % 5]) + TEXT("  +120 kr")), 7.f); break;
	case 3: Eco->SetLevel(TEXT("mag_bp"), 1); Eco->ShowMessage(FText::FromString(TEXT("Plán vylepšení magnetu: detektor teď slyší dvakrát dál a magnet bere širší pruh.")), 6.f); break;
	default: break;
	}
}

bool ALunarDig::MagnetUse(const FVector& ViewLoc, const FVector& ViewDir, bool bFire, float Dt)
{
	bMagnet = true; MagnetSeen = 0.2f;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!bInit || !Eco) { return false; }
	// plech ve dveřích přepážky vraku: magnet ho odtáhne
	if (Plate && PlateT < 0.f && bFire)
	{
		FHitResult Hit;
		if (Plate->LineTraceComponent(Hit, ViewLoc, ViewLoc + ViewDir * 450.f, FCollisionQueryParams()))
		{
			PlateHold += Dt;
			Plate->AddLocalOffset(FMath::VRand() * 0.6f);
			if (PlateHold > 1.2f) { PlateT = 0.f; LunarAudio::PlayAt(this, TEXT("SFX_Metal_Drag"), Hit.ImpactPoint, 1.f, 3000.f); Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			return true;
		}
	}
	if (!bFire) { PlateHold = 0.f; }
	// vytahování nálezu: nejbližší do 2,5 m od hráče
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Me = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : ViewLoc;
	const int32 Taken = Eco->GetLevel(DigLvl);
	int32 Best = -1; double BestD = 250.0;
	for (int32 I = 0; I < Finds.Num(); ++I) { if (!(Taken & (1 << I))) { const double D = FVector::Dist(Me, Finds[I].Pos) - 120.0; if (D < BestD) { BestD = D; Best = I; } } }
	if (bFire && Best >= 0)
	{
		if (Pulling != Best) { Pulling = Best; ExtractT = 0.f; }
		ExtractT += Dt;
		const FVector Head = ViewLoc + ViewDir * 110.f;
		FindMesh[Best]->SetVisibility(true);
		FindMesh[Best]->SetWorldLocation(FMath::Lerp(Finds[Best].Pos, Head, FMath::SmoothStep(0.f, 1.f, ExtractT / 2.f)) + FMath::VRand() * 2.f);
		FindMesh[Best]->AddWorldRotation(FRotator(0.f, 90.f * Dt, 0.f));
		if (ExtractT >= 2.f) { FindMesh[Best]->SetVisibility(false); Reward(Best); Pulling = -1; ExtractT = 0.f; }
		return true;
	}
	if (Pulling >= 0 && FindMesh.IsValidIndex(Pulling)) { FindMesh[Pulling]->SetVisibility(false); }   // pustil LMB: nález spadne zpátky
	Pulling = -1; ExtractT = 0.f;
	return false;
}

void ALunarDig::OnAsh(const FVector& At, double Kg)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ALunarPlanet* Pl = Planet();
	if (!Eco || !Pl) { return; }
	for (int32 I = 0; I < 4; ++I)
	{
		if (FVector::Dist(At, AshPos[I]) > 300.f || (Eco->GetLevel(AshLvl) & (1 << I))) { continue; }
		if (AshMsgT <= 0.f) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Kartáček nabírá jemný bělavý prach. %s. Opatrně, do urny."), AshWho[I])), 5.f); LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.5f, 0.9f + 0.05f * I); AshMsgT = 8.f; }
		if (Pl->CountKind(AshPos[I], 90.0, ALunarPlanet::KAsh) * 100 <= AshTotal[I] * 15)
		{
			Eco->SetLevel(AshLvl, Eco->GetLevel(AshLvl) | (1 << I));
			const int32 N = UrnCount();
			Eco->ShowMessage(FText::FromString(N >= 4 ? FString(TEXT("Urna je plná. Za úsvitu ji rozptyl uprostřed Kráteru ticha."))
				: FString::Printf(TEXT("%s je v urně (%d / 4)."), AshWho[I], N)), 6.f);
			LunarAudio::Play2D(this, TEXT("SFX_Bell"), 0.35f, 1.3f);
		}
		break;
	}
}

double ALunarDig::SuckDrift(const FVector& ViewLoc, const FVector& ViewDir, double Reach, double MaxKg, float Dt, FVector& Hit)
{
	if (!Drift || DriftKg <= 0.0 || MaxKg <= 0.0) { return 0.0; }
	FHitResult H;
	if (!Drift->LineTraceComponent(H, ViewLoc, ViewLoc + ViewDir * Reach, FCollisionQueryParams())) { return 0.0; }
	Hit = H.ImpactPoint;
	const double Kg = FMath::Min3(MaxKg, DriftKg, 1.2 * Dt);
	DriftKg -= Kg;
	const float S = 0.2f + 0.8f * static_cast<float>(DriftKg / 30.0);
	Drift->SetWorldScale3D(FVector(S, S, S * S));
	if (DriftKg <= 0.05)
	{
		Drift->DestroyComponent(); Drift = nullptr; DriftKg = 0.0;
		if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->SetLevel(TEXT("wreck_drift"), 1); Eco->ShowMessage(FText::FromString(TEXT("Vchod do modulu je volný. Uvnitř je tma.")), 4.f); }
	}
	return Kg;
}

void ALunarDig::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ADayNightDirector* DN = DgDirector(GetWorld());
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	if (!bInit) { Init(); return; }
	if (!Eco || !Me || !DN) { return; }
	if (EndState > 0) { TickBurial(Dt, Me); return; }
	if (Eco->IsMenuOpen()) { return; }
	ALunarPlanet* Pl = Planet();
	if (!bPainted && Pl) // prach posádky: obarvit hromádky, které ještě nejsou v urně (po načtení prachu ze savu)
	{
		bPainted = true;
		for (int32 I = 0; I < 4; ++I) { if (!(Eco->GetLevel(AshLvl) & (1 << I))) { AshTotal[I] = FMath::Max(1, Pl->PaintKind(AshPos[I], 70.0, ALunarPlanet::KAsh)); } }
	}
	AshMsgT = FMath::Max(0.f, AshMsgT - Dt);
	NestCheck -= Dt;
	if (NestCheck <= 0.f) // starší savy: hnízdo, které vyrostlo na vraku, zmizí (trůn královny ne)
	{
		NestCheck = 5.f;
		for (ALunarNest* Ne : TActorRange<ALunarNest>(GetWorld())) { if (Ne->Tier < 4 && FMath::Acos(FMath::Clamp(FVector::DotProduct(Ne->Dir, DigWreckDir), -1.0, 1.0)) * (Pl ? Pl->Radius : 15000.0) < 7000.0) { UE_LOG(LogTemp, Display, TEXT("Lunar: dig removed nest near wreck")); Ne->Destroy(); } }
	}
	Prompt.Reset();
	const FVector P = Me->GetActorLocation();
	// úsvit: svítící prach vyhasne, otevře se okno pro POHŘEB
	const bool bDark = DN->IsDark();
	if (bWasDark && !bDark)
	{
		DawnT = 150.f;
		if (Eco->GlowKg > 0.01) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Svítící prach v nádrži vyhasl na obyčejný regolit (%.1f kg)."), Eco->GlowKg)), 5.f); Eco->GlowKg = 0.0; }
	}
	bWasDark = bDark; DawnT = FMath::Max(0.f, DawnT - Dt);
	if (GlowL) // svítící prach v nádrži: svítíš
	{
		const float G = static_cast<float>(FMath::Min(Eco->GlowKg, 2.0) / 2.0);
		GlowL->SetWorldLocation(P + (P - (Pl ? Pl->Center() : P)).GetSafeNormal() * 90.f);
		GlowL->SetIntensity(G > 0.f ? (900.f + 1500.f * G) * (0.8f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.f)) : 0.f);
	}
	// detektor
	MagnetSeen -= Dt; if (MagnetSeen <= 0.f) { bMagnet = false; }
	Signal = 0.f;
	if (bMagnet)
	{
		const double Range = Eco->GetLevel(TEXT("mag_bp")) > 0 ? 5000.0 : 2500.0;
		const int32 Taken = Eco->GetLevel(DigLvl);
		double Best = Range;
		for (int32 I = 0; I < Finds.Num(); ++I) { if (!(Taken & (1 << I))) { Best = FMath::Min(Best, FVector::Dist(P, Finds[I].Pos)); } }
		if (bPhantom) { Best = FMath::Min(Best, FVector::Dist(P, PhantomPos)); }
		if (FakeT > 0.f) { Best = FMath::Min(Best, FVector::Dist(P, FakeAt)); }
		Signal = FMath::Clamp(1.f - static_cast<float>(Best / Range), 0.f, 1.f);
		if (Signal > 0.02f)
		{
			BeepT -= Dt;
			if (BeepT <= 0.f) { BeepT = FMath::Lerp(1.4f, 0.07f, Signal * Signal); LunarAudio::Play2D(this, TEXT("SFX_Detector_Beep"), 0.45f, 0.9f + 0.5f * Signal); }
		}
		// signál, který jde za tebou (noc, venku, režie hororu)
		PhantomCheck -= Dt;
		if (!bPhantom && PhantomCheck <= 0.f && bDark && Pl && !Pl->IsInBase(P))
		{
			PhantomCheck = 25.f;
			if (ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("detektor: signál jde za tebou")))
			{
				bPhantom = true; PhantomT = 40.f;
				PhantomPos = Gnd(P - Pl->Center() - Me->GetActorForwardVector() * 2200.f, -20.f);
			}
		}
	}
	if (FakeT > 0.f)
	{
		FakeT -= Dt;
		if (FVector::Dist2D(P, FakeAt) < 250.f) { FakeT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.5f, 1.2f); Eco->ShowMessage(FText::FromString(TEXT("Detektor ukazuje 100 %. Pod prachem nic není. Ani stopa.")), 4.f); }
	}
	if (bPhantom)
	{
		PhantomT -= Dt;
		const FVector To = (P - PhantomPos);
		PhantomPos += To.GetSafeNormal() * 130.f * Dt;
		if (To.Size() < 300.f || PhantomT <= 0.f)
		{
			bPhantom = false;
			if (To.Size() < 300.f) { LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 0.9f, 0.7f); Eco->ShowMessage(FText::FromString(TEXT("Detektor ztichl. Za tebou nic není. Nebo už ne.")), 4.f); }
		}
	}
	// vrak: alarm, jiskry, plech, datový modul, kyslík
	if (Flood) { Flood->SetIntensity(FMath::FRand() < 0.004f ? 300.f : 9000.f); }   // reflektor občas škytne
	if (Alarm) { Alarm->SetIntensity(FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.6f) < 0.25f ? 2500.f : 0.f); }
	if (Spark)
	{
		SparkT -= Dt;
		if (SparkT <= 0.f) { SparkT = FMath::FRandRange(0.6f, 4.f); Spark->SetIntensity(4000.f); if (FVector::Dist(P, Spark->GetComponentLocation()) < 1500.f) { LunarAudio::PlayAt(this, TEXT("SFX_Amb_Flicker"), Spark->GetComponentLocation(), 0.6f, 1500.f); } }
		else { Spark->SetIntensity(FMath::Max(0.f, Spark->Intensity - 30000.f * Dt)); }
	}
	if (Plate && PlateT >= 0.f && PlateT < 3.f)
	{
		PlateT += Dt;
		const float A = FMath::SmoothStep(0.f, 1.f, PlateT / 3.f);
		Plate->SetWorldTransform(FTransform(FRotator(-82.f * A, 0.f, 0.f), FVector(18.f + 172.f * A, 0.f, 58.f + 12.f * A)) * WreckTf);
		if (PlateT >= 3.f) { Eco->SetLevel(TEXT("wreck_plate"), 1); Eco->ShowMessage(FText::FromString(TEXT("Plech povolil. Dveře do kajuty jsou volné.")), 4.f); }
	}
	if (DataMod && DataMod->IsVisible() && FVector::Dist(P, DataMod->GetComponentLocation()) < 180.f)
	{
		Prompt = TEXT("[E] vzít datový modul ZAMETAČ 211");
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			DataMod->SetVisibility(false); Eco->SetLevel(TEXT("zam211"), 1);
			LunarAudio::Play2D(this, TEXT("SFX_Unlock"));
			Eco->ShowMessage(FText::FromString(TEXT("Datový modul ZAMETAČ 211. Přečte ho terminál v hale (složka ???).")), 6.f);
		}
	}
	const FVector O2At = WreckTf.TransformPosition(FVector(-350.f, 120.f, 60.f));
	if (FVector::Dist(P, O2At) < 200.f)
	{
		const float Day = static_cast<float>(DN->GetDay());
		Prompt = O2Day == Day ? FString(TEXT("Kyslíková stanice syčí naprázdno. Zítra.")) : FString(TEXT("[E] napustit kyslík (stanice jede napůl)"));
		if (O2Day != Day && PC->WasInputKeyJustPressed(EKeys::E)) { O2Day = Day; Me->O2 = FMath::Min(100.f, Me->O2 + 50.f); LunarAudio::Play2D(this, TEXT("SFX_Hatch"), 0.6f, 1.4f); }
	}
	// POHŘEB: plná urna, úsvit, střed Kráteru ticha
	if (UrnCount() >= 4 && ALunarAmbience::InSilence(GetWorld(), P) && FVector::Dist(P, ALunarAmbience::CraterCenter(GetWorld())) < 1500.f)
	{
		Prompt = DawnT > 0.f ? FString(TEXT("[E] rozptýlit prach posádky")) : FString(TEXT("Počkej na úsvit."));
		if (DawnT > 0.f && PC->WasInputKeyJustPressed(EKeys::E)) { EndState = 1; EndT = 0.f; }
	}
}

void ALunarDig::TickBurial(float Dt, APawn* Me)
{
	EndT += Dt;
	if (EndState == 1)
	{
		const FVector Up = Planet() ? (Me->GetActorLocation() - Planet()->Center()).GetSafeNormal() : FVector::UpVector;
		if (!Urn)
		{
			Urn = NewObject<UStaticMeshComponent>(this); Urn->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Urn.SM_Urn")));
			Urn->SetupAttachment(RootComponent); Urn->SetCollisionEnabled(ECollisionEnabled::NoCollision); Urn->RegisterComponent();
			LunarAudio::Play2D(this, TEXT("SFX_Bell"), 0.6f, 0.8f);
			for (int32 K = 0; K < 48; ++K)
			{
				UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
				M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); M->SetupAttachment(RootComponent);
				M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetWorldScale3D(FVector(0.03f)); M->SetVisibility(false); M->RegisterComponent();
				LunarVisual::Tint(M, FLinearColor(0.86f, 0.9f, 1.f), 4.f); Motes.Add(M);
			}
		}
		const FVector Front = Me->GetActorLocation() + Me->GetActorForwardVector() * 90.f + Up * 30.f;
		Urn->SetWorldLocationAndRotation(Front, FRotationMatrix::MakeFromZ(FMath::Lerp(Up, Me->GetActorForwardVector(), FMath::Clamp(EndT / 3.f, 0.f, 0.8f))).Rotator());
		for (int32 K = 0; K < Motes.Num(); ++K)   // popel stoupá a odplouvá (na Měsíci bez větru: pomalu, rovně)
		{
			const float T = EndT - 2.f - K * 0.08f;
			Motes[K]->SetVisibility(T > 0.f);
			if (T > 0.f) { const FVector Side = FVector::CrossProduct(Up, FVector(FMath::Sin(K * 1.7f), FMath::Cos(K * 2.3f), 0.3f)).GetSafeNormal(); Motes[K]->SetWorldLocation(Front + Up * (40.f + T * 60.f) + Side * T * (20.f + K % 7 * 6.f)); }
		}
		if (EndT > 9.f) { EndState = 2; EndT = 0.f; ALunarHUD::Achieve(8); }
	}
}

bool ALunarDig::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C) { return false; }
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	if (EndState == 2)
	{
		H->DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(EndT / 2.f, 0.f, 1.f)), 0, 0, SX, SY);
		if (EndT > 2.5f)
		{
			const ADayNightDirector* DN = DgDirector(GetWorld());
			const ALunarBellwether::FDossier D{ TEXT("ZÁZNAM Č. 06  /  KRÁTER TICHA"), TEXT("STAV: ODPOČÍVAJÍ"), TEXT("POHŘEB"), TEXT("Petr, Mirek, Lenka, Tomáš."),
				TEXT("Prach se usadil tam, kde je ticho. Už nikdo nepíše."), TEXT("Zítra ráno začneš zametat znovu. Ale už ne kvůli nim."), FString::Printf(TEXT("DEN %d    URNA: 4 / 4"), DN ? DN->GetDay() : 0) };
			if (ALunarBellwether::DrawDossier(H, SX, SY, EndT - 2.5f, D) && !bTestNoEnd)
			{
				EndState = 3;
				UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
			}
		}
		return true;
	}
	UFont* F = ALunarHUD::TermFont();
	const FLinearColor Amber(1.f, 0.62f, 0.16f), Dim(0.55f, 0.34f, 0.1f);
	if (bMagnet) // detektor: malý CRT panel vpravo dole nad nástroji
	{
		const float W = 210.f * S, X = SX - W - 24.f * S, Y = SY - 250.f * S;
		H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.82f), X, Y, W, 64.f * S);
		H->DrawText(TEXT("DETEKTOR"), Amber, X + 8.f * S, Y + 4.f * S, F, 0.5f * S);
		H->DrawText(FString::Printf(TEXT("%3.0f %%"), Signal * 100.f), Signal > 0.85f ? FLinearColor(1.f, 0.9f, 0.5f) : Amber, X + W - 62.f * S, Y + 4.f * S, F, 0.5f * S);
		for (int32 K = 0; K < 20; ++K) // segmenty
		{
			const bool bOn = Signal * 20.f > K + 0.01f * FMath::FRand() * (bPhantom ? 30.f : 0.f);
			H->DrawRect(bOn ? (K >= 16 ? FLinearColor(1.f, 0.3f, 0.1f) : Amber) : Dim * 0.4f, X + 8.f * S + K * 9.7f * S, Y + 32.f * S, 7.f * S, 22.f * S);
		}
		if (Signal > 0.88f) { H->DrawText(TEXT("LMB vytáhnout"), FLinearColor(1.f, 0.9f, 0.5f), X + 8.f * S, Y - 24.f * S, F, 0.48f * S); }
	}
	if (const int32 N = UrnCount(); N > 0 && N < 4 && bMagnet == false && AshMsgT > 0.f) { H->DrawText(FString::Printf(TEXT("URNA %d / 4"), N), Amber, SX - 160.f * S, SY - 210.f * S, F, 0.55f * S); }
	if (!Prompt.IsEmpty())
	{
		float TW = 0.f, TH = 0.f; C->StrLen(F, Prompt, TW, TH); TW *= 0.6f * S;
		H->DrawRect(FLinearColor(0.02f, 0.015f, 0.01f, 0.8f), SX * 0.5f - TW * 0.5f - 12.f * S, SY * 0.62f - 6.f * S, TW + 24.f * S, 34.f * S);
		H->DrawText(Prompt, Amber, SX * 0.5f - TW * 0.5f, SY * 0.62f, F, 0.6f * S);
	}
	return false;
}

void ALunarDig::TestTeleport(int32 What)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Me = PC ? PC->GetPawn() : nullptr;
	ALunarPlanet* Pl = Planet();
	if (!Me || !Pl || !bInit) { return; }
	const FVector At = What == 0 ? WreckTf.TransformPosition(FVector(900.f, 0.f, 0.f)) : What == 1 ? AshPos[0] : Finds.Num() ? Finds[0].Pos : WreckPos;
	const FVector Up = (At - Pl->Center()).GetSafeNormal();
	Me->SetActorLocation(Pl->SurfacePoint(Up) + Up * 200.f + (What == 0 ? FVector::ZeroVector : FVector::CrossProduct(Up, FVector::ForwardVector).GetSafeNormal() * 250.f));
	DgLook(PC, Me, At - Me->GetActorLocation());
}

void ALunarDig::TestAt(const FVector& Local, const FVector& LookLocal, bool bClear)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me || !bInit) { return; }
	if (bClear)
	{
		if (Drift) { Drift->DestroyComponent(); Drift = nullptr; DriftKg = 0.0; }
		if (Plate && PlateT < 0.f) { PlateT = 0.f; Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	}
	const FVector At = WreckTf.TransformPosition(Local), Look = WreckTf.TransformPosition(LookLocal);
	Me->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	DgLook(PC, Me, Look - (At + WreckTf.GetRotation().GetUpVector() * 60.f));
}

// lunar.wrecktest: vrak zvenku, uvnitř, magnet s detektorem, vysáté pruhy, konec POHŘEB (screenshoty Saved/Screenshots/dig_*.png)
static FAutoConsoleCommandWithWorld GDigTest(TEXT("lunar.wrecktest"), TEXT("Dig / wreck / magnet test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarDig* D = ALunarDig::Get(W);
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/dig_%02d_%s.png"), N, Nm), true, false); };
			if (!D || !Eco || !Me) { return; }
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.day")); }
			if (N == 2) { D->TestAt(FVector(1300.f, 300.f, 200.f), FVector(0.f, 0.f, 150.f), false); }
			if (N == 2) { W->GetTimerManager().SetTimerForNextTick([W]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/dig_02_wreck_out.png"), true, false); }); }
			if (N == 3) { D->TestAt(FVector(1500.f, 900.f, 1100.f), FVector(0.f, 0.f, 100.f), false); }   // shora
			if (N == 4) { Shot(TEXT("wreck_top")); UE_LOG(LogTemp, Display, TEXT("Lunar: digtest me %s wreck %s dist %.0f"), *Me->GetActorLocation().ToString(), *D->WreckAt().ToString(), FVector::Dist(Me->GetActorLocation(), D->WreckAt())); }
			if (N == 5) { D->TestAt(FVector(-1100.f, -900.f, 300.f), FVector(200.f, 0.f, 100.f), false); }
			if (N == 7) { Shot(TEXT("wreck_side")); }
			if (N == 8) { D->TestAt(FVector(330.f, 40.f, 150.f), FVector(-300.f, -80.f, 140.f), true); Me->bFlash = true; }
			if (N == 11) { Shot(TEXT("wreck_in")); }
			if (N == 12) { Eco->ToolOwned[LunarTools::Magnet] = true; Eco->AssignSlot(0, LunarTools::Magnet); Eco->SelectSlot(0); D->TestTeleport(2); }
			if (N == 14) { Shot(TEXT("magnet")); UE_LOG(LogTemp, Display, TEXT("Lunar: digtest magnet signal %.2f battery %.0f"), D->Signal, Me->Battery); }
			if (N == 15) // pruhy: pár tahů střídavě tam a zpět vedle Petrova prachu, pohled dolů
			{
				ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
				if (Pl)
				{
					const FVector C = D->AshAt(0), Up = (C - Pl->Center()).GetSafeNormal();
					Pl->TestRefill(C, 1200.0);
					const FVector T1 = FVector::CrossProduct(Up, FVector::ForwardVector).GetSafeNormal(), T2 = FVector::CrossProduct(Up, T1);
					double Got = 0.0, Carry = 0.0;
					for (int32 K = 0; K < 6; ++K)
					{
						const FVector A = C + T1 * (300.f + K * 60.f) - T2 * 300.f, B = C + T1 * (300.f + K * 60.f) + T2 * 300.f;
						const FVector From = K % 2 ? B : A, To = K % 2 ? A : B;
						for (int32 S = 0; S < 20; ++S) { Pl->VacuumStroke(FMath::Lerp(From, To, S / 20.0), FMath::Lerp(From, To, (S + 1) / 20.0), T1, 60.0, 10.0, 100.0, Got, Carry); }
					}
					Me->SetActorLocation(C + T1 * 450.f - T2 * 450.f + Up * 250.f, false, nullptr, ETeleportType::TeleportPhysics);
					DgLook(PC, Me, C + T1 * 450.f - (C + T1 * 450.f - T2 * 450.f + Up * 400.f));
					UE_LOG(LogTemp, Display, TEXT("Lunar: digtest stripes kind at ash %d"), Pl->KindAt(D->AshAt(0)));
				}
			}
			if (N == 17) { Shot(TEXT("stripes")); }
			if (N == 18) { GEngine->Exec(W, TEXT("lunar.dig urn")); GEngine->Exec(W, TEXT("lunar.dig end")); }
			if (N == 22) { Shot(TEXT("burial")); }
			if (N == 33) { Shot(TEXT("dossier")); }
			if (N == 34) { UE_LOG(LogTemp, Display, TEXT("Lunar: digtest done urn %d end %d"), D->UrnCount(), D->EndState); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));

// lunar.dig wreck|ash|find|urn - teleport k vraku / k Petrovu prachu / k nálezu; urn = plná urna (test konce POHŘEB)
static FAutoConsoleCommandWithWorldAndArgs GDigCmd(TEXT("lunar.dig"), TEXT("lunar.dig wreck|ash|find|urn|end"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarDig* D = ALunarDig::Get(W);
		ULunarEconomySubsystem* Eco = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
		if (!D || !Eco || !A.Num()) { return; }
		if (A[0] == TEXT("wreck")) { D->TestTeleport(0); }
		else if (A[0] == TEXT("ash")) { D->TestTeleport(1); }
		else if (A[0] == TEXT("find")) { D->TestTeleport(2); }
		else if (A[0] == TEXT("urn")) { Eco->SetLevel(TEXT("ash"), 15); }
		else if (A[0] == TEXT("end")) { D->bTestNoEnd = true; D->EndState = 1; D->EndT = 0.f; }
	}));
