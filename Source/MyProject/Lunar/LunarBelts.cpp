#include "Lunar/LunarBelts.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

ALunarBelts::ALunarBelts()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALunarBelts::Snap(const FVector& P, FVector& OutPos, FVector& OutUp) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { OutPos = P; OutUp = FVector::UpVector; return; }
	const FVector Rad = (P - Pl->Center()).GetSafeNormal();
	OutPos = Pl->Center() + Rad * Pl->SurfaceRadius(Rad);
	OutUp = Pl->IsOnPlatform(OutPos) ? FVector::UpVector : Rad;
}

ALunarBelts::FSeg ALunarBelts::MakeSeg(const FVector& P, const FVector& D, int32 Curve) const
{
	FSeg S;
	Snap(P, S.Pos, S.Up);
	S.Dir = (D - S.Up * FVector::DotProduct(D, S.Up)).GetSafeNormal();
	if (S.Dir.IsNearlyZero()) { S.Dir = FVector::CrossProduct(S.Up, FVector::RightVector).GetSafeNormal(); }
	S.Curve = Curve;
	return S;
}

ALunarBelts::FSeg ALunarBelts::NextSeg(const FSeg& From, int32 Curve) const
{
	const FVector D = OutDir(From);
	return MakeSeg(Front(From) + D * (BeltLen * 0.5f), D, Curve);
}

// dva kusy se kříží, když se jejich půdorysy překrývají (obdélníky: rovný kus délka x 74 cm, zatáčka/lis/kontejner 90 x 90 cm);
// navazující kusy a odbočka zasunutá bokem se jen dotýkají
bool ALunarBelts::Overlaps(const FSeg& A, const FSeg& B)
{
	const FVector D = B.Pos - A.Pos;
	if (FMath::Abs(FVector::DotProduct(D, A.Up)) >= 80.0) { return false; }
	auto Half = [](const FSeg& S) { return S.Curve == 0 ? FVector2D(S.Len * 0.5f - 5.f, 37.f) : FVector2D(45.f, 45.f); };
	const FVector2D HA = Half(A), HB = Half(B);
	const FVector RA = FVector::CrossProduct(A.Up, A.Dir).GetSafeNormal(), RB = FVector::CrossProduct(B.Up, B.Dir).GetSafeNormal();
	for (const FVector& U : { A.Dir, RA, B.Dir, RB }) // oddělující osa = žádné překrytí
	{
		const double RadA = HA.X * FMath::Abs(FVector::DotProduct(A.Dir, U)) + HA.Y * FMath::Abs(FVector::DotProduct(RA, U));
		const double RadB = HB.X * FMath::Abs(FVector::DotProduct(B.Dir, U)) + HB.Y * FMath::Abs(FVector::DotProduct(RB, U));
		if (FMath::Abs(FVector::DotProduct(D, U)) >= RadA + RadB) { return false; }
	}
	return true;
}

bool ALunarBelts::CanAccept(const FSeg& S, float T) const
{
	if (IsPress(S)) { return S.Items.Num() == 0; } // lis bere jeden tanker po druhém
	for (const FItem& It : S.Items) { if (FMath::Abs(It.P - T) < BeltGap) { return false; } }
	return true;
}

void ALunarBelts::Place(FItem& It, const FSeg& S)
{
	if (!It.M) { return; }
	FVector Pos = S.Pos + S.Dir * ((It.P - 0.5f) * S.Len) + S.Up * 69.f; // střed kanystru 70 cm nad pásem (34 cm)
	FVector Fwd = S.Dir;
	if (IsCurved(S)) // čtvrtkruh: vstup po Dir z hrany, výstup bokem (jako SM_BeltCurve)
	{
		const float A = FMath::DegreesToRadians(-90.f + 90.f * It.P);
		const FVector Right = FVector::CrossProduct(S.Up, S.Dir).GetSafeNormal();
		Pos = S.Pos + (S.Dir * (-0.5f + 0.5f * FMath::Cos(A)) + Right * (S.Curve * (0.5f + 0.5f * FMath::Sin(A)))) * BeltLen + S.Up * 69.f;
		Fwd = S.Dir.RotateAngleAxis(S.Curve * 90.f * It.P, S.Up);
	}
	if (It.bBrick) { Pos -= S.Up * 23.f; } // cihla je nižší než tanker
	if (IsPress(S)) { It.M->SetVisibility(It.bBrick ? It.P > 0.7f : It.P < 0.25f); } // uvnitř lisu zboží není vidět
	It.M->SetWorldLocationAndRotation(Pos, FRotationMatrix::MakeFromXZ(Fwd, S.Up).Rotator());
}

void ALunarBelts::AddItem(FSeg& S, float T, UStaticMeshComponent* M, double Kg)
{
	int32 At = 0;
	while (At < S.Items.Num() && S.Items[At].P > T) { ++At; } // seřazeno od předního
	S.Items.Insert({ T, M, Kg }, At);
	Place(S.Items[At], S);
}

int32 ALunarBelts::Nearest(const FVector& P, float MaxDist, float& OutT) const
{
	int32 Best = -1; float BestD = MaxDist;
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		const FSeg& S = Segs[I];
		if (!S.bAlive) { continue; }
		const float T = IsCurved(S) ? 0.5f : FMath::Clamp(static_cast<float>(FVector::DotProduct(P - Back(S), S.Dir)) / S.Len, 0.f, 1.f);
		const float D = static_cast<float>(FVector::Dist(P, IsCurved(S) ? S.Pos : Back(S) + S.Dir * (T * S.Len)));
		if (D < BestD) { BestD = D; Best = I; OutT = T; }
	}
	return Best;
}

// Propojení nového kusu: konec na začátek (řetěz), nebo bokem do těla rovného pásu (zasune se do hlavního); obojím směrem.
void ALunarBelts::Link(int32 Id)
{
	FSeg& N = Segs[Id];
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		if (I == Id || !Segs[I].bAlive) { continue; }
		FSeg& X = Segs[I];
		const float Dot = static_cast<float>(FVector::DotProduct(OutDir(N), X.Dir)), DotR = static_cast<float>(FVector::DotProduct(OutDir(X), N.Dir));
		if (N.Next < 0 && Dot > 0.3f && FVector::Dist(Front(N), Back(X)) < 40.f) { N.Next = I; N.T = 0.f; }
		if (X.Next < 0 && DotR > 0.3f && FVector::Dist(Front(X), Back(N)) < 40.f) { X.Next = Id; X.T = 0.f; }
		if (N.Next < 0 && X.Curve == 0 && FMath::Abs(Dot) < 0.7f) // nový pás se opírá čelem o bok X
		{
			const float T = static_cast<float>(FVector::DotProduct(Front(N) - Back(X), X.Dir)) / X.Len;
			if (T > 0.1f && T < 0.9f && FVector::Dist(Front(N), Back(X) + X.Dir * (T * X.Len)) < 60.f) { N.Next = I; N.T = T; }
		}
		if (X.Next < 0 && N.Curve == 0 && FMath::Abs(DotR) < 0.7f) // X se opírá čelem o bok nového pásu
		{
			const float T = static_cast<float>(FVector::DotProduct(Front(X) - Back(N), N.Dir)) / N.Len;
			if (T > 0.1f && T < 0.9f && FVector::Dist(Front(X), Back(N) + N.Dir * (T * N.Len)) < 60.f) { X.Next = Id; X.T = T; }
		}
		// kontejner bere a vydává ze všech stran: pás začínající u něj (míří ven) je výstup, pás končící u něj vstup
		auto Cont = [](FSeg& C, int32 CId, FSeg& B, int32 BId)
		{
			if (!IsContainer(C) || IsContainer(B)) { return; }
			if (C.Next < 0 && FVector::Dist(Back(B), C.Pos) < 80.0 && FVector::DotProduct(B.Dir, Back(B) - C.Pos) > 0.0) { C.Next = BId; C.T = 0.f; }
			if (B.Next < 0 && FVector::Dist(Front(B), C.Pos) < 85.0 && FVector::DotProduct(OutDir(B), C.Pos - Front(B)) > 0.0) { B.Next = CId; B.T = 0.f; }
		};
		Cont(N, Id, X, I); Cont(X, I, N, Id);
	}
}

int32 ALunarBelts::AddSeg(const FVector& WorldPos, const FVector& Dir, int32 Curve)
{
	FSeg S = MakeSeg(WorldPos, Dir, Curve);
	if (Curve == 0) { S.Len = BeltLen * FMath::Clamp(static_cast<float>(Dir.Size()), 0.25f, 1.25f); } // délka kusu je zakódovaná ve velikosti Dir (uložení beze změny formátu)
	S.Mesh = NewObject<UStaticMeshComponent>(this);
	const TCHAR* Path = Curve == 0 ? TEXT("/Game/Art/Meshes/SM_Belt.SM_Belt") : Curve == 2 ? TEXT("/Game/Art/Meshes/SM_Press.SM_Press") : Curve == 3 ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : Curve > 0 ? TEXT("/Game/Art/Meshes/SM_BeltCurveR.SM_BeltCurveR") : TEXT("/Game/Art/Meshes/SM_BeltCurveL.SM_BeltCurveL");
	S.Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Path));
	S.Mesh->SetupAttachment(RootComponent);
	S.Mesh->SetCollisionEnabled(Curve >= 2 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); // po pásech se chodí, lis a kontejner jsou pevné; cíl se hledá výpočtem
	S.Mesh->SetCastShadow(false);
	S.Mesh->RegisterComponent();
	const FRotator Rot = FRotationMatrix::MakeFromXZ(S.Dir, S.Up).Rotator();
	S.Mesh->SetWorldLocationAndRotation(S.Pos, Rot);
	if (Curve == 0) { S.Mesh->SetWorldScale3D(FVector(S.Len / BeltLen, 1.f, 1.f)); }
	if (Curve == 3) // kontejner: železný sokl (S.Mesh), oranžový lem, skleněná nádrž s prachem, žebra, víko, výsypka vpředu k pásu
	{
		const FLinearColor Steel(0.32f, 0.34f, 0.38f), Orange(1.f, 0.38f, 0.04f);
		S.Mesh->SetWorldLocation(S.Pos + S.Up * 37.0); S.Mesh->SetWorldScale3D(FVector(1.f, 1.f, 0.74f));
		LunarVisual::Tint(S.Mesh, Steel);
		auto Add = [&](const TCHAR* Shape, const FVector& Off, const FVector& Scale, const FLinearColor& Col, float Glow, bool bBlock)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
			C->SetupAttachment(RootComponent);
			C->SetCollisionEnabled(bBlock ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->RegisterComponent();
			C->SetWorldLocationAndRotation(S.Pos + FRotationMatrix(Rot).TransformVector(Off), Rot);
			C->SetWorldScale3D(Scale);
			LunarVisual::Tint(C, Col, Glow);
			S.Extra.Add(C);
			return C;
		};
		Add(TEXT("Cylinder"), FVector(0, 0, 76), FVector(1.04f, 1.04f, 0.05f), Orange, 0.2f, false);
		UStaticMeshComponent* Glass = Add(TEXT("Cylinder"), FVector(0, 0, 163), FVector(0.94f, 0.94f, 1.7f), FLinearColor(0.6f, 0.85f, 1.f), 0.f, true);
		if (UMaterialInterface* GM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarGlass.M_LunarGlass"))) // průhledné sklo (z make_moon_material.py)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GM, Glass);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.8f, 1.f)); M->SetScalarParameterValue(TEXT("Opacity"), 0.22f);
			Glass->SetMaterial(0, M);
		}
		for (int32 K = 0; K < 4; ++K) { const float A = FMath::DegreesToRadians(45.f + 90.f * K); Add(TEXT("Cube"), FVector(47.f * FMath::Cos(A), 47.f * FMath::Sin(A), 163), FVector(0.05f, 0.05f, 1.72f), Steel, 0.f, false); }
		Add(TEXT("Cylinder"), FVector(0, 0, 251), FVector(1.0f, 1.0f, 0.08f), Steel, 0.f, false);
		Add(TEXT("Cylinder"), FVector(0, 0, 258), FVector(0.32f, 0.32f, 0.08f), Orange, 0.f, false);
		Add(TEXT("Sphere"), FVector(0, 0, 266), FVector(0.1f, 0.1f, 0.1f), FLinearColor(0.2f, 1.f, 0.35f), 4.f, false); // zelené světýlko
		Add(TEXT("Cube"), FVector(52, 0, 30), FVector(0.24f, 0.5f, 0.38f), Orange, 0.f, false);                     // výsypka k pásu
		Add(TEXT("Cube"), FVector(64, 0, 26), FVector(0.02f, 0.4f, 0.24f), FLinearColor(0.05f, 0.05f, 0.06f), 0.f, false);
		S.Fill = Add(TEXT("Cylinder"), FVector(0, 0, 80), FVector(0.84f, 0.84f, 0.01f), LunarVisual::Dust, 0.f, false);
		S.Extra.Remove(S.Fill);
		S.Fill->SetVisibility(false);
	}
	if (Curve == 2) // lis: viditelný vstup (vzadu, zelený) a výstup (vpředu, oranžový): černé ústí s pruhem nad ním
	{
		auto Mouth = [&](float X, const FLinearColor& Bar)
		{
			for (int32 K = 0; K < 2; ++K)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->RegisterComponent();
				C->SetWorldLocationAndRotation(S.Pos + FRotationMatrix(Rot).TransformVector(K == 0 ? FVector(X, 0, 45) : FVector(X, 0, 92)), Rot);
				C->SetWorldScale3D(K == 0 ? FVector(0.03f, 0.62f, 0.5f) : FVector(0.05f, 0.8f, 0.07f));
				if (K == 0) { LunarVisual::Tint(C, FLinearColor(0.02f, 0.02f, 0.03f), 0.f); } else { LunarVisual::Tint(C, Bar, 3.f); }
				S.Extra.Add(C);
			}
		};
		Mouth(-51.f, FLinearColor(0.2f, 1.f, 0.35f));
		Mouth(51.f, FLinearColor(1.f, 0.45f, 0.05f));
	}
	Segs.Add(S);
	Link(Segs.Num() - 1);
	return Segs.Num() - 1;
}

void ALunarBelts::Remove(int32 Id)
{
	FSeg& S = Segs[Id];
	for (FItem& It : S.Items) { if (It.M) { It.M->DestroyComponent(); } }
	S.Items.Reset();
	if (S.Mesh) { S.Mesh->DestroyComponent(); S.Mesh = nullptr; }
	for (UStaticMeshComponent* C : S.Extra) { if (C) { C->DestroyComponent(); } }
	S.Extra.Reset();
	if (S.Fill) { S.Fill->DestroyComponent(); S.Fill = nullptr; }
	S.bAlive = false;
	for (FSeg& X : Segs) { if (X.Next == Id) { X.Next = -1; } }
}

void ALunarBelts::Export(TArray<FVector>& OutPos, TArray<FVector>& OutDirs, TArray<int32>& OutCurve, TArray<float>& OutStore) const
{
	for (const FSeg& S : Segs) { if (S.bAlive) { OutPos.Add(S.Pos); OutDirs.Add(S.Curve == 0 ? S.Dir * (S.Len / BeltLen) : S.Dir); OutCurve.Add(S.Curve); OutStore.Add(static_cast<float>(S.Store)); } }
}

void ALunarBelts::Import(const TArray<FVector>& InPos, const TArray<FVector>& InDir, const TArray<int32>& InCurve, const TArray<float>& InStore)
{
	for (int32 I = 0; I < InPos.Num() && InDir.IsValidIndex(I) && InCurve.IsValidIndex(I); ++I)
	{
		const int32 Id = AddSeg(InPos[I], InDir[I], InCurve[I]);
		if (InStore.IsValidIndex(I)) { Segs[Id].Store = InStore[I]; }
	}
}

int32 ALunarBelts::ContainerOf(const UPrimitiveComponent* C) const
{
	for (int32 I = 0; C && I < Segs.Num(); ++I)
	{
		const FSeg& S = Segs[I];
		if (S.bAlive && IsContainer(S) && (S.Mesh == C || S.Extra.Contains(C))) { return I; }
	}
	return -1;
}

int32 ALunarBelts::ContainerNear(const FVector& P, float MaxDist) const
{
	int32 Best = -1; double BestD = MaxDist;
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		if (!Segs[I].bAlive || !IsContainer(Segs[I])) { continue; }
		const double D = FVector::Dist(Segs[I].Pos, P);
		if (D < BestD) { BestD = D; Best = I; }
	}
	return Best;
}

double ALunarBelts::ContainerAdd(int32 Id, double Kg)
{
	const double Ok = FMath::Clamp(Kg, 0.0, ContainerFree(Id));
	if (Ok > 0.0) { Segs[Id].Store += Ok; Segs[Id].Idle = 0.f; }
	return Ok;
}

void ALunarBelts::ContainerLabels(TArray<TPair<FVector, FString>>& Out) const
{
	for (const FSeg& S : Segs)
	{
		if (S.bAlive && IsPress(S)) { Out.Add({ Back(S) + S.Up * 130.0, TEXT("LIS: VSTUP") }); Out.Add({ Front(S) + S.Up * 130.0, TEXT("LIS: VÝSTUP") }); }
		if (S.bAlive && IsContainer(S)) { Out.Add({ S.Pos + S.Up * 290.0, FString::Printf(TEXT("KONTEJNER  %.0f / %.0f kg%s"), S.Store, ContainerCap, S.Next < 0 ? TEXT("  (bez pásu)") : TEXT("")) }); }
	}
}

UStaticMeshComponent* ALunarBelts::NewTanker()
{
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	M->SetupAttachment(RootComponent);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->SetWorldScale3D(FVector(0.5f, 0.5f, 0.7f)); // tanker 50 x 70 cm
	M->RegisterComponent();
	LunarVisual::Tint(M, FLinearColor(1.f, 0.38f, 0.04f));
	return M;
}

// kontejner: výška prachu ve skle; když z něj vede pás, pošle tanker (1 kg) každých 0,35 s, zbytek pod 1 kg až po 4 s bez přísunu
void ALunarBelts::ContainerTick(int32 Id, float Dt)
{
	FSeg& S = Segs[Id];
	S.Work -= Dt; S.Idle += Dt;
	if (S.Fill)
	{
		const float H = static_cast<float>(FMath::Clamp(S.Store / ContainerCap, 0.0, 1.0)) * 168.f;
		S.Fill->SetVisibility(H > 0.5f);
		S.Fill->SetWorldScale3D(FVector(0.84f, 0.84f, FMath::Max(H, 0.5f) / 100.f));
		S.Fill->SetWorldLocation(S.Pos + S.Up * (79.0 + H * 0.5));
	}
	if (S.Next < 0 || !Segs.IsValidIndex(S.Next) || !Segs[S.Next].bAlive || S.Work > 0.f || S.Store < 0.01) { return; }
	if (S.Store < TankerKg && S.Idle < 4.f) { return; }
	FSeg& N = Segs[S.Next];
	if (IsContainer(N) || !CanAccept(N, S.T)) { return; }
	const double Kg = FMath::Min(TankerKg, S.Store);
	AddItem(N, S.T, NewTanker(), Kg);
	S.Store -= Kg; S.Work = 0.35f;
	LunarAudio::PlayAt(this, TEXT("SFX_Pour_Tanker"), S.Pos, 0.7f, 2500.f); // plnění tankeru na rozvoz
}

bool ALunarBelts::PutCanister(const FVector& Aim, double Kg)
{
	float T = 0.f;
	const int32 Id = Nearest(Aim, 70.f, T);
	if (Id < 0 || IsContainer(Segs[Id]) || !CanAccept(Segs[Id], T)) { return false; }
	AddItem(Segs[Id], T, NewTanker(), Kg);
	LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Segs[Id].Pos, 0.8f, 2000.f);
	return true;
}

double ALunarBelts::TakeCanister(const FVector& Aim, double Room)
{
	if (Room < 0.01) { return 0.0; }
	int32 BS = -1, BI = -1; double BD = 120.0;
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		if (!Segs[I].bAlive) { continue; }
		for (int32 K = 0; K < Segs[I].Items.Num(); ++K)
		{
			const FItem& It = Segs[I].Items[K];
			if (It.bBrick || !It.M) { continue; }
			const double D = FVector::Dist(It.M->GetComponentLocation() - Segs[I].Up * 69.0, Aim);
			if (D < BD) { BD = D; BS = I; BI = K; }
		}
	}
	if (BS < 0) { return 0.0; }
	FItem& It = Segs[BS].Items[BI];
	const double Ok = FMath::Min(It.Kg, Room);
	It.Kg -= Ok;
	if (It.Kg < 0.001) { if (It.M) { It.M->DestroyComponent(); } Segs[BS].Items.RemoveAt(BI); }
	LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Segs[BS].Pos, 0.8f, 2000.f);
	return Ok;
}

void ALunarBelts::Tick(float Dt)
{
	Super::Tick(Dt);
	if (const ULunarEconomySubsystem* EcoE = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); EcoE && EcoE->bEmergency) { return; } // nouzové napájení: pásy, kontejnery i lis stojí
	for (int32 I = 0; I < Segs.Num(); ++I)
	{
		FSeg& S = Segs[I];
		if (S.bAlive && IsContainer(S)) { ContainerTick(I, Dt); continue; }
		if (!S.bAlive || S.Items.Num() == 0) { continue; }
		for (int32 K = 0; K < S.Items.Num(); ++K)
		{
			float Limit = K == 0 ? 1.f : S.Items[K - 1].P - BeltGap;
				if (IsPress(S) && !S.Items[K].bBrick) { Limit = FMath::Min(Limit, 0.5f); } // tanker se v lisu zastaví uprostřed
			S.Items[K].P = FMath::Max(S.Items[K].P, FMath::Min(S.Items[K].P + Dt / BeltTimeS * (IsCurved(S) ? 1.f : BeltLen / S.Len), Limit)); // stejná rychlost i na zkráceném kusu
		}
		if (IsPress(S) && !S.Items[0].bBrick && S.Items[0].P >= 0.49f) // lis pracuje: tanker -> cihla (stejné kg, výkup x2)
			{
				S.Work += Dt;
				if (S.Work >= PressTimeS)
				{
					S.Work = 0.f; S.Items[0].bBrick = true;
					LunarAudio::PlayAt(this, TEXT("SFX_Press"), S.Pos, 0.8f, 2500.f);
					if (UStaticMeshComponent* M = S.Items[0].M)
					{
						M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
						M->SetWorldScale3D(FVector(0.45f, 0.3f, 0.2f));
						LunarVisual::Tint(M, FLinearColor(0.6f, 0.22f, 0.08f));
					}
				}
			}
			if (S.Items[0].P >= 1.f) // přední zboží na konci kusu: na další kus, nebo do stanice
		{
			if (S.Next >= 0 && Segs[S.Next].bAlive)
			{
				FSeg& N = Segs[S.Next];
				if (IsContainer(N)) // pás vede do kontejneru: tanker se vysype dovnitř
				{
					if (ContainerFree(S.Next) >= S.Items[0].Kg) { ContainerAdd(S.Next, S.Items[0].Kg); LunarAudio::PlayAt(this, TEXT("SFX_Pour_Container"), N.Pos, 0.5f, 2500.f); if (S.Items[0].M) { S.Items[0].M->DestroyComponent(); } S.Items.RemoveAt(0); }
				}
				else if (CanAccept(N, S.T)) { const FItem It = S.Items[0]; S.Items.RemoveAt(0); AddItem(N, S.T, It.M, It.Kg); }
			}
			else
			{
				bool bDone = false;
				for (const FSink& K : Sinks)
				{
					if (K.S.IsValid() && FVector::Dist(Front(S), K.P) < 100.f) { UE_LOG(LogTemp, Display, TEXT("Lunar: belt delivered %.1f kg brick=%d press=%d"), S.Items[0].Kg, S.Items[0].bBrick, IsPress(S)); K.S->Receive(S.Items[0].Kg * (S.Items[0].bBrick ? BrickMult : 1.0)); if (S.Items[0].M) { S.Items[0].M->DestroyComponent(); } S.Items.RemoveAt(0); bDone = true; break; }
				}
				ALunarTower* Tw = bDone ? nullptr : ALunarTower::SinkAt(GetWorld(), Front(S), S.Items[0].bBrick); // pás končí u skladu munice / věže
				if (Tw && Tw->AcceptItem(S.Items[0].Kg, S.Items[0].bBrick)) { LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Front(S), 0.6f, 2000.f); if (S.Items[0].M) { S.Items[0].M->DestroyComponent(); } S.Items.RemoveAt(0); }
			}
		}
		for (FItem& It : S.Items) { Place(It, S); }
	}
}

void ALunarBelts::HideGhost()
{
	bDragging = false;
	for (UStaticMeshComponent* G : GhostPool) { G->SetVisibility(false); }
}

void ALunarBelts::ShowPlan(const TArray<FSeg>& Plan, bool bOk)
{
	if (!GhostMat[0])
	{
		UMaterialInterface* Base = LunarVisual::Solid();
		if (!Base) { Base = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))->GetMaterial(0); }
		for (int32 K = 0; K < 2; ++K)
		{
			GhostMat[K] = UMaterialInstanceDynamic::Create(Base, this);
			GhostMat[K]->SetVectorParameterValue(TEXT("Color"), K == 0 ? FLinearColor(0.1f, 0.9f, 0.3f) : FLinearColor(0.95f, 0.1f, 0.1f));
			GhostMat[K]->SetScalarParameterValue(TEXT("Glow"), 0.8f);
		}
	}
	static const TCHAR* Paths[3] = { TEXT("/Game/Art/Meshes/SM_BeltCurveL.SM_BeltCurveL"), TEXT("/Game/Art/Meshes/SM_Belt.SM_Belt"), TEXT("/Game/Art/Meshes/SM_BeltCurveR.SM_BeltCurveR") };
	while (GhostPool.Num() < Plan.Num())
	{
		UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
		G->SetupAttachment(RootComponent);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->RegisterComponent();
		GhostPool.Add(G);
	}
	for (int32 K = 0; K < GhostPool.Num(); ++K) // náhled = skutečný model pásu (rovný kus / zatáčka), zelený nebo červený
	{
		UStaticMeshComponent* G = GhostPool[K];
		if (K >= Plan.Num()) { G->SetVisibility(false); continue; }
		const FSeg& P = Plan[K];
		UStaticMesh* Want = LoadObject<UStaticMesh>(nullptr, P.Curve == 2 ? TEXT("/Game/Art/Meshes/SM_Press.SM_Press") : P.Curve == 3 ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : Paths[FMath::Clamp(P.Curve, -1, 1) + 1]);
		if (G->GetStaticMesh() != Want) { G->SetStaticMesh(Want); }
		G->SetVisibility(true);
		G->SetMaterial(0, GhostMat[bOk && P.bOk ? 0 : 1]);
		G->SetWorldLocationAndRotation(P.Pos + P.Up * (P.Curve == 3 ? 130.f : 2.f), FRotationMatrix::MakeFromXZ(P.Dir, P.Up).Rotator());
			G->SetWorldScale3D(P.Curve == 3 ? FVector(1.f, 1.f, 2.6f) : P.Curve == 0 ? FVector(P.Len / BeltLen, 1.f, 1.f) : FVector(1.f));
	}
}

// Cesta od první položky k míření: rovně, pak jedna zatáčka a zase rovně (jako ve Factoriu). Nejvýš MaxN kusů.
void ALunarBelts::MakePlan(const FSeg& Start, const FVector& Aim, int32 MaxN, TArray<FSeg>& Out) const
{
	Out.Reset();
	Out.Add(Start);
	const FVector R0 = FVector::CrossProduct(Start.Up, Start.Dir).GetSafeNormal(), Delta = Aim - Start.Pos;
	const float F = static_cast<float>(FVector::DotProduct(Delta, Start.Dir)), S = static_cast<float>(FVector::DotProduct(Delta, R0));
	const int32 Turn = FMath::Abs(S) > 70.f ? (S > 0.f ? 1 : -1) : 0;
	const int32 N1 = Turn ? FMath::Max(0, FMath::RoundToInt(F / BeltLen) - 1) : FMath::Max(0, FMath::RoundToInt(F / BeltLen));
	const int32 N2 = Turn ? FMath::Max(0, FMath::RoundToInt(FMath::Abs(S) / BeltLen)) : 0;
	for (int32 I = 0; I < N1 && Out.Num() < MaxN; ++I) { Out.Add(NextSeg(Out.Last(), 0)); }
	if (Turn && Out.Num() < MaxN) { Out.Add(NextSeg(Out.Last(), Turn)); }
	for (int32 I = 0; Turn && I < N2 && Out.Num() < MaxN; ++I) { Out.Add(NextSeg(Out.Last(), 0)); }
}

// Odbočka z boku: kusy jsou po 1 m, takže čelo posledního kusu skoro nikdy nedosedne k boku hlavního pásu (pak se nespojí,
// nebo se kus s pásem kříží). Poslední kus se proto zkrátí/prodlouží (25-125 cm), případně se jeden ubere nebo přidá,
// aby čelo skončilo 40 cm od osy hlavního pásu (Link ho pak zasune bokem).
void ALunarBelts::SnapSideJoin(TArray<FSeg>& Plan) const
{
	for (int32 Iter = 0; Iter < 3 && Plan.Num() > 0 && Plan.Last().Curve == 0; ++Iter)
	{
		const FSeg L = Plan.Last();
		const FVector From = Back(L);
		float BestS = 1e9f;
		for (const FSeg& X : Segs)
		{
			if (!X.bAlive || X.Curve != 0 || FMath::Abs(FVector::DotProduct(X.Dir, L.Dir)) > 0.3 || FVector::DotProduct(X.Up, L.Up) < 0.9) { continue; }
			const FVector Nx = FVector::CrossProduct(X.Up, X.Dir).GetSafeNormal();
			const float C = static_cast<float>(FVector::DotProduct(L.Dir, Nx));
			if (FMath::Abs(C) < 0.7f) { continue; }
			const float S = static_cast<float>(FVector::DotProduct(X.Pos - From, Nx)) / C; // vzdálenost od zadku kusu k ose X po směru kusu
			const FVector Hit = From + L.Dir * S;
			const float T = static_cast<float>(FVector::DotProduct(Hit - Back(X), X.Dir)) / X.Len;
			if (S > 0.f && S < 265.f && S < BestS && T > 0.15f && T < 0.85f && FMath::Abs(FVector::DotProduct(Hit - X.Pos, X.Up)) < 60.0) { BestS = S; }
		}
		if (BestS > 1e8f) { return; }
		const float Want = BestS - 40.f;
		if (Want < 25.f) { if (Plan.Num() < 2) { return; } Plan.Pop(); continue; } // kus by vjel do pásu: ubrat
		if (Want > 125.f) { Plan.Add(NextSeg(L, 0)); continue; }                  // chybí kousek: přidat
		FSeg N = MakeSeg(From + L.Dir * (Want * 0.5f), L.Dir, 0);
		N.Len = Want;
		Plan.Last() = N;
		return;
	}
}

void ALunarBelts::TestBuild(const FVector& From, const FVector& Dir, const FVector& Aim)
{
	TArray<FSeg> Plan;
	MakePlan(MakeSeg(From, Dir, 0), Aim, 50, Plan);
	SnapSideJoin(Plan);
	for (const FSeg& P : Plan) { AddSeg(P.Pos, P.Curve == 0 ? P.Dir * (P.Len / BeltLen) : P.Dir, P.Curve); }
}

void ALunarBelts::BuildTick(APlayerController* PC, AMyProjectCharacter* Ch, ULunarEconomySubsystem* Eco, bool bPressed, bool bHeld, bool bReleased, bool bRemove, bool bRotate)
{
	if (bRotate) { BuildRot = (BuildRot + 1) & 3; }
	FVector VL; FRotator VR;
	PC->GetPlayerViewPoint(VL, VR);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BeltAim), false, Ch);
	if (!Planet.IsValid() || !GetWorld()->LineTraceSingleByChannel(H, VL, VL + VR.Vector() * 650.f, ECC_Visibility, Q)) { HideGhost(); Eco->BuildCount = 0; return; }
	const FVector A = H.ImpactPoint;
	if (bRemove)
	{
		float T = 0.f;
		const int32 Id = Nearest(A, 80.f, T);
		if (Id >= 0 && IsContainer(Segs[Id])) // zbořený kontejner: jeho roboti se vrátí (celá cena zpět, náklad jako prach z kontejneru)
		{
			double Kg = 0.0; int32 N = 0;
			for (ALunarRobots* R : TActorRange<ALunarRobots>(GetWorld())) { N += R->RemoveAt(Segs[Id].Pos, -1, Kg); }
			const int32 Left = ALunarRobots::Owned(GetWorld(), Eco->RobotStock);
			for (int32 K = 0; K < N; ++K) { Eco->AddCredits(LunarRobot::PriceFor(Left + K)); } // cena posledních koupených
			Eco->AddCredits(Kg * LunarTools::KrPerKg);
		}
		if (Id >= 0) { Eco->AddCredits(IsPress(Segs[Id]) ? PressPrice : IsContainer(Segs[Id]) ? ContainerPrice + Segs[Id].Store * LunarTools::KrPerKg : BeltPrice); Remove(Id); } // zbourání vrací celou cenu (i prach z kontejneru)
		return;
	}
	// začátek: nejbližší přichytávací místo k míření: volný konec pásu (naváže), vstup stanice nebo volný začátek pásu (staví se proti
	// směru jízdy rovně); jinak nový kus ve směru pohledu (R otáčí o 90°)
	FSeg Start;
	int32 Type = 0;
	FVector CBack = FVector::ZeroVector, CDir = FVector::ForwardVector;
	{
		float BestD = 1e9f;
		TSet<int32> HasIn;
		for (const FSeg& S : Segs) { if (S.bAlive && S.Next >= 0) { HasIn.Add(S.Next); } }
		for (int32 I = 0; I < Segs.Num(); ++I)
		{
			const FSeg& S = Segs[I];
			if (!S.bAlive) { continue; }
			if (IsContainer(S) && S.Next < 0) // od kontejneru se staví na kteroukoli stranu: první kus míří od něj k místu míření
			{
				const float D = static_cast<float>(FVector::Dist(S.Pos, A));
				const FVector Away = (A - S.Pos) - S.Up * FVector::DotProduct(A - S.Pos, S.Up);
				if (D < 250.f && D < BestD && !Away.IsNearlyZero()) { BestD = D; Type = 1; Start = MakeSeg(S.Pos + Away.GetSafeNormal() * BeltLen, Away, 0); }
			}
			else if (S.Next < 0 && !AtSink(Front(S))) { const float D = static_cast<float>(FVector::Dist(Front(S), A)); if (D < 200.f && D < BestD) { BestD = D; Type = 1; Start = NextSeg(S, 0); } }
			if (S.Curve == 0 && !HasIn.Contains(I)) { const float D = static_cast<float>(FVector::Dist(Back(S), A)); if (D < 120.f && D < BestD) { BestD = D; Type = 2; CBack = Back(S); CDir = S.Dir; } }
		}
		for (const FSink& K : Sinks) { const float D = static_cast<float>(FVector::Dist(K.P, A)); if (K.S.IsValid() && D < 300.f && D < BestD) { BestD = D; Type = 2; CBack = K.P; CDir = -K.Out; } }
	}
	auto RevPiece = [&](const FVector& B, const FVector& D, int32 K) { return MakeSeg(B - D * (BeltLen * (0.5f + K)), D, 0); };
	const bool bPress = Eco->BuildItem == 2 || Eco->BuildItem == 3; // lis a kontejner se staví po jednom kuse, bez tažení
	const int32 SingleCurve = Eco->BuildItem == 3 ? 3 : 2;
	const double Unit = Eco->BuildItem == 2 ? PressPrice : Eco->BuildItem == 3 ? ContainerPrice : BeltPrice;
	if (Type == 2) { Start = RevPiece(CBack, CDir, 0); }
	if (Type == 0)
	{
		FSeg Tmp = MakeSeg(A, VR.Vector(), 0);
		Start = MakeSeg(A, Tmp.Dir.RotateAngleAxis(90.f * BuildRot, Tmp.Up), 0);
	}
	if (bPress) { Start.Curve = SingleCurve; bDragging = false; }
	if (bPressed && !bDragging && !bPress) { bDragging = true; Anchor = Start; bRev = Type == 2; RevBack = CBack; RevDir = CDir; }
	if (bDragging && !bHeld && !bReleased) { bDragging = false; }
	const int32 MaxN = FMath::Clamp(FMath::FloorToInt(Eco->GetCredits() / Unit), 0, 300);
	TArray<FSeg> Plan;
	if (bDragging && bRev)
	{
		const int32 N = FMath::Clamp(FMath::RoundToInt(static_cast<float>(FVector::DotProduct(A - RevBack, -RevDir)) / BeltLen), 1, FMath::Max(MaxN, 1));
		for (int32 K = 0; K < N; ++K) { Plan.Add(RevPiece(RevBack, RevDir, K)); }
	}
	else if (bDragging) { MakePlan(Anchor, A, FMath::Max(MaxN, 1), Plan); }
	else { Plan.Add(Start); }
	if (!bPress && !(bDragging && bRev)) { SnapSideJoin(Plan); }
	// platnost: volné místo (pásy, objekty) a hráč má na to kredity
	FCollisionQueryParams OQ(SCENE_QUERY_STAT(BeltFit), false, Ch);
	OQ.AddIgnoredActor(Planet.Get());
	bool bAllOk = true, bBase = false;
	for (FSeg& P : Plan)
	{
		P.bOk = true;
		for (const FSeg& S : Segs) { if (S.bAlive && Overlaps(P, S)) { P.bOk = false; break; } } // pás přes pás se stavět nesmí
		if (P.bOk && Planet.IsValid() && Planet->IsInBase(P.Pos)) { P.bOk = false; bBase = true; } // v budově základny se nestaví
		if (P.bOk && GetWorld()->OverlapBlockingTestByChannel(P.Pos + P.Up * 60.f, FRotationMatrix::MakeFromXZ(P.Dir, P.Up).ToQuat(), ECC_Visibility, FCollisionShape::MakeBox(FVector(40.f, 40.f, 25.f)), OQ)) { P.bOk = false; }
		bAllOk = bAllOk && P.bOk;
	}
	const double Cost = Plan.Num() * Unit;
	const bool bAfford = Cost <= Eco->GetCredits();
	Eco->BuildCount = Plan.Num(); Eco->BuildCost = Cost; Eco->bBuildOk = bAllOk && bAfford;
	Eco->BuildNote = !bAfford ? TEXT("Nemáš dost kreditů") : !bAllOk ? (bBase ? TEXT("V základně se nestaví") : TEXT("Tady stavět nejde")) : TEXT("");
	ShowPlan(Plan, bAllOk && bAfford);
	if (bPress ? bPressed : (bDragging && bReleased))
	{
		bDragging = false;
		if (!bAllOk || !bAfford) { Eco->ShowMessage(FText::FromString(Eco->BuildNote), 2.5f); return; }
		Eco->AddCredits(-Cost);
		LunarAudio::Play2D(this, TEXT("SFX_Buy"), 0.7f);
		for (const FSeg& P : Plan) { AddSeg(P.Pos, P.Curve == 0 ? P.Dir * (P.Len / BeltLen) : P.Dir, P.Curve); }
	}
}

// lunar.belttest: hlavní pás od vstupu stanice (6 kusů), boční větev (3 kusy) do třetího kusu a řetěz s ZATÁČKOU na zadním konci;
// po jednom tankeru (5 kg) na konec všech tří a jeden na druhý vstup (+ odbočky z druhé strany, viz níže). Tanker z druhého vstupu projde lisem (cihla se vykupuje 2x), za ním kontejner s 12 kg pošle tři tankery stejnou cestou: kredity celkem +245, 14 kusů.
static FAutoConsoleCommandWithWorld GBeltTest(TEXT("lunar.belttest"), TEXT("Headless check of gridless belts, side merge, curve and save"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
			ALunarStation* St = nullptr;
			for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 2) { St = S; } }
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!B || !St || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: belttest missing belts/station")); return; }
			B->Clear(); // test běží nad čistým stavem
			const FVector Out = -St->GetActorForwardVector(), Side = FVector::CrossProduct(FVector::UpVector, Out); // osy: X = ven ze vstupu, Y = bok
			const FVector Mouth = St->GetActorLocation() + Out * 230.0;
			auto L = [&](double X, double Y) { return Mouth + Out * X + Side * Y; };
			for (int32 K = 5; K >= 0; --K) { B->AddSeg(L(50 + 100 * K, 0), -Out); }
			for (int32 K = 2; K >= 0; --K) { B->AddSeg(L(250, 100 + 100 * K), -Side); }
			B->AddSeg(L(650, 100), -Side, 0);  // rovný kus před zatáčkou
			B->AddSeg(L(650, 0), -Side, -1);   // zatáčka -Y -> -X, výstup přesně na zadní konec hlavního pásu
			const FVector M2 = St->GetActorLocation() + LunarBase::FrontSink; // druhý vstup (přední zeď): pás jede po -Y
			for (int32 K = 1; K >= 0; --K) { B->AddSeg(M2 + FVector(0, 50 + 100 * K, 0), FVector(0, -1, 0), K == 0 ? 2 : 0); } // poslední kus před vstupem je lis
			const bool b4 = B->PutCanister(M2 + FVector(0, 150, 0));
			const int32 Ct = B->AddSeg(M2 + FVector(0, 250, 0), FVector(0, -1, 0), 3); // kontejner před pásem k druhému vstupu: 12 kg = tankery 5 + 5 + 2
			B->ContainerAdd(Ct, 12.0);
			const bool b1 = B->PutCanister(L(600, 0)), b2 = B->PutCanister(L(250, 300)), b3 = B->PutCanister(L(650, 100));
			// odbočky z druhé strany s "nekulatou" vzdáleností: poslední kus se musí dorovnat a zasunout bokem do hlavního pásu;
			// jedna vede z boku kontejneru (10 kg = 2 tankery), na druhou se položí tanker: +50 a +25, celkem +320, 23 kusů
			const int32 Ct2 = B->AddSeg(L(450, -480), Out, 3);
			B->ContainerAdd(Ct2, 10.0);
			B->TestBuild(L(450, -380), Side, L(450, 0));
			B->TestBuild(L(350, -337), Side, L(350, 0));
			const bool b5 = B->PutCanister(L(350, -337));
			UE_LOG(LogTemp, Display, TEXT("Lunar: belttest side joins put=%d"), b5);
			TArray<FVector> P, D; TArray<int32> C;
			TArray<float> St2; B->Export(P, D, C, St2);
			UE_LOG(LogTemp, Display, TEXT("Lunar: belttest placed segs=%d put=%d,%d,%d,%d credits=%.1f exported=%d"), B->Count(), b1, b2, b3, b4, Eco->GetCredits(), P.Num());
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W]()
			{
				ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
				UE_LOG(LogTemp, Display, TEXT("Lunar: belttest t=%d credits=%.1f"), N * 2, E->GetCredits());
				if (++N > 12) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 2.f, true);
		}), 6.f, false);
	}));

// lunar.fronttest: pás postavený jako hráč tažením k přednímu vstupu přijímače (vedle hlavních dveří); tanker musí doputovat a zaplatit
static FAutoConsoleCommandWithWorld GFrontTest(TEXT("lunar.fronttest"), TEXT("Headless check: belt to the front dust-receiver entrance pays credits"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
			ALunarStation* St = nullptr;
			for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 2) { St = S; } }
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!B || !St || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: fronttest missing belts/station")); return; }
			B->Clear();
			const FVector M2 = St->GetActorLocation() + LunarBase::FrontSink;
			B->TestBuild(M2 + FVector(0, 600, 0), FVector(0, -1, 0), M2);
			const bool bPut = B->PutCanister(M2 + FVector(0, 450, 0), 1.0);
			const bool bPut2 = B->PutCanister(M2 + FVector(0, 300, 0), 1.0);
			const double Taken = B->TakeCanister(M2 + FVector(0, 300, 0), 5.0), TakenFull = B->TakeCanister(M2 + FVector(0, 300, 0), 0.0);
			UE_LOG(LogTemp, Display, TEXT("Lunar: fronttest pickup put=%d took=%.2f tookWhenFull=%.2f"), bPut2, Taken, TakenFull);
			UE_LOG(LogTemp, Display, TEXT("Lunar: fronttest segs=%d put=%d credits=%.1f machineKg=%.2f"), B->Count(), bPut, Eco->GetCredits(), Eco->MachineKg);
			static int32 N = 0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W]()
			{
				ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
				UE_LOG(LogTemp, Display, TEXT("Lunar: fronttest t=%d credits=%.1f machineKg=%.2f"), N * 2, E->GetCredits(), E->MachineKg);
				if (++N > 5) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 2.f, true);
		}), 6.f, false);
	}));
