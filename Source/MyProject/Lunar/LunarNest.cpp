#include "Lunar/LunarNest.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarDig.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"

namespace
{
	const TCHAR* const NestMeshOf[LunarNests::Parts] = { TEXT("SM_Nest_Hive"), TEXT("SM_Nest_Eggs"), TEXT("SM_Nest_Spire"), TEXT("SM_Nest_Cocoon"), TEXT("SM_Nest_Totem"),
		TEXT("SM_Nest_Gate"), TEXT("SM_Nest_Web"), TEXT("SM_Nest_Carpet"), TEXT("SM_Nest_Throne"), nullptr };
	const TCHAR* const CraterMesh[4] = { TEXT("SM_NestCrater_A"), TEXT("SM_NestCrater_B"), TEXT("SM_NestCrater_C"), TEXT("SM_NestCrater_D") };
	const float CraterWeb[4] = { 520.f, 760.f, 920.f, 1080.f };   // poloměr zapředení kráteru (cm)
	const FVector SpireMouth(114.f, -23.f, 660.f);                    // ústí Snovací věže v modelu (cm)
	UStaticMesh* NestMesh(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), N, N)); }
	ALunarPlanet* NestPlanet(UWorld* W) { return TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr; }
	ADayNightDirector* NestDirector(UWorld* W) { return TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr; }
	double Theta(const FVector& D) { return FMath::Acos(FMath::Clamp(D.GetSafeNormal().Z, -1.0, 1.0)); }
	/** Body našich staveb (základna, věže, kontejnery): hnízda nejblíž nim útočí jako první a nové hnízdo se k nim nepostaví. */
	void OurStuff(UWorld* W, const ALunarPlanet* Pl, TArray<FVector>& Out)
	{
		Out.Add(Pl->PoleTop());
		for (const ALunarTower* T : TActorRange<ALunarTower>(W)) { if (!T->IsGhost()) { Out.Add(T->GetActorLocation()); } }
		for (const ALunarBelts* Bl : TActorRange<ALunarBelts>(W)) { TArray<int32> Ids; Bl->ContainerIds(Ids); for (int32 I : Ids) { Out.Add(Bl->ContainerPos(I)); } break; }
	}
}

ALunarNest::ALunarNest()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarNest* ALunarNest::Spawn(UWorld* W, ALunarPlanet* Pl, const FVector& InDir, int32 InTier, int32 InSeed, const TArray<float>* HP)
{
	if (!W || !Pl) { return nullptr; }
	UClass* Cls = LoadClass<ALunarNest>(nullptr, TEXT("/Game/Blueprints/BP_Nest.BP_Nest_C"));
	if (!Cls) { Cls = ALunarNest::StaticClass(); }
	const FVector D = InDir.GetSafeNormal();
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALunarNest* N = W->SpawnActor<ALunarNest>(Cls, Pl->SurfacePoint(D), FRotator::ZeroRotator, P);
	if (!N) { return nullptr; }
	N->Planet = Pl; N->Dir = D;
	N->T1 = FVector::CrossProduct(D, FMath::Abs(D.Z) < 0.95 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
	N->T2 = FVector::CrossProduct(D, N->T1);
	N->Build(InTier, InSeed, HP);
	return N;
}

FVector ALunarNest::Surface(const FVector2D& L, FVector* OutUp) const
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector D = (Dir * Pl->Radius + T1 * L.X + T2 * L.Y).GetSafeNormal();
	if (OutUp) { *OutUp = D; }
	return Pl->SurfacePoint(D);
}

int32 ALunarNest::AddPart(ENestPart Kind, const FVector2D& L, float Yaw, float Scale)
{
	FPart P;
	P.Kind = Kind; P.Scale = Scale; P.Phase = FMath::FRand() * 6.f;
	P.Pos = Surface(L, &P.Up);
	FVector Fwd = (T1 * FMath::Cos(FMath::DegreesToRadians(Yaw)) + T2 * FMath::Sin(FMath::DegreesToRadians(Yaw)));
	Fwd = (Fwd - P.Up * FVector::DotProduct(Fwd, P.Up)).GetSafeNormal();
	P.Rot = FRotationMatrix::MakeFromXZ(Fwd, P.Up).ToQuat();
	const float Base = LunarNests::PartHP[static_cast<int32>(Kind)];
	const float TierMul = Tier >= 4 ? 1.6f : Tier == 3 ? 1.3f : 1.f;
	P.Max = Base < 0.f ? -1.f : Base * TierMul * (Kind == ENestPart::Hive ? Scale * Scale : 1.f);
	P.HP = P.Max < 0.f ? 1.f : P.Max;
	P.M = NewObject<UStaticMeshComponent>(this);
	P.M->SetStaticMesh(NestMesh(NestMeshOf[static_cast<int32>(Kind)] ? NestMeshOf[static_cast<int32>(Kind)] : TEXT("SM_NestCrater_A")));
	P.M->SetupAttachment(RootComponent);
	P.M->SetUsingAbsoluteLocation(true); P.M->SetUsingAbsoluteRotation(true); P.M->SetUsingAbsoluteScale(true);
	const bool bSolid = Kind != ENestPart::Carpet;
	P.M->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	P.M->SetCollisionObjectType(ECC_WorldStatic);
	P.M->SetCollisionResponseToAllChannels(ECR_Block);
	P.M->SetCastShadow(Kind == ENestPart::Hive || Kind == ENestPart::Throne || Kind == ENestPart::Spire || Kind == ENestPart::Gate);
	P.M->RegisterComponent();
	P.M->SetWorldLocationAndRotation(P.Pos, P.Rot);
	P.M->SetWorldScale3D(FVector(Scale));
	if (Kind == ENestPart::Carpet) { P.WebR = 330.f * Scale; }
	return PartsArr.Add(P);
}

// Rozvržení podle úrovně (jako budovy města frakce): střed (Úl / Trůn), kolem líhně, kokony, totemy, věže, brány, pavučiny,
// zem zapředená v šestiúhelnících a za okrajem zapředené krátery (čím vyšší úroveň, tím víc zapředené).
void ALunarNest::Build(int32 InTier, int32 InSeed, const TArray<float>* HP)
{
	Tier = FMath::Clamp(InTier, 1, 4); Seed = InSeed;
	for (FPart& P : PartsArr) { if (P.M) { P.M->DestroyComponent(); } }
	PartsArr.Reset();
	FRandomStream R(Seed);
	const float WebR = LunarNests::WebRadius[Tier];
	TArray<TPair<FVector2D, float>> Taken;
	auto Free = [&](const FVector2D& L, float Rad) { for (const TPair<FVector2D, float>& T : Taken) { if (FVector2D::Distance(L, T.Key) < Rad + T.Value) { return false; } } return true; };
	auto Place = [&](ENestPart K, int32 Count, float RMin, float RMax, float SMin, float SMax, int32 YawMode)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			for (int32 Try = 0; Try < 40; ++Try)
			{
				const float A = R.FRandRange(0.f, 2.f * PI), Rr = R.FRandRange(RMin, RMax), S = R.FRandRange(SMin, SMax);
				const FVector2D L(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr);
				const float Rad = LunarNests::PartRadius[static_cast<int32>(K)] * S;
				if (!Free(L, Rad)) { continue; }
				Taken.Add({ L, Rad });
				const float Yaw = YawMode == 0 ? R.FRandRange(0.f, 360.f) : FMath::RadiansToDegrees(A) + (YawMode == 2 ? 180.f : 0.f); // 1 = ven, 2 = do středu
				AddPart(K, L, Yaw, S);
				break;
			}
		}
	};
	// zapředená zem: šestiúhelníková mřížka placek (6 m) do poloměru WebR
	for (int32 Q = -4; Q <= 4; ++Q)
	{
		for (int32 S = -4; S <= 4; ++S)
		{
			const FVector2D L(520.f * (Q + S * 0.5f), 450.f * S);
			if (L.Size() <= WebR - 150.f) { AddPart(ENestPart::Carpet, L + FVector2D(R.FRandRange(-60.f, 60.f), R.FRandRange(-60.f, 60.f)), R.FRandRange(0.f, 360.f), R.FRandRange(0.95f, 1.15f)); }
		}
	}
	if (Tier >= 4)
	{
		AddPart(ENestPart::Throne, FVector2D::ZeroVector, R.FRandRange(0.f, 360.f), 1.f);
		Taken.Add({ FVector2D::ZeroVector, LunarNests::PartRadius[static_cast<int32>(ENestPart::Throne)] });
		for (int32 K = 0; K < 4; ++K) { const float A = PI * 0.5f * K + PI * 0.25f; const FVector2D L(FMath::Cos(A) * 1550.f, FMath::Sin(A) * 1550.f); Taken.Add({ L, 150.f }); AddPart(ENestPart::Spire, L, FMath::RadiansToDegrees(A), 1.15f); }
	}
	else
	{
		const float HiveS = Tier == 1 ? 0.65f : Tier == 2 ? 0.9f : 1.15f;
		AddPart(ENestPart::Hive, FVector2D::ZeroVector, R.FRandRange(0.f, 360.f), HiveS);
		Taken.Add({ FVector2D::ZeroVector, LunarNests::PartRadius[0] * HiveS });
	}
	const int32 T = Tier;
	Place(ENestPart::Gate, T >= 4 ? 2 : T >= 2 ? 1 : 0, WebR * 0.82f, WebR * 0.9f, 1.f, 1.1f, 2);
	Place(ENestPart::Eggs, T >= 4 ? 4 : T, 450.f, WebR * 0.6f, 0.85f, 1.15f, 0);
	Place(ENestPart::Spire, T == 3 ? 2 : T == 2 ? 1 : 0, 600.f, WebR * 0.75f, 0.9f, 1.1f, 1);
	Place(ENestPart::Totem, T >= 4 ? 3 : T - 1, 500.f, WebR * 0.8f, 0.9f, 1.1f, 1);
	Place(ENestPart::Cocoon, T >= 4 ? 6 : T + 1, 400.f, WebR * 0.85f, 0.85f, 1.2f, 0);
	Place(ENestPart::Web, T >= 4 ? 4 : T, 500.f, WebR * 0.9f, 0.85f, 1.1f, 1);
	// zapředené krátery za okrajem: dál od základny víc a hustěji zapředené
	static const int32 Craters[5][4] = { { -1, -1, -1, -1 }, { 0, -1, -1, -1 }, { 0, 1, -1, -1 }, { 1, 2, 0, -1 }, { 2, 3, 3, 1 } };
	for (int32 K = 0; K < 4; ++K)
	{
		const int32 C = Craters[T][K];
		if (C < 0) { continue; }
		for (int32 Try = 0; Try < 30; ++Try)
		{
			const float A = R.FRandRange(0.f, 2.f * PI), Rr = WebR + CraterWeb[C] * R.FRandRange(0.6f, 1.1f);
			const FVector2D L(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr);
			if (!Free(L, CraterWeb[C])) { continue; }
			Taken.Add({ L, CraterWeb[C] });
			const int32 I = AddPart(ENestPart::Crater, L, R.FRandRange(0.f, 360.f), R.FRandRange(0.9f, 1.1f));
			PartsArr[I].M->SetStaticMesh(NestMesh(CraterMesh[C]));
			PartsArr[I].WebR = CraterWeb[C] * PartsArr[I].Scale;
			break;
		}
	}
	if (HP) // uložený stav: zničené stavby zmizí
	{
		for (int32 I = 0; I < PartsArr.Num() && I < HP->Num(); ++I)
		{
			if ((*HP)[I] <= 0.f && PartsArr[I].Max > 0.f) { PartsArr[I].HP = 0.f; PartsArr[I].M->DestroyComponent(); PartsArr[I].M = nullptr; }
			else if (PartsArr[I].Max > 0.f) { PartsArr[I].HP = FMath::Min((*HP)[I], PartsArr[I].Max); }
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: nest tier %d seed %d at %.0f deg: %d parts"), Tier, Seed, FMath::RadiansToDegrees(Theta(Dir)), PartsArr.Num());
}

void ALunarNest::Generate(UWorld* W, ALunarPlanet* Pl, int32 InSeed)
{
	for (ALunarNest* N : TActorRange<ALunarNest>(W)) { N->Destroy(); }
	FRandomStream R(InSeed);
	TArray<FVector> Dirs, Ours;
	OurStuff(W, Pl, Ours); // starší save: hnízdo nesmí vyrůst na hráčových stavbách
	// Královnin trůn na odvrácené straně, pak hnízdiště, doupata a zámotky v pásech podle vzdálenosti od základny
	Dirs.Add(FVector(0.03, 0.02, -1.0).GetSafeNormal());
	Spawn(W, Pl, Dirs[0], 4, R.RandRange(1, 1 << 30));
	struct FBand { double F0, F1; int32 N; };
	static const FBand Bands[3] = { { 0.2, 0.36, 4 }, { 0.4, 0.58, 4 }, { 0.62, 0.86, 5 } };
	for (const FBand& B : Bands)
	{
		int32 Made = 0;
		for (int32 Try = 0; Try < 400 && Made < B.N; ++Try)
		{
			const double Th = PI * R.FRandRange(static_cast<float>(B.F0), static_cast<float>(B.F1)), Ph = R.FRandRange(0.f, 2.f * PI);
			const FVector D(FMath::Sin(Th) * FMath::Cos(Ph), FMath::Sin(Th) * FMath::Sin(Ph), FMath::Cos(Th));
			bool bOk = true;
			for (const FVector& O : Dirs) { bOk &= FMath::Acos(FMath::Clamp(FVector::DotProduct(O, D), -1.0, 1.0)) * Pl->Radius > 5200.0; }
			for (const FVector& O : Ours) { bOk &= FVector::Dist(O, Pl->SurfacePoint(D)) > 3500.0; }
			bOk &= FMath::Acos(FMath::Clamp(FVector::DotProduct(ALunarDig::WreckDir(), D), -1.0, 1.0)) * Pl->Radius > 9000.0; // vrak zametače 211
			if (!bOk) { continue; }
			Dirs.Add(D); ++Made;
			Spawn(W, Pl, D, LunarNests::TierAt(Th), R.RandRange(1, 1 << 30));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: nests generated (seed %d): %d"), InSeed, Dirs.Num());
}

FString ALunarNest::DawnGrowth(UWorld* W, int32 Day)
{
	ALunarPlanet* Pl = NestPlanet(W);
	if (!Pl) { return FString(); }
	TArray<ALunarNest*> Alive;
	int32 Total = 0;
	for (ALunarNest* N : TActorRange<ALunarNest>(W)) { ++Total; if (!N->bCleared) { Alive.Add(N); } }
	FString Msg;
	for (ALunarNest* N : Alive) // stárnutí: zámotek dál od základny doroste na doupě
	{
		++N->Age;
		const int32 Cap = LunarNests::TierAt(Theta(N->Dir));
		if (N->Tier < 3 && N->Tier < Cap && N->Age >= 3 + 2 * N->Tier)
		{
			N->Age = 0;
			N->Build(N->Tier + 1, N->Seed + 77, nullptr);
			Msg = FString::Printf(TEXT("Hnízdo %.0f m od základny se rozrostlo: teď je to %s."), Theta(N->Dir) * Pl->Radius / 100.0, LunarNests::TierName[N->Tier]);
		}
	}
	// rozpínání (jako ve Factoriu): z živého hnízda se oddělí kolonie a založí nový zámotek o kus dál
	const float Chance = FMath::Min(0.25f + 0.04f * Day, 0.6f);
	if (Alive.Num() > 0 && Total < LunarNests::MaxNests && FMath::FRand() < Chance)
	{
		TArray<FVector> Ours; OurStuff(W, Pl, Ours);
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const ALunarNest* From = Alive[FMath::RandRange(0, Alive.Num() - 1)];
			const FVector Tx = FVector::CrossProduct(From->Dir, FVector::ForwardVector).GetSafeNormal(), Ty = FVector::CrossProduct(From->Dir, Tx);
			const float A = FMath::FRandRange(0.f, 2.f * PI), Dist = FMath::FRandRange(3200.f, 5000.f);
			const FVector D = (From->Dir * Pl->Radius + (Tx * FMath::Cos(A) + Ty * FMath::Sin(A)) * Dist).GetSafeNormal();
			if (Theta(D) < PI * 0.2) { continue; }
			bool bOk = true;
			for (ALunarNest* N : TActorRange<ALunarNest>(W)) { bOk &= FVector::Dist(N->Center(), Pl->SurfacePoint(D)) > 3600.0; }
			for (const FVector& O : Ours) { bOk &= FVector::Dist(O, Pl->SurfacePoint(D)) > 2800.0; }
			if (!bOk) { continue; }
			Spawn(W, Pl, D, 1, FMath::RandRange(1, 1 << 30));
			Msg = FString::Printf(TEXT("Pavouci v noci založili nové hnízdo (zámotek) %.0f m od základny."), Theta(D) * Pl->Radius / 100.0);
			break;
		}
	}
	return Msg;
}

bool ALunarNest::IsWebbed(const UWorld* W, const FVector& P)
{
	if (!W) { return false; }
	for (const ALunarNest* N : TActorRange<ALunarNest>(W))
	{
		if (N->bCleared || FVector::Dist(N->Center(), P) > LunarNests::WebRadius[N->Tier] + 4000.0) { continue; }
		if (FVector::Dist(N->Center(), P) < LunarNests::WebRadius[N->Tier]) { return true; }
		for (const FPart& Pt : N->PartsArr) { if (Pt.Kind == ENestPart::Crater && Pt.M && FVector::Dist(Pt.Pos, P) < Pt.WebR) { return true; } }
	}
	return false;
}

TArray<ALunarNest*> ALunarNest::AttackNests(UWorld* W, int32 Count)
{
	TArray<ALunarNest*> Out;
	ALunarPlanet* Pl = NestPlanet(W);
	if (!Pl) { return Out; }
	TArray<FVector> Ours; OurStuff(W, Pl, Ours);
	TArray<TPair<double, ALunarNest*>> Sorted;
	for (ALunarNest* N : TActorRange<ALunarNest>(W))
	{
		if (N->bCleared) { continue; }
		double Best = 1e12;
		for (const FVector& O : Ours) { Best = FMath::Min(Best, FVector::Dist(O, N->Center())); }
		Sorted.Add({ Best * FMath::FRandRange(0.85f, 1.25f), N }); // trochu náhody, ať útočí i jiná hnízda
	}
	Sorted.Sort([](const TPair<double, ALunarNest*>& A, const TPair<double, ALunarNest*>& B) { return A.Key < B.Key; });
	for (int32 I = 0; I < Sorted.Num() && Out.Num() < Count; ++I) { Out.Add(Sorted[I].Value); }
	return Out;
}

ALunarNest* ALunarNest::NearestTo(UWorld* W, const FVector& P, int32 MinTier)
{
	ALunarNest* Best = nullptr; double BD = 1e12;
	for (ALunarNest* N : TActorRange<ALunarNest>(W)) { const double D = FVector::Dist(N->Center(), P); if (!N->bCleared && N->Tier >= MinTier && D < BD) { BD = D; Best = N; } }
	return Best;
}

int32 ALunarNest::AliveCount() const { int32 N = 0; for (const FPart& P : PartsArr) { N += P.Max > 0.f && P.HP > 0.f ? 1 : 0; } return N; }
int32 ALunarNest::TotalCount() const { int32 N = 0; for (const FPart& P : PartsArr) { N += P.Max > 0.f ? 1 : 0; } return N; }

float ALunarNest::AggroRadius() const
{
	int32 Totems = 0;
	for (const FPart& P : PartsArr) { Totems += P.Kind == ENestPart::Totem && P.HP > 0.f ? 1 : 0; }
	return (LunarNests::WebRadius[Tier] + 900.f + 900.f * Totems) * LunarSuit::HearMul(GetWorld()); // každý totem vidí o 9 m dál; tlumiče skafandru
}

FString ALunarNest::TitleText() const
{
	return FString::Printf(TEXT("%s  ·  úroveň %d  ·  stavby %d / %d"), LunarNests::TierName[Tier], Tier, AliveCount(), TotalCount());
}

FVector ALunarNest::PartPos(int32 I) const
{
	if (!PartsArr.IsValidIndex(I)) { return Center(); }
	const FPart& P = PartsArr[I];
	const float H = P.Kind == ENestPart::Spire ? 400.f : P.Kind == ENestPart::Throne ? 600.f : P.Kind == ENestPart::Totem ? 300.f : P.Kind == ENestPart::Hive ? 180.f : 80.f;
	return P.Pos + P.Up * (H * P.Scale);
}

FString ALunarNest::PartLabel(int32 I) const
{
	const FPart& P = PartsArr[I];
	return FString::Printf(TEXT("%s  %.0f / %.0f"), LunarNests::PartName[static_cast<int32>(P.Kind)], FMath::Max(P.HP, 0.f), P.Max);
}

int32 ALunarNest::NearestPart(const FVector& P, float MaxDist) const
{
	int32 Best = -1; double BD = MaxDist;
	for (int32 I = 0; I < PartsArr.Num(); ++I) { const double D = FVector::Dist(PartPos(I), P); if (PartTargetable(I) && PartsArr[I].Die <= -100.f && D < BD) { BD = D; Best = I; } }
	return Best;
}

bool ALunarNest::HitComponent(const UPrimitiveComponent* C, float Dmg)
{
	for (int32 I = 0; I < PartsArr.Num(); ++I) { if (PartsArr[I].M == C) { return HitPart(I, Dmg); } }
	return false;
}

bool ALunarNest::HitPart(int32 I, float Dmg)
{
	if (!PartTargetable(I) || PartsArr[I].Die > -100.f || bCleared) { return false; }
	FPart& P = PartsArr[I];
	P.HP -= Dmg; P.Flash = 0.09f;
	AlertT = FMath::Max(AlertT, 10.f); // střelba hnízdo vzbudí
	if (FMath::FRand() < 0.35f) { LunarFx::Burst(GetWorld(), PartPos(I), FLinearColor(0.05f, 0.04f, 0.06f), 2); }
	if (P.HP > 0.f) { return false; }
	KillPart(I);
	return true;
}

void ALunarNest::KillPart(int32 I)
{
	FPart& P = PartsArr[I];
	P.HP = 0.f; P.Die = 0.f;
	const FVector At = PartPos(I);
	OnPartDestroyed(P.Kind, At);
	ALunarPlanet* Pl = Planet.Get();
	switch (P.Kind) // co ze stavby vypadne
	{
	case ENestPart::Cocoon: ALunarPickup::Drop(GetWorld(), Pl, At, FMath::FRandRange(4.0f, 12.0f) * Tier); ALunarPickup::Drop(GetWorld(), Pl, At, 0.0); break;
	case ENestPart::Eggs: ALunarPickup::Drop(GetWorld(), Pl, At, 0.0); break;
	case ENestPart::Spire: case ENestPart::Totem: case ENestPart::Gate: ALunarPickup::Drop(GetWorld(), Pl, At, 0.0); ALunarPickup::Drop(GetWorld(), Pl, At, 0.0); break;
	case ENestPart::Hive: case ENestPart::Throne: Clear(); break;
	default: break;
	}
}

// Úl (nebo Trůn) padl: celé hnízdo se rozpadne, pavučina zmizí, vypadne chitin a vyplatí se odměna
void ALunarNest::Clear()
{
	if (bCleared) { return; }
	bCleared = true;
	for (int32 I = 0; I < PartsArr.Num(); ++I) { if (PartsArr[I].Die <= -100.f && PartsArr[I].M) { PartsArr[I].Die = -FMath::FRandRange(0.2f, 2.2f); PartsArr[I].HP = 0.f; } } // postupně, ne všechno naráz
	ALunarPlanet* Pl = Planet.Get();
	ALunarPickup::DropChitin(GetWorld(), Pl, Center(), LunarNests::ChitinReward[Tier]);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->AddCredits(LunarNests::CreditReward[Tier]);
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Hnízdo vyčištěno (%s)! +%.0f kr a jádro s %d chitinu. Pavučina zmizela, prach pod ní jde vysát."), LunarNests::TierName[Tier], LunarNests::CreditReward[Tier], LunarNests::ChitinReward[Tier])), 8.f);
	}
	for (const TWeakObjectPtr<AEnemyUnit>& G : Guards) { if (G.IsValid()) { G->Retreat(); } }
	UE_LOG(LogTemp, Display, TEXT("Lunar: nest cleared tier %d"), Tier);
	OnNestCleared(Tier);
}

void ALunarNest::OnPartDestroyed_Implementation(ENestPart Part, FVector Location)
{
	const bool bBig = Part == ENestPart::Hive || Part == ENestPart::Throne;
	PartFx(Location, bBig ? 3.f : Part == ENestPart::Spire ? 2.f : 1.f);
	PlayNestSound(bBig ? TEXT("SFX_NestCollapse") : TEXT("SFX_NestHit"), Location, bBig ? 1.f : 0.8f);
}

void ALunarNest::OnNestAlerted_Implementation(int32 InTier)
{
	PlayNestSound(TEXT("SFX_NestRoar"), Center(), 0.6f + 0.15f * InTier);
}

void ALunarNest::OnNestCleared_Implementation(int32 InTier)
{
	LunarAudio::Play2D(this, TEXT("SFX_ZoneDone"), 0.9f);
}

void ALunarNest::PartFx(FVector At, float Scale)
{
	LunarFx::Burst(GetWorld(), At, FLinearColor(0.04f, 0.035f, 0.05f), FMath::RoundToInt(6.f * Scale));   // krunýř
	LunarFx::Burst(GetWorld(), At, FLinearColor(4.f, 2.2f, 0.4f), FMath::RoundToInt(3.f * Scale));        // světélkování
	LunarFx::Burst(GetWorld(), At, FLinearColor(0.85f, 0.85f, 0.9f), FMath::RoundToInt(3.f * Scale));     // pavučina
}

void ALunarNest::PlayNestSound(FName Sound, FVector At, float Volume)
{
	LunarAudio::PlayAt(this, *Sound.ToString(), At, Volume, 6000.f);
}

void ALunarNest::SpawnBrood(const FVector& At, int32 Count)
{
	for (int32 K = 0; K < Count; ++K) { SpawnGuard(At + FMath::VRand() * 150.f, false, true); }
}

void ALunarNest::SpawnGuard(const FVector& At, bool bQueen, bool bForceJumper)
{
	ADayNightDirector* DN = NestDirector(GetWorld());
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const int32 Day = Eco ? Eco->GetDay() : 1;
	ALunarPlanet* Pl = Planet.Get();
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(At, FRotator::ZeroRotator, P);
	if (!E) { return; }
	const bool bJumper = !bQueen && (bForceJumper || FMath::FRand() < 0.25f + 0.08f * Tier); // čím větší hnízdo, tím víc skákačů
	const float Hp = bQueen ? LunarBalance::Queen : bJumper ? LunarBalance::Jumper : LunarBalance::Guard(Day, Tier);
	E->Init(DN, Pl->PoleTop(), Hp, bQueen ? 200.f : LunarWaves::EnemySpeed(Day) * (bJumper ? 2.6f : 1.1f), bQueen ? 500.0 : (bJumper ? 2.0 : 3.0) + Tier);
	E->InitSpider(Pl, bQueen ? ESpiderKind::Queen : bJumper ? ESpiderKind::Jumper : ESpiderKind::Spider);
	E->InitGuard(this, bQueen);
	if (bQueen) { Queen = E; } else { Guards.Add(E); }
	LunarFx::Burst(GetWorld(), At, FLinearColor(1.6f, 0.9f, 0.2f), 8);
	LunarAudio::PlayAt(this, TEXT("SFX_Hatch"), At, 0.9f, 3000.f);
}

void ALunarNest::GuardDied(AEnemyUnit* E, bool bQ)
{
	if (!bQ) { return; }
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->bQueenSlain = true;
		Eco->AddCredits(8000.0);
		Eco->ShowMessage(FText::FromString(TEXT("Pavoučí královna padla! Trůn bez ní nemá kdo bránit. (+8 000 kr)")), 8.f);
		FTimerHandle Hb; // královna se zpovídala Bellwetherovi: daleko za obzorem zazvoní zvon
		GetWorld()->GetTimerManager().SetTimer(Hb, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			LunarAudio::Play2D(this, TEXT("SFX_Bell"), 0.7f, 0.8f);
			if (ULunarEconomySubsystem* E2 = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E2->ShowMessage(FText::FromString(TEXT("Někde daleko zazvonil zvon.")), 5.f); }
		}), 6.f, false);
	}
	ALunarPickup::DropChitin(GetWorld(), Planet.Get(), E->GetActorLocation(), 40);
	for (const TWeakObjectPtr<AEnemyUnit>& G : Guards) // snůška zemře s královnou
	{
		if (AEnemyUnit* J = G.Get(); J && J != E && J->GetKind() == ESpiderKind::Jumper) { J->TakeHit(1e6f); }
	}
	ALunarHUD::Achieve(2);
}

void ALunarNest::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	const double ToMe = Me ? FVector::Dist(Me->GetActorLocation(), Center()) : 1e9;
	TickShots(Dt);
	// rozpad staveb (po zásahu nebo po vyčištění hnízda): zmenší se a zapadnou do země
	for (FPart& P : PartsArr)
	{
		if (P.Die <= -100.f || !P.M) { continue; }
		if (P.Die < 0.f) { P.Die += Dt; if (P.Die >= 0.f) { P.Die = 0.f; LunarFx::Burst(GetWorld(), P.Pos + P.Up * 60.0, FLinearColor(0.85f, 0.85f, 0.9f), 3); } continue; }
		P.Die += Dt;
		const float K = FMath::Clamp(P.Die / 0.9f, 0.f, 1.f);
		P.M->SetWorldLocation(P.Pos - P.Up * (K * K * 250.0 * P.Scale));
		P.M->SetWorldScale3D(FVector(P.Scale * (1.f - 0.6f * K), P.Scale * (1.f - 0.6f * K), P.Scale * (1.f - 0.85f * K)));
		if (K >= 1.f) { P.M->DestroyComponent(); P.M = nullptr; }
	}
	if (bCleared) { return; }
	// poplach: hráč došel do dosahu (totemy ho vidí dál)
	if (Me && ToMe < AggroRadius()) { AlertT = 8.f; }
	AlertT -= Dt;
	const bool bAlert = AlertT > 0.f;
	if (bAlert && !bWasAlerted)
	{
		OnNestAlerted(Tier);
		if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Hnízdo tě zpozorovalo (%s)! Z líhní lezou stráže. Znič Úl (pravé tlačítko) a hnízdo padne."), LunarNests::TierName[Tier])), 5.f); }
	}
	bWasAlerted = bAlert;
	Guards.RemoveAll([](const TWeakObjectPtr<AEnemyUnit>& G) { return !G.IsValid(); });
	if (bAlert) // líhně líhnou stráže (bez líhní už žádné nové)
	{
		int32 Eggs = 0;
		for (const FPart& P : PartsArr) { Eggs += P.Kind == ENestPart::Eggs && P.HP > 0.f ? 1 : 0; }
		HatchT -= Dt;
		const int32 Cap = 2 + 2 * Tier;
		if (Eggs > 0 && HatchT <= 0.f && Guards.Num() < Cap)
		{
			HatchT = 7.f / Eggs;
			TArray<int32> Ids;
			for (int32 I = 0; I < PartsArr.Num(); ++I) { if (PartsArr[I].Kind == ENestPart::Eggs && PartsArr[I].HP > 0.f) { Ids.Add(I); } }
			SpawnGuard(PartsArr[Ids[FMath::RandRange(0, Ids.Num() - 1)]].Pos + PartsArr[0].Up * 80.0, false);
		}
		ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		if (Tier >= 4 && !Queen.IsValid() && Eco && !Eco->bQueenSlain) { SpawnGuard(Center() + Dir * 200.0 + T1 * 1500.0, true); } // královna vyleze z trůnu
		FarT = 0.f;
	}
	else if ((FarT += Dt) > 25.f) // hráč odešel: stráže zalezou zpátky
	{
		for (const TWeakObjectPtr<AEnemyUnit>& G : Guards) { if (G.IsValid() && (!Me || FVector::Dist(G->GetActorLocation(), Me->GetActorLocation()) > 4000.0)) { G->Destroy(); } }
		FarT = 0.f;
	}
	TickSpires(Dt, Me);
	if (ToMe > 9000.0) { return; } // animace jen nablízku
	for (int32 I = 0; I < PartsArr.Num(); ++I) // dýchání, houpání kokonů, totemy sledují hráče, záblesk po zásahu
	{
		FPart& P = PartsArr[I];
		if (!P.M || P.Die > -100.f) { continue; }
		P.Flash -= Dt;
		if (P.Flash > -0.1f) { LunarVisual::HitFlash(P.M, P.Flash > 0.f); } // rudý záblesk po zásahu
		const float Swell = P.Flash > 0.f ? 1.06f : 1.f;
		switch (P.Kind)
		{
		case ENestPart::Hive: case ENestPart::Throne: case ENestPart::Eggs:
		{
			const float B = 1.f + (P.Kind == ENestPart::Eggs ? 0.03f : 0.015f) * FMath::Sin(Clock * (bAlert ? 3.2f : 1.4f) + P.Phase);
			P.M->SetWorldScale3D(FVector(P.Scale * Swell * B, P.Scale * Swell * B, P.Scale * Swell * (2.f - B)));
			break;
		}
		case ENestPart::Cocoon:
			P.M->SetWorldRotation(P.Rot * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(2.5f * FMath::Sin(Clock * 0.9f + P.Phase))));
			if (P.Flash > -0.2f) { P.M->SetWorldScale3D(FVector(P.Scale * Swell)); }
			break;
		case ENestPart::Totem:
			if (Me && bAlert) // hlava s očima se natočí za hráčem
			{
				FVector To = Me->GetActorLocation() - P.Pos; To -= P.Up * FVector::DotProduct(To, P.Up);
				const FQuat Want = FRotationMatrix::MakeFromXZ(To.GetSafeNormal(), P.Up).ToQuat();
				P.Rot = FQuat::Slerp(P.Rot, Want, FMath::Min(1.f, Dt * 2.f));
				P.M->SetWorldRotation(P.Rot);
			}
			if (P.Flash > -0.2f) { P.M->SetWorldScale3D(FVector(P.Scale * Swell)); }
			break;
		default:
			if (P.Flash > -0.2f && P.Max > 0.f) { P.M->SetWorldScale3D(FVector(P.Scale * Swell)); }
			break;
		}
	}
}

// Snovací věže: plivou pavučinu na hráče (zpomalí ho a zalepí) a na naše věže v dosahu (koušou je)
void ALunarNest::TickSpires(float Dt, APawn* Me)
{
	for (int32 I = 0; I < PartsArr.Num(); ++I)
	{
		FPart& P = PartsArr[I];
		if (P.Kind != ENestPart::Spire || P.HP <= 0.f || !P.M) { continue; }
		P.Cool -= Dt;
		if (P.Cool > 0.f) { continue; }
		const FVector Mouth = FTransform(P.Rot, P.Pos, FVector(P.Scale)).TransformPosition(SpireMouth);
		AActor* Tgt = nullptr; FVector TgtPos = FVector::ZeroVector, TgtVel = FVector::ZeroVector;
		if (Me && IsAlerted() && FVector::Dist(Me->GetActorLocation(), Mouth) < 3000.0) { Tgt = Me; TgtPos = Me->GetActorLocation(); TgtVel = Me->GetVelocity(); }
		else
		{
			double BD = 2800.0;
			for (ALunarTower* T : TActorRange<ALunarTower>(GetWorld())) { const double D = FVector::Dist(T->GetActorLocation(), Mouth); if (!T->IsGhost() && !T->IsDisabled() && D < BD) { BD = D; Tgt = T; TgtPos = T->GetActorLocation() + T->GetActorUpVector() * 120.0; } }
		}
		if (!Tgt) { P.Cool = 0.5f; continue; }
		P.Cool = 2.6f;
		const float Tf = FMath::Max(static_cast<float>(FVector::Dist(Mouth, TgtPos)) / 1800.f, 0.15f);
		FShot S;
		S.Pos = Mouth; S.Vel = (TgtPos + TgtVel * Tf - Mouth) / Tf; S.Target = Tgt;
		S.Ball = NewObject<UStaticMeshComponent>(this);
		S.Ball->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		S.Ball->SetupAttachment(RootComponent);
		S.Ball->SetUsingAbsoluteLocation(true); S.Ball->SetUsingAbsoluteScale(true);
		S.Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision); S.Ball->SetCastShadow(false);
		S.Ball->RegisterComponent();
		S.Ball->SetWorldLocation(Mouth); S.Ball->SetWorldScale3D(FVector(0.45f));
		LunarVisual::Tint(S.Ball, FLinearColor(0.9f, 0.92f, 1.f), 1.5f);
		Shots.Add(S);
		P.Flash = 0.12f;
		LunarAudio::PlayAt(this, TEXT("SFX_Web"), Mouth, 1.f, 4000.f);
	}
}

void ALunarNest::TickShots(float Dt)
{
	for (int32 I = Shots.Num() - 1; I >= 0; --I)
	{
		FShot& S = Shots[I];
		S.T += Dt; S.Pos += S.Vel * Dt;
		if (S.Ball) { S.Ball->SetWorldLocation(S.Pos); }
		AActor* Tgt = S.Target.Get();
		bool bDone = S.T > 2.2f;
		if (Tgt && FVector::Dist(Tgt->GetActorLocation() + (Cast<ALunarTower>(Tgt) ? Tgt->GetActorUpVector() * 120.0 : FVector::ZeroVector), S.Pos) < 170.0)
		{
			if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Tgt)) { Ch->Webbed(3.5f); }
			else if (ALunarTower* T = Cast<ALunarTower>(Tgt)) { T->Bite(12.f + 4.f * Tier); }
			bDone = true;
		}
		if (bDone)
		{
			LunarFx::Burst(GetWorld(), S.Pos, FLinearColor(0.9f, 0.9f, 0.95f), 6);
			if (S.Ball) { S.Ball->DestroyComponent(); }
			Shots.RemoveAt(I);
		}
	}
}

// ---------- konzole a test ----------
// lunar.nests: seznam hnízd; lunar.nest goto <úroveň>: hráč k nejbližšímu hnízdu té úrovně; lunar.nest clear: vyčistí nejbližší;
// lunar.nest grow: úsvitové růst a rozpínání hned
static FAutoConsoleCommandWithWorldAndArgs GNestCmd(TEXT("lunar.nest"), TEXT("lunar.nest list | goto <tier> | clear | grow | regen"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarPlanet* Pl = NestPlanet(W);
		APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
		const FString Op = A.Num() ? A[0] : TEXT("list");
		if (!Pl) { return; }
		if (Op == TEXT("list")) { for (ALunarNest* N : TActorRange<ALunarNest>(W)) { UE_LOG(LogTemp, Display, TEXT("Lunar: nest %s %.0f m cleared=%d %s"), LunarNests::TierName[N->Tier], Theta(N->Dir) * Pl->Radius / 100.0, N->bCleared, *N->TitleText()); } }
		else if (Op == TEXT("goto") && Me)
		{
			ALunarNest* N = ALunarNest::NearestTo(W, Me->GetActorLocation(), A.Num() > 1 ? FCString::Atoi(*A[1]) : 1);
			if (!N) { return; }
			const FVector D = (N->Dir * Pl->Radius + FVector::CrossProduct(N->Dir, FVector::UpVector).GetSafeNormal() * (LunarNests::WebRadius[N->Tier] + 2600.0)).GetSafeNormal();
			Me->SetActorLocation(Pl->SurfacePoint(D) + D * 150.0);
		}
		else if (Op == TEXT("clear") && Me) { if (ALunarNest* N = ALunarNest::NearestTo(W, Me->GetActorLocation())) { for (int32 I = 0; I < N->PartNum(); ++I) { if (N->PartKind(I) == ENestPart::Hive || N->PartKind(I) == ENestPart::Throne) { N->HitPart(I, 1e6f); } } } }
		else if (Op == TEXT("grow")) { const ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>(); UE_LOG(LogTemp, Display, TEXT("Lunar: nest grow: %s"), *ALunarNest::DawnGrowth(W, Eco ? Eco->GetDay() + 10 : 10)); }
		else if (Op == TEXT("regen")) { ALunarNest::Generate(W, Pl, FMath::Rand()); }
	}));

// lunar.nesttest [shot]: kamera obletí hnízda všech úrovní (snímky), pak test boje: hráč u doupěte (poplach, stráže, pavučina),
// zničení líhně a úlu, kontrola zapředení a odměn.
static FAutoConsoleCommandWithWorldAndArgs GNestTest(TEXT("lunar.nesttest"), TEXT("Headless test of spider nests"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2;
		static int32 N = 0;
		static bool bShot = false;
		static TWeakObjectPtr<ALunarNest> Fight;
		static TWeakObjectPtr<ACameraActor> Cam;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = NestPlanet(W);
			APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest missing planet/player")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			int32 Cnt[5] = { 0, 0, 0, 0, 0 };
			for (ALunarNest* Ne : TActorRange<ALunarNest>(W)) { ++Cnt[Ne->Tier]; }
			UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest nests T1=%d T2=%d T3=%d T4=%d webbedAtBase=%d"), Cnt[1], Cnt[2], Cnt[3], Cnt[4], ALunarNest::IsWebbed(W, Pl->PoleTop()));
			Cam = W->SpawnActor<ACameraActor>(Pl->PoleTop(), FRotator::ZeroRotator);
			if (ADayNightDirector* DN = NestDirector(W)) { DN->StartTwilight(); } // soumrak: tma, hnízda svítí
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, Me, Eco]()
			{
				++N;
				// 1-4: snímky hnízd úrovně 1-4 z nadhledu, při zemi a v noci
				if (N >= 1 && N <= 8)
				{
					const int32 T = (N + 1) / 2;
					ALunarNest* Ne = nullptr;
					for (ALunarNest* X : TActorRange<ALunarNest>(W)) { if (X->Tier == T && !X->bCleared) { Ne = X; break; } }
					if (Ne && Cam.IsValid())
					{
						const FVector Side = FVector::CrossProduct(Ne->Dir, FVector::UpVector).GetSafeNormal();
						const double Far = LunarNests::WebRadius[T] * (N % 2 ? 2.1 : 1.35) + (T >= 4 ? 800.0 : 0.0);
						const FVector Eye = Pl->SurfacePoint((Ne->Center() + Side * Far - Pl->Center()).GetSafeNormal()) + Ne->Dir * (N % 2 ? Far * 0.6 : 420.0 + 120.0 * T);
						Cam->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Ne->Center() + Ne->Dir * (T >= 4 ? 500.0 : 200.0) - Eye, (Eye - Pl->Center()).GetSafeNormal()).Rotator()); // horizont vodorovně
						W->GetFirstPlayerController()->SetViewTargetWithBlend(Cam.Get(), 0.f);
						Me->SetActorLocation(Ne->Center() + Side * (Far + 9000.0) + Ne->Dir * 200.0); // hráč daleko (bez poplachu)
						UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest view tier %d: %s"), T, *Ne->TitleText());
					}
					static FTimerHandle Hs; // snímek až po chvíli (bez rozmazání pohybem a vyhlazování z předchozího záběru)
					if (bShot) { const int32 Shot = N; W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([Shot]() { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/nest_%d.png"), Shot), false, false); }), 1.1f, false); }
				}
				if (N == 9) // boj: hráč u doupěte (úroveň 2)
				{
					ALunarNest* Ne = nullptr;
					for (ALunarNest* X : TActorRange<ALunarNest>(W)) { if (X->Tier == 2 && !X->bCleared) { Ne = X; break; } }
					Fight = Ne;
					if (Ne && Cam.IsValid())
					{
						const FVector Side = FVector::CrossProduct(Ne->Dir, FVector::UpVector).GetSafeNormal();
						Me->SetActorLocation(Ne->Center() + Side * (LunarNests::WebRadius[2] + 400.0) + Ne->Dir * 150.0);
						const FVector Eye = Ne->Center() + Side * (LunarNests::WebRadius[2] + 1300.0) + Ne->Dir * 700.0;
						Cam->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Ne->Center() + Ne->Dir * 150.0 - Eye, (Eye - Pl->Center()).GetSafeNormal()).Rotator());
						UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest fight start webbedAtCenter=%d webbedOutside=%d aggro=%.0f"), ALunarNest::IsWebbed(W, Ne->Center()), ALunarNest::IsWebbed(W, Ne->Center() + Side * 9000.0), Ne->AggroRadius());
					}
				}
				if (ALunarNest* Ne = Fight.Get(); Ne && N >= 10)
				{
					int32 G = 0; for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { ++G; }
					const AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
					UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest t=%d alert=%d spiders=%d %s webbedT=%.1f credits=%.0f chitinPickups=%d"), N, Ne->IsAlerted(), G, *Ne->TitleText(), Ch ? Ch->WebLeft() : 0.f, Eco->GetCredits(), [W]() { int32 C = 0; for (ALunarPickup* P : TActorRange<ALunarPickup>(W)) { ++C; } return C; }());
					if (N == 14) { for (int32 I = 0; I < Ne->PartNum(); ++I) { if (Ne->PartKind(I) == ENestPart::Eggs || Ne->PartKind(I) == ENestPart::Cocoon) { while (Ne->PartAlive(I) && !Ne->HitPart(I, 20.f)) {} } } UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest eggs and cocoons down: %s"), *Ne->TitleText()); }
					if (N == 18) { for (int32 I = 0; I < Ne->PartNum(); ++I) { if (Ne->PartKind(I) == ENestPart::Hive) { int32 Shots = 0; while (Ne->PartAlive(I)) { Ne->HitPart(I, 20.f); ++Shots; } UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest hive down after %d blaster shots, cleared=%d webbed=%d"), Shots, Ne->bCleared, ALunarNest::IsWebbed(W, Ne->Center())); } } }
					if (bShot && (N == 13 || N == 19 || N == 21)) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/nest_fight_%d.png"), N), false, false); }
				}
				if (N == 23) { UE_LOG(LogTemp, Display, TEXT("Lunar: nesttest growth: %s"), *ALunarNest::DawnGrowth(W, 20)); }
				if (N > 24) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 1.5f, true);
		}), 7.f, false);
	}));
