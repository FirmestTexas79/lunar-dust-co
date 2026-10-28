#include "Lunar/LunarPlanet.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Async/ParallelFor.h"
#include "TextureResource.h"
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
	Mesh->SetCastShadow(false); // obrovský povrch přetěžuje virtuální stínové mapy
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
	N = FMath::Clamp(TexSize, 256, 4096);
	BuildDust();
	BuildMesh();
	for (int32 F = 0; F < 6; ++F) { Dirty[F] = FIntRect(N, N, -1, -1); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: planet R=%.0f texels/face=%d cell=%.1f cm total dust=%.0f kg"), Radius, N, Radius * UE_DOUBLE_PI * 0.5 / N, Total * KgPerCell);
}

// Prach = textura na každé stěně krychle: B,G,R,A = (pás/okraj plošiny, dlažba, odstín prachu, vrstva je/není). Skutečný stav hry je tahle pole.
void ALunarPlanet::BuildDust()
{
	const double Th0 = 25.0 * 100.0 / Radius, Edge = Th0 * 1.1, RingIn = 150.0 / Radius, RingOut = 100.0 / Radius;
	const FVector Off(Seed * 0.37, Seed * 0.11, Seed * 0.73);
	TArray<int32> RowSec; RowSec.Init(0, 6 * N * SectorsPerSide); // počty políček s prachem v řádku podle sloupce sektoru
	for (int32 F = 0; F < 6; ++F) { Pix[F].SetNumUninitialized(N * N); }
	ParallelFor(6 * N, [&](int32 Row)
	{
		const int32 F = Row / N, J = Row % N;
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = CellDir(F, I, J);
			const double Th = FMath::Acos(FMath::Clamp(D.Z, -1.0, 1.0));
			FColor& P = Pix[F][J * N + I];
			const float Nz = FMath::PerlinNoise3D(D * 60.f + Off) * 0.5f + 0.5f;                      // 0..1, hrubé skvrny
			const float Hash = static_cast<float>(HashCombine(GetTypeHash(I), GetTypeHash(J * 7 + F)) & 255) / 255.f; // drobné zrnění
			P.R = static_cast<uint8>(FMath::Clamp(175.f + 55.f * Nz + 20.f * Hash, 0.f, 255.f));
			P.G = Th < Edge ? 255 : 0;                                                                // dlažba pod základnou
			P.B = (Th < Edge && Th > Edge - RingIn) || (Th >= Edge && Th < Edge + RingOut) ? 255 : 0; // oranžový okraj
			P.A = Th < Edge ? 0 : 255;                                                                // na plošině není prach
			if (P.A > 0) { ++RowSec[Row * SectorsPerSide + I * SectorsPerSide / N]; }
		}
	});
	SectorTotal.Init(0, NumSectors); Total = 0;
	for (int32 Row = 0; Row < 6 * N; ++Row)
	{
		const int32 F = Row / N, J = Row % N;
		for (int32 Sx = 0; Sx < SectorsPerSide; ++Sx) { const int32 C = RowSec[Row * SectorsPerSide + Sx]; SectorTotal[(F * SectorsPerSide + J * SectorsPerSide / N) * SectorsPerSide + Sx] += C; Total += C; }
	}
	Remaining = Total;
	SectorRemain = SectorTotal;
}

void ALunarPlanet::BuildMesh()
{
	// hrubá síť 96 x 96 na stěnu: spodní vrstva (kolize) a o DustThickness výš vrstva prachu; detail je v textuře
	constexpr int32 Q = 96, W = Q + 1;
	Textures.Reset(); Mids.Reset();
	UMaterialInterface* Bedrock = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MoonBedrock.M_MoonBedrock"));
	UMaterialInterface* Dust = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MoonDust.M_MoonDust"));
	for (int32 F = 0; F < 6; ++F)
	{
		TArray<FVector> V0, V1, Nrm; TArray<FVector2D> UV; TArray<int32> Tri;
		for (int32 Y = 0; Y < W; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const double S1 = X / double(Q) * 2.0 - 1.0, S2 = Y / double(Q) * 2.0 - 1.0;
				const FVector D = DirOf(F, S1, S2);
				V0.Add(D * SurfaceRadius(D)); V1.Add(D * (SurfaceRadius(D) + DustThickness));
				UV.Add(FVector2D(X / double(Q), Y / double(Q)));
				Nrm.Add(D);
			}
		}
		for (int32 Y = 0; Y < W; ++Y) // normály z tvaru povrchu (plošina a přechod)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const int32 Xm = FMath::Max(X - 1, 0), Xp = FMath::Min(X + 1, W - 1), Ym = FMath::Max(Y - 1, 0), Yp = FMath::Min(Y + 1, W - 1);
				FVector Nn = FVector::CrossProduct(V0[Y * W + Xp] - V0[Y * W + Xm], V0[Yp * W + X] - V0[Ym * W + X]).GetSafeNormal();
				if (FVector::DotProduct(Nn, Nrm[Y * W + X]) < 0.0) { Nn = -Nn; }
				if (!Nn.IsNearlyZero()) { Nrm[Y * W + X] = Nn; }
			}
		}
		const bool bFlip = FVector::DotProduct(FVector::CrossProduct(V0[1] - V0[0], V0[W] - V0[0]), V0[0]) > 0.0;
		for (int32 Y = 0; Y < Q; ++Y)
		{
			for (int32 X = 0; X < Q; ++X)
			{
				const int32 A = Y * W + X, B = A + 1, C = A + W, D = C + 1;
				if (!bFlip) { Tri.Append({ A, B, C, B, D, C }); } else { Tri.Append({ A, C, B, B, C, D }); }
			}
		}
		Mesh->CreateMeshSection(2 * F, V0, Tri, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), true);
		Mesh->CreateMeshSection(2 * F + 1, V1, Tri, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		// textura stěny
		UTexture2D* T = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp; T->NeverStream = true;
		FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Pix[F].GetData(), static_cast<SIZE_T>(N) * N * 4);
		Mip.BulkData.Unlock();
		T->UpdateResource();
		Textures.Add(T);
		for (int32 L = 0; L < 2; ++L)
		{
			if (UMaterialInterface* Base = L == 0 ? Bedrock : Dust)
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
				M->SetTextureParameterValue(TEXT("Mask"), T);
				Mesh->SetMaterial(2 * F + L, M);
				Mids.Add(M);
			}
		}
	}
}

void ALunarPlanet::Tick(float Dt)
{
	Super::Tick(Dt);
	if (N <= 0 || Textures.Num() < 6) { return; }
	for (int32 F = 0; F < 6; ++F)
	{
		FIntRect& R = Dirty[F];
		if (R.Max.X < R.Min.X) { continue; }
		const int32 W = R.Max.X - R.Min.X + 1, H = R.Max.Y - R.Min.Y + 1;
		// bufer pro tento snímek zkopírujeme, ať s ním render vlákno může pracovat nezávisle
		uint8* Copy = static_cast<uint8*>(FMemory::Malloc(static_cast<SIZE_T>(W) * H * 4));
		for (int32 Y = 0; Y < H; ++Y) { FMemory::Memcpy(Copy + static_cast<SIZE_T>(Y) * W * 4, &Pix[F][(R.Min.Y + Y) * N + R.Min.X], W * 4); }
		FUpdateTextureRegion2D* Reg = new FUpdateTextureRegion2D(R.Min.X, R.Min.Y, 0, 0, W, H);
		Textures[F]->UpdateTextureRegions(0, 1, Reg, W * 4, 4, Copy, [](uint8* Src, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Src); delete Regions; });
		R = FIntRect(N, N, -1, -1);
	}
}

void ALunarPlanet::ClearCell(int32 F, int32 I, int32 J)
{
	Pix[F][J * N + I].A = 0;
	Pix[F][J * N + I].R = 0;
	--Remaining;
	--SectorRemain[(F * SectorsPerSide + J * SectorsPerSide / N) * SectorsPerSide + I * SectorsPerSide / N];
	// okraj vrstvy: sousední políčka s prachem ztmavnou, aby byla vidět tloušťka
	for (int32 Dj = -1; Dj <= 1; ++Dj)
	{
		for (int32 Di = -1; Di <= 1; ++Di)
		{
			const int32 X = I + Di, Y = J + Dj;
			if (X < 0 || Y < 0 || X >= N || Y >= N) { continue; }
			FColor& P = Pix[F][Y * N + X];
			if (P.A > 0) { P.R = FMath::Min<uint8>(P.R, 70); }
		}
	}
	FIntRect& R = Dirty[F];
	R.Min.X = FMath::Min(R.Min.X, FMath::Max(I - 1, 0)); R.Min.Y = FMath::Min(R.Min.Y, FMath::Max(J - 1, 0));
	R.Max.X = FMath::Max(R.Max.X, FMath::Min(I + 1, N - 1)); R.Max.Y = FMath::Max(R.Max.Y, FMath::Min(J + 1, N - 1));
}

bool ALunarPlanet::VacuumAtView(const FVector& ViewLoc, const FVector& ViewDir, double Amount, double& Got, FVector& Point)
{
	Got = 0.0;
	if (N <= 0 || Remaining <= 0) { return false; }
	// paprsek: krokování po 10 cm do 450 cm, první bod pod vrstvou prachu (vč. ploché plošiny)
	const FVector D = ViewDir.GetSafeNormal();
	double T = -1.0;
	for (double S = 0.0; S <= 450.0; S += 10.0)
	{
		const FVector Rel = ViewLoc + D * S - Center();
		if (Rel.Size() <= SurfaceRadius(Rel.GetSafeNormal()) + DustThickness) { T = S; break; }
	}
	if (T < 0.0) { return false; }
	Point = ViewLoc + D * T;
	// kruhový štětec o poloměru 45 cm; políčka od středu ven, každé se vezme celé (celá vrstva po Y)
	const FVector Nrm = (Point - Center()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(Nrm, FVector::UpVector); if (T1.IsNearlyZero()) { T1 = FVector::ForwardVector; }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Nrm, T1);
	const double Cell = Radius * UE_DOUBLE_PI * 0.5 / N, BrushR = 45.0;
	const int32 Rings = FMath::CeilToInt(BrushR / Cell);
	double Want = Amount / KgPerCell + Carry; // v políčkách
	for (int32 Ring = 0; Ring <= Rings && Want >= 1.0; ++Ring)
	{
		const int32 Steps = Ring == 0 ? 1 : FMath::Max(6, 6 * Ring);
		for (int32 K = 0; K < Steps && Want >= 1.0; ++K)
		{
			const double Ang = 2.0 * UE_DOUBLE_PI * K / Steps, Rad = Ring * Cell;
			const FVector P = (Point - Center()) + (T1 * FMath::Cos(Ang) + T2 * FMath::Sin(Ang)) * Rad;
			int32 F, I, J;
			if (!DirToCell(P.GetSafeNormal(), F, I, J) || Pix[F][J * N + I].A == 0) { continue; }
			ClearCell(F, I, J);
			Want -= 1.0; Got += KgPerCell;
		}
	}
	Carry = FMath::Min(Want, 1.0);
	return Got > 0.0;
}

// lunar.planettest: prototyp brány 1. Vytvoří planetu, postaví hráče na rovník čelem k severnímu pólu, vysaje kousek země a pak jde 40 s rychlostí 30 m/s
// přes pól a dál, každé 2 s zapíše výšku nad povrchem, zarovnání "nahoru" a zda stojí na zemi. Pak skončí.
static FAutoConsoleCommandWithWorld GPlanetTest(TEXT("lunar.planettest"), TEXT("Headless test of the planet prototype"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : W->SpawnActor<ALunarPlanet>(FVector(0, 0, 200000), FRotator::ZeroRotator);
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
		ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : W->SpawnActor<ALunarPlanet>(FVector(0, 0, 200000), FRotator::ZeroRotator);
		if (AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0))) { C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0)); }
	}));
