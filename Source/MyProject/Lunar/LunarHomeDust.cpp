#include "Lunar/LunarHomeDust.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace
{
	// místa v hale (cm od středu základny): nejvíc u předního vchodu (+Y), pak cestička k přijímači a do stran
	const FVector2D HdSpots[ALunarHomeDust::N] = { { 0, 470 }, { -160, 430 }, { 170, 420 }, { -60, 330 }, { 100, 300 }, { 0, 190 }, { -270, 250 }, { 280, 230 },
		{ -130, 100 }, { 160, 80 }, { -380, 40 }, { 400, 20 }, { 30, -160 }, { -220, -260 } };
	const float HdWeight[ALunarHomeDust::N] = { 1.f, 0.8f, 0.8f, 0.6f, 0.6f, 0.45f, 0.35f, 0.35f, 0.3f, 0.3f, 0.2f, 0.2f, 0.15f, 0.1f };
}

ALunarHomeDust::ALunarHomeDust()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 I = 0; I < N; ++I) { Shown[I] = -1; }
}

ALunarHomeDust* ALunarHomeDust::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarHomeDust>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarHomeDust>(const_cast<UWorld*>(W)) : nullptr;
}

float ALunarHomeDust::Clog(const UWorld* W)
{
	const ALunarHomeDust* D = Get(W);
	if (!D) { return 0.f; }
	float S = 0.f; for (int32 I = 0; I < N; ++I) { S += D->Amt[I]; }
	return FMath::Clamp(S / (N * 0.6f), 0.f, 1.f);
}

void ALunarHomeDust::Build()
{
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Pl || Pl->GetCells() <= 0) { return; }
	bBuilt = true;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Mound = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Wreck_Drift.SM_Wreck_Drift"));
	FRandomStream R(7);
	for (int32 I = 0; I < N; ++I)
	{
		Spot[I] = Pl->PoleTop() + FVector(HdSpots[I].X, HdSpots[I].Y, 1.0);
		auto Mk = [&](UStaticMesh* M, float Yaw) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(M ? M : Cube); C->SetupAttachment(RootComponent);
			C->SetWorldLocationAndRotation(Spot[I], FRotator(0.f, Yaw, 0.f));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetVisibility(false); C->RegisterComponent();
			return C;
		};
		UStaticMeshComponent* F = Mk(Cube, R.FRandRange(0.f, 360.f)); LunarVisual::Tint(F, FLinearColor(0.42f, 0.4f, 0.37f)); Flat.Add(F);
		Mini.Add(Mk(Mound, R.FRandRange(0.f, 360.f)));
		Heap.Add(Mk(Mound, R.FRandRange(0.f, 360.f)));
	}
}

// poprašek (plochý šedý flek), malé hromádky, hromada - podle množství
void ALunarHomeDust::Refresh(int32 I)
{
	const float A = Amt[I];
	const int32 Stage = A < 0.04f ? 0 : A < 0.35f ? 1 : A < 0.7f ? 2 : 3;
	Flat[I]->SetVisibility(Stage >= 1);
	if (Stage >= 1) { const float R = 0.4f + 0.9f * FMath::Min(A, 0.6f); Flat[I]->SetWorldScale3D(FVector(R, R * 0.8f, 0.004f)); }
	Mini[I]->SetVisibility(Stage >= 2);
	if (Stage >= 2) { const float K = 0.05f + 0.08f * (A - 0.35f) / 0.35f; Mini[I]->SetWorldScale3D(FVector(K, K, K * 0.7f)); }
	Heap[I]->SetVisibility(Stage >= 3);
	if (Stage >= 3) { const float K = 0.14f + 0.12f * (A - 0.7f) / 0.3f; Heap[I]->SetWorldScale3D(FVector(K, K * 1.2f, K * 0.8f)); }
	Shown[I] = Stage;
}

void ALunarHomeDust::Fill(float A)
{
	for (int32 I = 0; I < N; ++I) { Amt[I] = FMath::Clamp(A * HdWeight[I] * 1.2f, 0.f, 1.f); Refresh(I); }
}

double ALunarHomeDust::Suck(const FVector& ViewLoc, const FVector& ViewDir, double Reach, double MaxKg, float Dt, FVector& Hit)
{
	if (!bBuilt || MaxKg <= 0.0 || ViewDir.Z > -0.05) { return 0.0; }
	const double T = (Spot[0].Z - ViewLoc.Z) / ViewDir.Z;   // průsečík pohledu s podlahou haly
	if (T <= 0.0 || T > Reach) { return 0.0; }
	const FVector P = ViewLoc + ViewDir * T;
	double Kg = 0.0;
	for (int32 I = 0; I < N; ++I)
	{
		if (Amt[I] <= 0.f || FVector::Dist2D(P, Spot[I]) > 75.f) { continue; }
		const float D = FMath::Min(Amt[I], 0.5f * Dt);
		Amt[I] -= D; Kg += D * 0.6;
		if (Amt[I] < 0.01f) { Amt[I] = 0.f; }
		Refresh(I);
	}
	if (Kg > 0.0) { Hit = P; }
	return FMath::Min(Kg, MaxKg);
}

void ALunarHomeDust::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBuilt) { Build(); return; }
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Eco || !Pl || !Me) { return; }
	if (!bLoaded)
	{
		bLoaded = true;
		for (int32 I = 0; I < N; ++I) { Amt[I] = Eco->GetLevel(FName(*FString::Printf(TEXT("hd_%d"), I))) / 100.f; Refresh(I); }
		bWasIn = Pl->IsInBase(Me->GetActorLocation());
	}
	if (Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; }
	const bool bIn = Pl->IsInBase(Me->GetActorLocation());
	if (bIn && !bWasIn && !Eco->bDriving) // návrat zvenku: boty a skafandr přinesou trochu prachu (víc, když neseš plnou nádrž)
	{
		const float Add = 0.06f + 0.06f * FMath::Clamp(static_cast<float>(Eco->GetInventory() / FMath::Max(1.0, Eco->GetInventoryCapacity())), 0.f, 1.f);
		for (int32 I = 0; I < N; ++I) { Amt[I] = FMath::Min(1.f, Amt[I] + Add * HdWeight[I] * FMath::FRandRange(0.5f, 1.3f)); Refresh(I); }
	}
	bWasIn = bIn;
	if (ALunarStation::BaseDoorOpen(GetWorld())) { for (int32 I = 0; I < 3; ++I) { Amt[I] = FMath::Min(1.f, Amt[I] + 0.004f * Dt); } }   // otevřeným vchodem fouká prach
	for (int32 I = 0; I < N; ++I)
	{
		const int32 Stage = Amt[I] < 0.04f ? 0 : Amt[I] < 0.35f ? 1 : Amt[I] < 0.7f ? 2 : 3;
		if (Stage != Shown[I]) { Refresh(I); }
	}
	const float Cl = Clog(GetWorld());
	if (Cl > 0.45f && !bWarned) { bWarned = true; Eco->ShowMessage(FText::FromString(TEXT("Prach v hale ucpává filtry: základna bere víc proudu a rafinérie zpomalila. Vysaj ho (zamiř na podlahu).")), 6.f); }
	if (Cl < 0.2f) { bWarned = false; }
	SaveT -= Dt;
	if (SaveT <= 0.f) { SaveT = 3.f; for (int32 I = 0; I < N; ++I) { Eco->SetLevel(FName(*FString::Printf(TEXT("hd_%d"), I)), FMath::RoundToInt(Amt[I] * 100.f)); } }
}
