#include "Lunar/LunarContract.h"
#include "Lunar/LunarSupply.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	ALunarPlanet* CtPlanet(const UWorld* W) { return W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr; }
	ADayNightDirector* CtDN(const UWorld* W) { return W && TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) ? *TActorIterator<ADayNightDirector>(const_cast<UWorld*>(W)) : nullptr; }
	const FLinearColor CtCyan(0.1f, 0.95f, 1.f);
	const TCHAR* const CtNames[3] = { TEXT("ÚKLID ZÓN"), TEXT("ŽELEZO"), TEXT("DALEKÁ ZÓNA") };
}

ALunarContract::ALunarContract()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Edge = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Edge"));
	Edge->SetupAttachment(RootComponent);
	Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision); Edge->SetCastShadow(false); Edge->SetUsingAbsoluteLocation(true); Edge->SetUsingAbsoluteRotation(true);
}

ALunarContract* ALunarContract::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarContract>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarContract>(const_cast<UWorld*>(W)) : nullptr;
}

int32 ALunarContract::Done() const
{
	if (Type == 1)
	{
		const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		return Eco ? FMath::FloorToInt(Eco->PouredIronDay) : 0;
	}
	const ALunarPlanet* Pl = CtPlanet(GetWorld());
	int32 N = 0;
	for (const int32 Z : Zones) { N += Pl && Pl->IsSectorDone(Z) ? 1 : 0; }
	return N;
}

int32 ALunarContract::Reward() const
{
	return FMath::RoundToInt((250.f + 100.f * FMath::Max(CDay, 1)) * (Type == 2 ? 1.6f : 1.f));
}

FString ALunarContract::Title() const
{
	return Type < 0 ? FString() : FString::Printf(TEXT("ZAKÁZKA DNE %d: %s"), CDay, CtNames[FMath::Clamp(Type, 0, 2)]);
}

FString ALunarContract::Progress() const
{
	if (Type == 1) { return FString::Printf(TEXT("železo do přijímače %d / %d kg"), FMath::Min(Done(), Goal), Goal); }
	if (Type == 2) { return FString::Printf(TEXT("zóna %d daleko od základny: %s"), Zones.Num() ? Zones[0] + 1 : 0, Done() >= Goal ? TEXT("hotovo") : TEXT("čeká")); }
	return FString::Printf(TEXT("uklizené zóny %d / %d"), FMath::Min(Done(), Goal), Goal);
}

TArray<FString> ALunarContract::Lines() const
{
	TArray<FString> L;
	if (Type < 0) { L.Add(TEXT("Dnes žádná zakázka. Další přijde ráno.")); return L; }
	L.Add(Title());
	if (Type == 0) { FString Z; for (const int32 S : Zones) { Z += FString::Printf(TEXT("%d "), S + 1); } L.Add(TEXT("Uklidit celé zóny: ") + Z + TEXT(" (svítí tyrkysově, světelné sloupy).")); }
	if (Type == 1) { L.Add(FString::Printf(TEXT("Dodat %d kg železného prachu. Železo bere jen MAGNET, sypat do přijímače."), Goal)); }
	if (Type == 2) { L.Add(TEXT("Uklidit zónu daleko od základny. Vezmi kyslík a baterku, sloup ukazuje cestu.")); }
	L.Add(TEXT("Stav: ") + Progress());
	L.Add(FString::Printf(TEXT("Odměna: %d kr a dodávka kyslíku 3 kg.  Termín: soumrak."), Reward()));
	if (State == 1) { L.Add(TEXT("SPLNĚNO. Firma děkuje.")); }
	if (State == 2) { L.Add(TEXT("! NESPLNĚNO. Firma snížila dodávku kyslíku.")); }
	return L;
}

void ALunarContract::Save()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	Eco->SetLevel(TEXT("ct_day"), CDay); Eco->SetLevel(TEXT("ct_type"), Type + 1); Eco->SetLevel(TEXT("ct_goal"), Goal); Eco->SetLevel(TEXT("ct_state"), State);
	for (int32 K = 0; K < 3; ++K) { Eco->SetLevel(FName(*FString::Printf(TEXT("ct_z%d"), K)), Zones.IsValidIndex(K) ? Zones[K] + 1 : 0); }
}

void ALunarContract::NewContract(int32 Day, int32 ForceType)
{
	ALunarPlanet* Pl = CtPlanet(GetWorld());
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Pl || !Eco) { return; }
	CDay = Day; State = 0; Zones.Reset(); Eco->PouredIronDay = 0.0;
	FRandomStream R(Day * 7919 + 13);
	Type = ForceType >= 0 ? ForceType : Day <= 1 ? 0 : R.RandRange(0, 2);
	// kandidátní zóny: nehotové, v pásu vzdálenosti podle typu
	TArray<int32> Cand;
	const double A0 = Type == 2 ? 1.6 : 0.45, A1 = Type == 2 ? 2.6 : 1.25;
	for (int32 S = 0; S < ALunarPlanet::NumSectors; ++S)
	{
		if (Pl->IsSectorDone(S)) { continue; }
		const double A = FMath::Acos(FMath::Clamp(Pl->SectorDir(S).Z, -1.0, 1.0));
		if (A >= A0 && A <= A1) { Cand.Add(S); }
	}
	if (Type != 1 && Cand.Num() == 0) { Type = 1; }
	if (Type == 1) { Goal = FMath::Min(3 + Day, 15); }
	else
	{
		const int32 First = Cand[R.RandRange(0, Cand.Num() - 1)];
		Zones.Add(First);
		const int32 Want = Type == 2 ? 1 : Day <= 2 ? 1 : Day <= 5 ? 2 : 3;
		while (Zones.Num() < Want) // nejbližší nehotové sousedky
		{
			int32 Best = -1; double BestDot = -2.0;
			for (const int32 S : Cand) { if (!Zones.Contains(S)) { const double D = FVector::DotProduct(Pl->SectorDir(S), Pl->SectorDir(First)); if (D > BestDot) { BestDot = D; Best = S; } } }
			if (Best < 0) { break; }
			Zones.Add(Best);
		}
		Goal = Zones.Num();
	}
	Save();
	BuildMarkers();
	Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s  -  %s. Odměna %d kr. Podrobnosti v terminálu."), *Title(), *Progress(), Reward())), 7.f);
	LunarAudio::Play2D(this, TEXT("SFX_News_Sting"), 0.6f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: contract day %d type %d goal %d zones %d"), CDay, Type, Goal, Zones.Num());
}

void ALunarContract::ClearMarkers()
{
	Edge->ClearInstances(); EdgeOwner.Reset();
	for (UStaticMeshComponent* B : Beams) { if (B) { B->DestroyComponent(); } }
	for (UPointLightComponent* L : BeamLights) { if (L) { L->DestroyComponent(); } }
	Beams.Reset(); BeamLights.Reset();
}

void ALunarContract::BuildMarkers()
{
	ClearMarkers();
	ALunarPlanet* Pl = CtPlanet(GetWorld());
	if (!Pl || State != 0) { return; }
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!EdgeMat && LunarVisual::Solid())
	{
		EdgeMat = UMaterialInstanceDynamic::Create(LunarVisual::Solid(), this); EdgeMat->SetVectorParameterValue(TEXT("Color"), CtCyan);
		BeamMat = UMaterialInstanceDynamic::Create(LunarVisual::Solid(), this); BeamMat->SetVectorParameterValue(TEXT("Color"), CtCyan); BeamMat->SetScalarParameterValue(TEXT("Glow"), 12.f);
	}
	Edge->SetStaticMesh(Cube); if (EdgeMat) { Edge->SetMaterial(0, EdgeMat); }
	for (int32 K = 0; K < Zones.Num(); ++K)
	{
		if (Pl->IsSectorDone(Zones[K])) { continue; }
		TArray<FVector> Border; Pl->SectorBorder(Zones[K], Border);
		for (int32 I = 0; I < Border.Num(); I += 2)   // tlustý zářivý okraj (každý druhý bod, kostky přes sebe)
		{
			const FVector Up = (Border[I] - Pl->Center()).GetSafeNormal();
			Edge->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Up).ToQuat(), Border[I] + Up * 18.0, FVector(0.5f, 0.5f, 0.08f)), true);
			EdgeOwner.Add(K);
		}
		const FVector D = Pl->SectorDir(Zones[K]), Base = Pl->SurfacePoint(D);
		UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this);   // světelný sloup 40 m
		B->SetStaticMesh(Cyl); B->SetupAttachment(RootComponent);
		B->SetWorldLocationAndRotation(Base + D * 2000.0, FRotationMatrix::MakeFromZ(D).Rotator()); B->SetWorldScale3D(FVector(0.35f, 0.35f, 40.f));
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetCastShadow(false); B->bNeverDistanceCull = true; B->RegisterComponent();
		if (BeamMat) { B->SetMaterial(0, BeamMat); }
		Beams.Add(B);
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent); L->SetWorldLocation(Base + D * 300.0); L->SetLightColor(CtCyan);
		L->SetIntensity(5000.f); L->SetAttenuationRadius(1600.f); L->SetCastShadows(false); L->RegisterComponent();
		BeamLights.Add(L);
	}
}

void ALunarContract::MapPoints(TArray<FVector>& Out) const
{
	const ALunarPlanet* Pl = CtPlanet(GetWorld());
	if (!Pl || State != 0) { return; }
	for (const int32 Z : Zones) { if (!Pl->IsSectorDone(Z)) { Out.Add(Pl->SurfacePoint(Pl->SectorDir(Z)) + Pl->SectorDir(Z) * 300.0); } }
}

void ALunarContract::Finish(bool bOk)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || State != 0) { return; }
	State = bOk ? 1 : 2;
	if (bOk)
	{
		Eco->AddCredits(Reward()); Eco->RecordIncome(Reward());
		Eco->BaseO2 += 3.0;
		Eco->SetLevel(TEXT("rivets"), Eco->GetLevel(TEXT("rivets")) + 20);
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("ZAKÁZKA SPLNĚNA: +%d kr, 3 kg kyslíku do zásob základny a 20 speciálních nýtů."), Reward())), 6.f);
		LunarAudio::Play2D(this, TEXT("SFX_ZoneDone"), 0.9f, 1.2f);
	}
	else
	{
		Eco->BaseO2 = FMath::Max(0.0, Eco->BaseO2 - 2.0);
		Eco->ShowMessage(FText::FromString(TEXT("ZAKÁZKA NESPLNĚNA. Firma strhla 2 kg kyslíku ze zásob základny.")), 6.f);
		LunarAudio::Play2D(this, TEXT("SFX_Siren"), 0.4f, 0.8f);
	}
	Save();
	ClearMarkers();
	if (ALunarSupply* Su = ALunarSupply::Get(GetWorld())) { Su->OnContract(bOk); }   // hodnocení zametače, zásobovací raketa
}

void ALunarContract::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ADayNightDirector* DN = CtDN(GetWorld());
	ALunarPlanet* Pl = CtPlanet(GetWorld());
	if (!Eco || !DN || !Pl || Pl->GetCells() <= 0 || ALunarDayOne::IsActive(GetWorld())) { return; }
	if (!bLoaded) // ze savu
	{
		bLoaded = true; bWasDark = DN->IsDark();
		CDay = Eco->GetLevel(TEXT("ct_day")); Type = Eco->GetLevel(TEXT("ct_type")) - 1; Goal = Eco->GetLevel(TEXT("ct_goal")); State = Eco->GetLevel(TEXT("ct_state"));
		for (int32 K = 0; K < 3; ++K) { const int32 Z = Eco->GetLevel(FName(*FString::Printf(TEXT("ct_z%d"), K))); if (Z > 0) { Zones.Add(Z - 1); } }
		if (Type < 0 || CDay <= 0) { CDay = -1; } else { BuildMarkers(); }
	}
	T += Dt;
	const bool bDark = DN->IsDark();
	if (!bDark && CDay != DN->GetDay()) { NewContract(DN->GetDay()); }   // ráno nová zakázka
	if (bDark && !bWasDark && State == 0 && Type >= 0) { Finish(Done() >= Goal); } // soumrak = termín
	bWasDark = bDark;
	if (State == 0 && Type >= 0)
	{
		Check -= Dt;
		if (Check <= 0.f)
		{
			Check = 1.f;
			if (Done() >= Goal) { Finish(true); }
			else if (Type != 1) { int32 Want = 0; for (const int32 Z : Zones) { Want += Pl->IsSectorDone(Z) ? 0 : 1; } if (Want != Beams.Num()) { BuildMarkers(); } } // hotová zóna zhasne
		}
		if (EdgeMat) { EdgeMat->SetScalarParameterValue(TEXT("Glow"), 5.f + 5.f * (0.5f + 0.5f * FMath::Sin(T * 3.f))); }
		for (UPointLightComponent* L : BeamLights) { if (L) { L->SetIntensity(3500.f + 2500.f * FMath::Sin(T * 3.f)); } }
	}
}

void ALunarContract::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || Type < 0) { return; }
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || Eco->StationMenu != 0 || State != 0) { return; }   // splněno / nesplněno hlásí zpráva a terminál
	const float S = C->SizeY / 720.f, X = C->SizeX * 0.5f - 200.f * S, Y = 182.f * S;
	const FString L = State == 0 ? FString::Printf(TEXT("ZAKÁZKA  %s  -  do soumraku"), *Progress()) : State == 1 ? FString(TEXT("ZAKÁZKA SPLNĚNA")) : FString(TEXT("ZAKÁZKA NESPLNĚNA"));
	const FLinearColor Col = State == 0 ? CtCyan : State == 1 ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(1.f, 0.3f, 0.2f);
	const float Tw = LunarHolo::LeftW, Py = H->TakeLeft(26.f), Tw0 = H->HoloTextW(L.RightChop(9), 0.5f), Sc = Tw0 > Tw - 28.f ? 0.5f * (Tw - 28.f) / Tw0 : 0.5f;   // levý sloupec hledí pod úkolem
	H->HoloPanel(LunarHolo::LeftX, Py, Tw, 26.f, TEXT("ZAKÁZKA"), Col);
	H->HoloText(L.RightChop(9), LunarHolo::LeftX + 14.f, Py + 3.f + (0.5f - Sc) * 20.f, Col, Sc);
	(void)X; (void)Y;
}

// lunar.contract new|done|fail
static FAutoConsoleCommandWithWorldAndArgs GCtCmd(TEXT("lunar.contract"), TEXT("lunar.contract new|done|fail"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarContract* C = ALunarContract::Get(W);
		const ADayNightDirector* DN = CtDN(W);
		if (!C || !A.Num()) { return; }
		if (A[0] == TEXT("new")) { C->NewContract(DN ? DN->GetDay() : 1); }
		else if (A[0] == TEXT("zones")) { C->NewContract(DN ? DN->GetDay() : 1, 0); }
		else if (A[0] == TEXT("done")) { C->Finish(true); }
		else { C->Finish(false); }
	}));
