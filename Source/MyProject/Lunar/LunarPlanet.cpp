#include "Lunar/LunarPlanet.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "MyProjectCharacter.h"

namespace
{
	// stěna: normála, osa u, osa v (krychle kolem počátku, bod = n + a*u + b*v, a,b v <-1,1>)
	struct FFace { FVector N, U, V; };
	const FFace Faces[6] = {
		{ FVector(1, 0, 0), FVector(0, 1, 0), FVector(0, 0, 1) },
		{ FVector(-1, 0, 0), FVector(0, -1, 0), FVector(0, 0, 1) },
		{ FVector(0, 1, 0), FVector(-1, 0, 0), FVector(0, 0, 1) },
		{ FVector(0, -1, 0), FVector(1, 0, 0), FVector(0, 0, 1) },
		{ FVector(0, 0, 1), FVector(0, 1, 0), FVector(-1, 0, 0) },
		{ FVector(0, 0, -1), FVector(0, 1, 0), FVector(1, 0, 0) },
	};
	// s v <-1,1> (rovnoměrně po políčkách) -> souřadnice na krychli; tangens vyrovnává velikost políček
	double ToCube(double S) { return FMath::Tan(S * UE_DOUBLE_PI / 4.0); }
	double FromCube(double A) { return FMath::Atan(A) * 4.0 / UE_DOUBLE_PI; }
	FVector DirOf(int32 Face, double S1, double S2)
	{
		const FFace& F = Faces[Face];
		return (F.N + ToCube(S1) * F.U + ToCube(S2) * F.V).GetSafeNormal();
	}
}

ALunarPlanet::ALunarPlanet()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Surface"));
	RootComponent = Mesh;
	Mesh->bUseComplexAsSimpleCollision = true;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

double ALunarPlanet::SurfaceRadius(const FVector& Dir) const
{
	const double Th0 = 25.0 * 100.0 / Radius, Th1 = 2.2 * Th0; // plochá plošina ~25 m, přechod do koule
	const double Th = FMath::Acos(FMath::Clamp(Dir.Z, -1.0, 1.0));
	if (Th >= Th1) { return Radius; }
	const double Flat = Radius / FMath::Cos(Th);
	if (Th <= Th0) { return Flat; }
	return FMath::Lerp(Flat, Radius, FMath::SmoothStep(0.0, 1.0, (Th - Th0) / (Th1 - Th0)));
}

FVector ALunarPlanet::CellDir(int32 Face, int32 I, int32 J) const
{
	return DirOf(Face, (I + 0.5) / N * 2.0 - 1.0, (J + 0.5) / N * 2.0 - 1.0);
}

bool ALunarPlanet::DirToCell(const FVector& Dir, int32& Face, int32& I, int32& J) const
{
	if (N <= 0 || Dir.IsNearlyZero()) { return false; }
	const FVector A(FMath::Abs(Dir.X), FMath::Abs(Dir.Y), FMath::Abs(Dir.Z));
	Face = (A.X >= A.Y && A.X >= A.Z) ? (Dir.X > 0 ? 0 : 1) : (A.Y >= A.Z) ? (Dir.Y > 0 ? 2 : 3) : (Dir.Z > 0 ? 4 : 5);
	const FFace& F = Faces[Face];
	const double Major = FVector::DotProduct(Dir, F.N);
	const double S1 = FromCube(FVector::DotProduct(Dir, F.U) / Major), S2 = FromCube(FVector::DotProduct(Dir, F.V) / Major);
	I = FMath::Clamp(FMath::FloorToInt((S1 + 1.0) * 0.5 * N), 0, N - 1);
	J = FMath::Clamp(FMath::FloorToInt((S2 + 1.0) * 0.5 * N), 0, N - 1);
	return true;
}

void ALunarPlanet::BeginPlay()
{
	Super::BeginPlay();
	N = FMath::Max(TilesPerFace * 8, FMath::RoundToInt(UE_DOUBLE_PI * Radius * 0.5 / 50.0)); // políčko ~ 50 cm, aby byly vidět stopy po vysavači
	N = (N / TilesPerFace) * TilesPerFace;
	TileCells = N / TilesPerFace;
	Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MoonDust.M_MoonDust"));
	if (!Mat) { Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial")); } // záloha, než se materiál vytvoří (Tools/make_moon_material.py)
	Mesh->SetCastShadow(false); // obrovský povrch přetěžuje virtuální stínové mapy
	BuildDust();
	BuildMesh();
	UE_LOG(LogTemp, Display, TEXT("Lunar: planet R=%.0f N=%d cells=%d total dust=%.0f"), Radius, N, 6 * N * N, TotalUnits * DustPerUnit);
}

void ALunarPlanet::BuildDust()
{
	Cells.SetNumUninitialized(6 * N * N);
	TotalUnits = 0;
	const FVector Off(Seed * 0.37, Seed * 0.11, Seed * 0.73);
	for (int32 F = 0; F < 6; ++F)
	{
		for (int32 J = 0; J < N; ++J)
		{
			for (int32 I = 0; I < N; ++I)
			{
				const FVector D = CellDir(F, I, J);
				const float Nz = 0.65f * FMath::PerlinNoise3D(D * 4.f + Off) + 0.35f * FMath::PerlinNoise3D(D * 13.f + Off); // -1..1
				const bool bPlatform = D.Z > FMath::Cos(25.0 * 100.0 / Radius * 1.1);
				const uint8 V = bPlatform ? 0 : static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(170.f + 85.f * Nz), 40, 255));
				Cells[(F * N + J) * N + I] = V;
				TotalUnits += V;
			}
		}
	}
	RemainingUnits = TotalUnits;
}

FColor ALunarPlanet::ColorOf(int32 Face, int32 I, int32 J) const
{
	{
		// plošina základny: modrošedá dlažba a oranžový okraj, aby bylo jasné, kde se nevysává
		const double Th = FMath::Acos(FMath::Clamp(CellDir(Face, I, J).Z, -1.0, 1.0)), Edge = 25.0 * 100.0 / Radius * 1.1;
		if (Th < Edge) { return (Th > Edge - 150.0 / Radius ? FLinearColor(0.95f, 0.45f, 0.05f) : FLinearColor(0.30f, 0.36f, 0.44f)).ToFColor(false); }
		if (Th < Edge + 100.0 / Radius) { return FLinearColor(0.95f, 0.45f, 0.05f).ToFColor(false); }
	}
	const float U = Cells[(Face * N + J) * N + I] / 255.f; // 0 čistý regolit .. 1 hodně prachu
	const FLinearColor Clean(0.22f, 0.22f, 0.25f), Dusty(0.72f, 0.70f, 0.67f);
	const float Var = 0.94f + 0.06f * static_cast<float>(HashCombine(GetTypeHash(Face), HashCombine(GetTypeHash(I), GetTypeHash(J))) & 255) / 255.f; // drobná proměnlivost, ať to není plechové
	return (Var * FLinearColor::LerpUsingHSV(Clean, Dusty, FMath::Clamp(U * 1.4f - 0.2f, 0.f, 1.f))).ToFColor(false); // lineárně: materiál čte barvu vrcholu přímo
}

void ALunarPlanet::Recolor(FTile& T)
{
	const int32 V = TileCells + 1;
	for (int32 Y = 0; Y < V; ++Y)
	{
		for (int32 X = 0; X < V; ++X)
		{
			const int32 Ci = FMath::Min(T.I0 + X, N - 1), Cj = FMath::Min(T.J0 + Y, N - 1);
			T.Col[Y * V + X] = ColorOf(T.Face, Ci, Cj);
			const FVector& D = T.Dir[Y * V + X];
			T.V[Y * V + X] = D * (SurfaceRadius(D) + DustDepth * Cells[(T.Face * N + Cj) * N + Ci] / 255.0);
		}
	}
	// normály z výšky povrchu, aby byly vidět hrany vrstvy prachu
	for (int32 Y = 0; Y < V; ++Y)
	{
		for (int32 X = 0; X < V; ++X)
		{
			const int32 Xm = FMath::Max(X - 1, 0), Xp = FMath::Min(X + 1, V - 1), Ym = FMath::Max(Y - 1, 0), Yp = FMath::Min(Y + 1, V - 1);
			FVector Nn = FVector::CrossProduct(T.V[Y * V + Xp] - T.V[Y * V + Xm], T.V[Yp * V + X] - T.V[Ym * V + X]).GetSafeNormal();
			if (FVector::DotProduct(Nn, T.Dir[Y * V + X]) < 0.0) { Nn = -Nn; }
			T.Nrm[Y * V + X] = Nn.IsNearlyZero() ? T.Dir[Y * V + X] : Nn;
		}
	}
}

void ALunarPlanet::BuildMesh()
{
	// vizuální dlaždice: vrchol v rozích políček, barva podle prachu
	Tiles.Reset();
	int32 Section = 0;
	const int32 V = TileCells + 1;
	for (int32 F = 0; F < 6; ++F)
	{
		for (int32 TJ = 0; TJ < TilesPerFace; ++TJ)
		{
			for (int32 TI = 0; TI < TilesPerFace; ++TI)
			{
				FTile& T = Tiles.AddDefaulted_GetRef();
				T.Face = F; T.I0 = TI * TileCells; T.J0 = TJ * TileCells;
				for (int32 Y = 0; Y < V; ++Y)
				{
					for (int32 X = 0; X < V; ++X)
					{
						const FVector D = DirOf(F, (T.I0 + X) / double(N) * 2.0 - 1.0, (T.J0 + Y) / double(N) * 2.0 - 1.0);
						T.V.Add(D * SurfaceRadius(D));
						T.Dir.Add(D);
						T.Nrm.Add(D);
					}
				}
				T.Col.SetNum(V * V);
				Recolor(T);
				// pořadí vrcholů: standardní vektorový součin musí mířit ven
				const bool bFlip = FVector::DotProduct(FVector::CrossProduct(T.V[1] - T.V[0], T.V[V] - T.V[0]), T.V[0]) > 0.0;
				for (int32 Y = 0; Y < TileCells; ++Y)
				{
					for (int32 X = 0; X < TileCells; ++X)
					{
						const int32 A = Y * V + X, B = A + 1, C = A + V, D = C + 1;
						if (!bFlip) { T.Tri.Append({ A, B, C, B, D, C }); } else { T.Tri.Append({ A, C, B, B, C, D }); }
					}
				}
				Mesh->CreateMeshSection(Section, T.V, T.Tri, T.Nrm, TArray<FVector2D>(), T.Col, TArray<FProcMeshTangent>(), false);
				if (Mat) { Mesh->SetMaterial(Section, Mat); }
				++Section;
			}
		}
	}
	// hrubá kolizní síť (neviditelná): 6 stěn po 40 x 40 čtverců, ~1 cm chyba od koule
	const int32 C = 40, W = C + 1;
	TArray<FVector> CV, CN; TArray<int32> CT;
	for (int32 F = 0; F < 6; ++F)
	{
		const int32 Base = CV.Num();
		for (int32 Y = 0; Y < W; ++Y) { for (int32 X = 0; X < W; ++X) { const FVector D = DirOf(F, X / double(C) * 2.0 - 1.0, Y / double(C) * 2.0 - 1.0); CV.Add(D * SurfaceRadius(D)); CN.Add(D); } }
		const bool bFlip = FVector::DotProduct(FVector::CrossProduct(CV[Base + 1] - CV[Base], CV[Base + W] - CV[Base]), CV[Base]) > 0.0;
		for (int32 Y = 0; Y < C; ++Y)
		{
			for (int32 X = 0; X < C; ++X)
			{
				const int32 A = Base + Y * W + X, B = A + 1, Cc = A + W, D = Cc + 1;
				if (!bFlip) { CT.Append({ A, B, Cc, B, D, Cc }); } else { CT.Append({ A, Cc, B, B, Cc, D }); }
			}
		}
	}
	CollisionSection = Section;
	Mesh->CreateMeshSection(CollisionSection, CV, CT, CN, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
	Mesh->SetMeshSectionVisible(CollisionSection, false);
}

void ALunarPlanet::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 K = 0; K < 6 && Dirty.Num() > 0; ++K) // nejvýš 6 dlaždic za snímek
	{
		const int32 Idx = Dirty.Pop(EAllowShrinking::No);
		FTile& T = Tiles[Idx];
		Recolor(T);
		Mesh->UpdateMeshSection(Idx, T.V, T.Nrm, TArray<FVector2D>(), T.Col, TArray<FProcMeshTangent>());
	}
}

bool ALunarPlanet::VacuumAtView(const FVector& ViewLoc, const FVector& ViewDir, double Amount, double& Got, FVector& Point)
{
	Got = 0.0;
	if (N <= 0 || RemainingUnits <= 0) { return false; }
	// paprsek: krokování po 10 cm do 450 cm, první bod pod povrchem (vč. ploché plošiny)
	const FVector D = ViewDir.GetSafeNormal();
	double T = -1.0;
	for (double S = 0.0; S <= 450.0; S += 10.0)
	{
		const FVector Rel = ViewLoc + D * S - Center();
		if (Rel.Size() <= SurfaceRadius(Rel.GetSafeNormal()) + 2.0) { T = S; break; }
	}
	if (T < 0.0) { return false; }
	Point = ViewLoc + D * T;
	// kruhový štětec ~ 90 cm: střed, kruh 40 cm a kruh 80 cm (nejbližší políčka se vyprázdní první)
	const FVector Nrm = (Point - Center()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(Nrm, FVector::UpVector); if (T1.IsNearlyZero()) { T1 = FVector::ForwardVector; }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Nrm, T1);
	TArray<int32, TInlineAllocator<24>> Hit;
	for (int32 K = 0; K < 17; ++K)
	{
		const double Rad = K == 0 ? 0.0 : (K <= 8 ? 40.0 : 80.0), Ang = (K - 1) * UE_DOUBLE_PI / 4.0 + (K > 8 ? UE_DOUBLE_PI / 8.0 : 0.0);
		const FVector P = (Point - Center()) + (T1 * FMath::Cos(Ang) + T2 * FMath::Sin(Ang)) * Rad;
		int32 F, I, J;
		if (DirToCell(P.GetSafeNormal(), F, I, J)) { Hit.AddUnique((F * N + J) * N + I); }
	}
	double Want = Amount / DustPerUnit + Carry;
	for (const int32 C : Hit)
	{
		if (Want < 1.0) { break; }
		const int32 Take = FMath::Min(static_cast<int32>(Want), static_cast<int32>(Cells[C]));
		if (Take <= 0) { continue; }
		Cells[C] -= Take; RemainingUnits -= Take; Want -= Take; Got += Take * DustPerUnit;
		const int32 F = C / (N * N), J = (C / N) % N, I = C % N;
		for (int32 Di = 0; Di < 2; ++Di) { for (int32 Dj = 0; Dj < 2; ++Dj) { Dirty.AddUnique(TileIndex(F, FMath::Max(I - Di, 0), FMath::Max(J - Dj, 0))); } } // sdílené vrcholy leží i v sousedních dlaždicích
	}
	Carry = FMath::Min(Want, 1.0); // nevyužitý zlomek se přenese do příštího snímku
	return Got > 0.0;
}

// lunar.planettest: prototyp brány 1. Vytvoří planetu, postaví hráče na rovník čelem k severnímu pólu, vysaje kousek země a pak jde 40 s rychlostí 30 m/s
// přes pól a dál, každé 2 s zapíše výšku nad povrchem, zarovnání "nahoru" a zda stojí na zemi. Pak skončí.
static FAutoConsoleCommandWithWorld GPlanetTest(TEXT("lunar.planettest"), TEXT("Headless test of the planet prototype"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		ALunarPlanet* P = W->SpawnActor<ALunarPlanet>(FVector(0, 0, 200000), FRotator::ZeroRotator);
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W, P]()
		{
			AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			if (!C || !P) { UE_LOG(LogTemp, Display, TEXT("Lunar: planettest no pawn")); return; }
			C->EnterPlanet(P, FVector(1, 0, 0), FVector(0, 0, 1));
			C->GetCharacterMovement()->MaxWalkSpeed = 3000.f;
			UE_LOG(LogTemp, Display, TEXT("Lunar: planettest start"));
			static int32 Step = 0; static double Taken = 0.0;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, P, C]()
			{
				++Step;
				if (Step == 5) { C->PlanetLookDown(40.f); }
				if (Step >= 5 && Step < 25) // 2 s vysávání na místě
				{
					FVector Loc; FRotator Rot; UGameplayStatics::GetPlayerController(W, 0)->GetPlayerViewPoint(Loc, Rot);
					double Got = 0.0; FVector Pt;
					const double Before = P->GetRemainingDust();
					if (P->VacuumAtView(Loc, Rot.Vector(), 30.0 * 0.1, Got, Pt)) { Taken += Got; }
					if (Step == 24) { UE_LOG(LogTemp, Display, TEXT("Lunar: planettest vacuum taken=%.1f remaining %.1f -> %.1f cleaned=%.6f"), Taken, Before, P->GetRemainingDust(), P->GetCleanedFraction()); C->PlanetLookDown(0.f); }
				}
				if (Step >= 30) { C->PlanetWalk(1.f); }
				if (Step % 20 == 0)
				{
					const FVector Rel = C->GetActorLocation() - P->Center();
					UE_LOG(LogTemp, Display, TEXT("Lunar: planettest t=%.1f h=%.1f up.dot=%.4f ground=%d dir=%s"), Step * 0.1, Rel.Size() - P->Radius - 88.0,
						FVector::DotProduct(C->GetActorUpVector(), Rel.GetSafeNormal()), C->GetCharacterMovement()->IsMovingOnGround(), *Rel.GetSafeNormal().ToCompactString());
				}
				if (Step >= 450) { FPlatformMisc::RequestExit(false); }
			}), 0.1f, true);
		}), 4.f, false);
	}));

// lunar.planet: hráč se přesune na planetu (ručně hratelné). Planeta vznikne daleko od ploché arény.
static FAutoConsoleCommandWithWorld GPlanet(TEXT("lunar.planet"), TEXT("Spawn the planet and teleport the player onto it"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		ALunarPlanet* P = W->SpawnActor<ALunarPlanet>(FVector(0, 0, 200000), FRotator::ZeroRotator);
		if (AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0))) { C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0)); }
	}));
