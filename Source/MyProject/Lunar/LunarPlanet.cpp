#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarBelts.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Async/ParallelFor.h"
#include "TextureResource.h"
#include "Engine/Texture2D.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "MyProjectCharacter.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Misc/Compression.h"
#include "Engine/StaticMesh.h"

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
	const double Th0 = 50.0 * 100.0 / Radius, Th1 = Th0 + 3000.0 / Radius; // plochá plošina ~50 m (2x větší základna), 30 m přechod do koule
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

int32 ALunarPlanet::SectorOfDir(const FVector& Dir) const
{
	int32 Best = 0; double BestDot = -2.0;
	for (int32 K = 0; K < SectorSeeds.Num(); ++K) { const double D = FVector::DotProduct(Dir, SectorSeeds[K]); if (D > BestDot) { BestDot = D; Best = K; } }
	return Best;
}

void ALunarPlanet::BeginPlay()
{
	Super::BeginPlay();
	N = FMath::Clamp(TexSize, 256, 4096);
	BuildDust();
	BuildMesh();
	for (int32 F = 0; F < 6; ++F) { Dirty[F] = FIntRect(N, N, -1, -1); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: planet R=%.0f texels/face=%d cell=%.1f cm sectors=%d total dust=%.0f kg"), Radius, N, Radius * UE_DOUBLE_PI * 0.5 / N, static_cast<int32>(NumSectors), Total * KgPerCell);
}

// Prach = textura na každé stěně krychle: B,G,R,A = (okraj plošiny, dlažba, odstín prachu, vrstva je/není). Skutečný stav hry je tahle pole.
// Sektory = Voronoiho dlaždice kolem NumSectors semínek na kouli (většinou 5-6úhelníky, v rozích se stýkají tři); čáry jsou statická textura.
// obrazec bytosti v metrech (Y = k pólu): svatozář, protáhlá lebka s okem a rohy, páteř s žebry, dlouhé paže s drápy, chapadla
bool ALunarPlanet::GlyphAt(double X, double Y)
{
	auto Seg = [](double Px, double Py, double Ax, double Ay, double Bx, double By)
	{
		const double Vx = Bx - Ax, Vy = By - Ay, T = FMath::Clamp(((Px - Ax) * Vx + (Py - Ay) * Vy) / (Vx * Vx + Vy * Vy), 0.0, 1.0);
		return FMath::Sqrt(FMath::Square(Px - Ax - Vx * T) + FMath::Square(Py - Ay - Vy * T));
	};
	if (FMath::Abs(FMath::Sqrt(X * X + FMath::Square(Y - 20.0)) - 26.0) < 0.9) { return true; }                       // svatozář
	if (FMath::Abs(FMath::Sqrt(FMath::Square(X / 3.2) + FMath::Square((Y - 26.0) / 5.5)) - 1.0) < 0.17) { return true; } // lebka
	if (FMath::Sqrt(X * X + FMath::Square(Y - 25.0)) < 1.3) { return true; }                                             // oko
	for (const double S : { -1.0, 1.0 }) { if (Y > 30.0 && FMath::Abs(X) > 1.5 && FMath::Abs(FMath::Sqrt(FMath::Square(X - S * 4.0) + FMath::Square(Y - 30.0)) - 6.0) < 0.5 && X * S < 0.0) { return true; } } // rohy
	if (Seg(X, Y, 0, 20.5, 0, 2) < 0.6) { return true; }                                                                   // páteř
	for (int32 K = 0; K < 6; ++K) { const double Yk = 18.0 - 2.4 * K - 0.07 * X * X; if (FMath::Abs(Y - Yk) < 0.4 && FMath::Abs(X) < 6.5 - 0.7 * K && FMath::Abs(X) > 0.8) { return true; } } // žebra
	for (const double S : { -1.0, 1.0 })                                                                                    // paže s drápy
	{
		if (Seg(X, Y, S * 2.5, 19, S * 15, 9) < 0.65 || Seg(X, Y, S * 15, 9, S * 18, -14) < 0.6) { return true; }
		if (Seg(X, Y, S * 18, -14, S * 21, -22) < 0.4 || Seg(X, Y, S * 18, -14, S * 18.5, -23) < 0.4 || Seg(X, Y, S * 18, -14, S * 15.5, -21) < 0.4) { return true; }
	}
	if (Y < 2.0 && Y > -42.0) { for (int32 K = 0; K < 9; ++K) { const double X0 = -4.0 + K, Xk = X0 * (1.0 - Y / 30.0) + 2.2 * FMath::Sin(Y * 0.22 + K * 1.3); if (FMath::Abs(X - Xk) < 0.45) { return true; } } } // chapadla
	return false;
}

void ALunarPlanet::BuildDust()
{
	const FVector Off(Seed * 0.37, Seed * 0.11, Seed * 0.73);
	// semínka sektorů: Fibonacciho kulová mřížka s jitterem, jedno přesně na pólu (pod základnou)
	{
		FRandomStream Rnd(Seed);
		SectorSeeds.Reset();
		const double Golden = UE_DOUBLE_PI * (3.0 - FMath::Sqrt(5.0)), Spacing = FMath::Sqrt(4.0 * UE_DOUBLE_PI / NumSectors);
		for (int32 K = 0; K < NumSectors; ++K)
		{
			const double Z = 1.0 - (2.0 * K + 1.0) / NumSectors, Rr = FMath::Sqrt(FMath::Max(0.0, 1.0 - Z * Z)), Ph = K * Golden;
			FVector P(Rr * FMath::Cos(Ph), Rr * FMath::Sin(Ph), Z);
			P += FVector(Rnd.FRandRange(-1.f, 1.f), Rnd.FRandRange(-1.f, 1.f), Rnd.FRandRange(-1.f, 1.f)) * (0.07 * Spacing); // malý posun = skoro pravidelné šesti/pětiúhelníky
			SectorSeeds.Add(K == 0 ? FVector(0, 0, 1) : P.GetSafeNormal());
		}
	}
	// hrubá mřížka kandidátů: pro buňku 64 x 64 na stěnu jen semínka, která tam mohou být nejbližší
	constexpr int32 G = 64;
	TArray<TArray<uint16>> Cand; Cand.SetNum(6 * G * G);
	{
		const double Slack = 2.0 * 1.6 * (UE_DOUBLE_PI * 0.5 / G);
		ParallelFor(6 * G * G, [&](int32 Idx)
		{
			const int32 F = Idx / (G * G), J = (Idx / G) % G, I = Idx % G;
			const FVector C = DirOf(F, (I + 0.5) / G * 2.0 - 1.0, (J + 0.5) / G * 2.0 - 1.0);
			double Best = -1.0;
			for (const FVector& S : SectorSeeds) { Best = FMath::Max(Best, FVector::DotProduct(C, S)); }
			const double CosLim = FMath::Cos(FMath::Min(FMath::Acos(FMath::Clamp(Best, -1.0, 1.0)) + Slack, UE_DOUBLE_PI)); // úhel <= Lim  <=>  cos >= cos(Lim)
			for (int32 K = 0; K < SectorSeeds.Num(); ++K) { if (FVector::DotProduct(C, SectorSeeds[K]) >= CosLim) { Cand[Idx].Add(static_cast<uint16>(K)); } }
		});
	}
	for (int32 F = 0; F < 6; ++F) { Pix[F].SetNumUninitialized(N * N); SecId[F].SetNumUninitialized(N * N); Line[F].Init(0, N * N); }
	SectorTotal.Init(0, NumSectors);
	TArray<int32> Cnt; Cnt.Init(0, NumSectors);
	ParallelFor(6 * N, [&](int32 Row)
	{
		const int32 F = Row / N, J = Row % N;
		for (int32 I = 0; I < N; ++I)
		{
			const FVector D = CellDir(F, I, J);
			const double Pd = D.Z > 0.9 ? LunarBase::PadDist(D.X / D.Z * Radius, D.Y / D.Z * Radius) : 1e9; // plošina je rovina z = R
			FColor& P = Pix[F][J * N + I];
			const float Nz = FMath::PerlinNoise3D(D * 60.f + Off) * 0.5f + 0.5f;                      // 0..1, hrubé skvrny
			P.R = Pd < 0.0 ? 0 : static_cast<uint8>(FMath::Clamp(185.f + 45.f * Nz, 0.f, 255.f)); // jen hladké skvrny, žádné čtvercové zrnění (na dlažbě 0 = bez pruhů)
			P.G = Pd < 0.0 ? 255 : 0;                    // dlažba pod základnou; na prachu druh prachu (viz níže)
			P.B = Pd > -70.0 && Pd < 25.0 ? 255 : 0;     // oranžový okraj šestiúhelníku
			P.A = Pd < 0.0 ? 0 : 255;                    // na šestiúhelníku není prach
			// sektor = nejbližší semínko
			int32 Best = 0; double BestDot = -2.0;
			for (const uint16 K : Cand[(F * G + J * G / N) * G + I * G / N]) { const double Dt = FVector::DotProduct(D, SectorSeeds[K]); if (Dt > BestDot) { BestDot = Dt; Best = K; } }
			SecId[F][J * N + I] = static_cast<uint16>(Best);
			if (P.A > 0) // druh prachu: železné žíly ve 12 % sektorů (a jedna cvičná kousek od základny), svítící skvrny v 5 % vzdálených sektorů
			{
				const uint32 H = (static_cast<uint32>(Best) * 2654435761u) ^ static_cast<uint32>(Seed);
				const double Ang = FMath::Acos(FMath::Clamp(D.Z, -1.0, 1.0)), Az = FMath::Atan2(D.Y, D.X);
				const float Vein = FMath::Abs(FMath::PerlinNoise3D(D * 25.f + Off * 1.7f));
				const bool bTeach = Ang > 66.0 * 100.0 / Radius && Ang < 80.0 * 100.0 / Radius && Az > 0.15 && Az < 0.45; // 66-80 m od pólu, jedním směrem
				if ((H % 100u < 12u || bTeach) && Vein < (bTeach ? 0.09f : 0.06f)) { P.G = KIron; }
				else if (H % 100u >= 50u && H % 100u < 55u && Ang > 0.6 && FMath::PerlinNoise3D(D * 80.f + Off * 2.3f) > 0.32f) { P.G = KGlow; }
			}
			if (P.A > 0) { FPlatformAtomics::InterlockedIncrement(&Cnt[Best]); }
		}
	});
	ParallelFor(6 * N, [&](int32 Row) // čáry mezi sektory: políčko, jehož soused vpravo nebo nahoře je jiný sektor
	{
		const int32 F = Row / N, J = Row % N;
		for (int32 I = 0; I < N; ++I)
		{
			const uint16 S = SecId[F][J * N + I];
			if (Pix[F][J * N + I].A == 0) { continue; } // na plošině základny čáry nejsou
			if ((I + 1 < N && SecId[F][J * N + I + 1] != S) || (J + 1 < N && SecId[F][(J + 1) * N + I] != S)) { Line[F][J * N + I] = 255; }
		}
	});
	ParallelFor(6, [&](int32 F) // zesílení čar na 3 políčka (≈35 cm), ať jsou vidět z dálky: max přes okolí ±2, vodorovně a svisle
	{
		TArray<uint8> T; T.SetNumUninitialized(N * N);
		for (int32 J = 0; J < N; ++J) { for (int32 I = 0; I < N; ++I) { uint8 M = 0; for (int32 D = -1; D <= 1; ++D) { const int32 X = I + D; if (X >= 0 && X < N) { M = FMath::Max(M, Line[F][J * N + X]); } } T[J * N + I] = M; } }
		for (int32 J = 0; J < N; ++J) { for (int32 I = 0; I < N; ++I) { uint8 M = 0; for (int32 D = -1; D <= 1; ++D) { const int32 Y = J + D; if (Y >= 0 && Y < N) { M = FMath::Max(M, T[Y * N + I]); } } Line[F][J * N + I] = M; } }
	});
	// VYRYTÝ OBRAZEC: pod prachem je do podloží vyrytá obří bytost se svatozáří (asi 90 m). Vidět je až na vysátých místech,
	// nejlíp z mapy M; v noci slabě rudě pulzuje (M_MoonBedrock čte hodnotu ~100 v Lines). Stejná bytost létá po obloze (ALunarSky).
	{
		const FVector Gc = GlyphCenter(), East = FVector::CrossProduct(FVector::UpVector, Gc).GetSafeNormal(), North = FVector::CrossProduct(Gc, East);
		const double Rm = Radius / 100.0, CosLim = FMath::Cos(60.0 / Rm);
		ParallelFor(6 * N, [&](int32 Row)
		{
			const int32 F = Row / N, J = Row % N;
			for (int32 I = 0; I < N; ++I)
			{
				uint8& L = Line[F][J * N + I];
				if (L != 0 || Pix[F][J * N + I].A == 0) { continue; }
				const FVector D = CellDir(F, I, J);
				if (FVector::DotProduct(D, Gc) < CosLim) { continue; }
				if (GlyphAt(FVector::DotProduct(D - Gc, East) * Rm, FVector::DotProduct(D - Gc, North) * Rm)) { L = 100; }
			}
		});
	}
	Total = 0;
	for (int32 K = 0; K < NumSectors; ++K) { SectorTotal[K] = Cnt[K]; Total += Cnt[K]; }
	Remaining = Total;
	SectorRemain = SectorTotal;
	SectorDone.Init(0, NumSectors);
	DoneCount = 0; LiveSectors = 0;
	for (int32 K = 0; K < NumSectors; ++K) { if (SectorTotal[K] > 0) { ++LiveSectors; } else { SectorDone[K] = 1; } } // sektor celý na plošině se nepočítá
}

// Malá dlaždicová textura detailu povrchu: kamínky a šlápoty, v R je předpečené stínování, v A výška. Opakuje se po 1 m.
static UTexture2D* MakeDetailTexture()
{
	constexpr int32 S = 256;
	TArray<float> H; H.Init(0.f, S * S);
	FRandomStream R(4242);
	auto Bump = [&](float Cx, float Cy, float Rx, float Ry, float Amp, float Ang)
	{
		const float Ca = FMath::Cos(Ang), Sa = FMath::Sin(Ang), Ext = FMath::Max(Rx, Ry) * 2.5f;
		for (int32 Dy = -FMath::CeilToInt(Ext); Dy <= FMath::CeilToInt(Ext); ++Dy)
		{
			for (int32 Dx = -FMath::CeilToInt(Ext); Dx <= FMath::CeilToInt(Ext); ++Dx)
			{
				const float U = (Dx * Ca + Dy * Sa) / Rx, V = (-Dx * Sa + Dy * Ca) / Ry;
				const int32 X = ((FMath::RoundToInt(Cx) + Dx) % S + S) % S, Y = ((FMath::RoundToInt(Cy) + Dy) % S + S) % S;
				H[Y * S + X] += Amp * FMath::Exp(-(U * U + V * V));
			}
		}
	};
	for (int32 K = 0; K < 90; ++K) { Bump(R.FRandRange(0, S), R.FRandRange(0, S), R.FRandRange(1.5f, 4.5f), R.FRandRange(1.5f, 4.5f), R.FRandRange(0.6f, 1.f), 0.f); }          // kamínky
	for (int32 K = 0; K < 26; ++K) { Bump(R.FRandRange(0, S), R.FRandRange(0, S), R.FRandRange(7.f, 12.f), R.FRandRange(3.f, 5.f), -R.FRandRange(0.8f, 1.2f), R.FRandRange(0.f, 6.28f)); } // šlápoty
	UTexture2D* T = UTexture2D::CreateTransient(S, S, PF_B8G8R8A8);
	T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = TA_Wrap; T->AddressY = TA_Wrap; T->NeverStream = true;
	FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
	FColor* Px = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < S; ++Y)
	{
		for (int32 X = 0; X < S; ++X)
		{
			const float Hx = H[Y * S + (X + 1) % S] - H[Y * S + (X + S - 1) % S], Hy = H[((Y + 1) % S) * S + X] - H[((Y + S - 1) % S) * S + X];
			const float Shade = FMath::Clamp(0.92f - 0.9f * (Hx + Hy) + 0.12f * FMath::Clamp(H[Y * S + X], -1.f, 1.f), 0.45f, 1.2f);
			Px[Y * S + X] = FColor(static_cast<uint8>(FMath::Clamp(Shade * 210.f, 0.f, 255.f)), 0, 0, static_cast<uint8>(FMath::Clamp(128.f + 100.f * H[Y * S + X], 0.f, 255.f)));
		}
	}
	Mip.BulkData.Unlock();
	T->UpdateResource();
	return T;
}

void ALunarPlanet::BuildMesh()
{
	// hrubá síť 96 x 96 na stěnu: podloží (kolize) a NumShells vrstev prachu nad ním (vypadá to jako objem); detail je v textuře
	constexpr int32 Q = 96, W = Q + 1;
	Textures.Reset(); Mids.Reset();
	UMaterialInterface* Bedrock = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MoonBedrock.M_MoonBedrock"));
	UMaterialInterface* Dust = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_MoonDust.M_MoonDust"));
	UTexture2D* Detail = MakeDetailTexture();
	Textures.Add(Detail); // index 0 = detail, 1..6 = masky stěn, 7..12 = čáry stěn
	constexpr int32 Shells = 5;
	for (int32 F = 0; F < 6; ++F)
	{
		TArray<FVector> V0, Nrm; TArray<FVector2D> UV; TArray<int32> Tri;
		for (int32 Y = 0; Y < W; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const FVector D = DirOf(F, X / double(Q) * 2.0 - 1.0, Y / double(Q) * 2.0 - 1.0);
				V0.Add(D * SurfaceRadius(D));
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
		// textury stěny: maska prachu (BGRA, měněná) a čáry sektorů (G8, statická)
		UTexture2D* Mask = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		Mask->SRGB = false; Mask->Filter = TF_Bilinear; Mask->AddressX = TA_Clamp; Mask->AddressY = TA_Clamp; Mask->NeverStream = true;
		{
			FTexture2DMipMap& Mip = Mask->GetPlatformData()->Mips[0];
			void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Data, Pix[F].GetData(), static_cast<SIZE_T>(N) * N * 4);
			Mip.BulkData.Unlock();
			Mask->UpdateResource();
		}
		UTexture2D* Lines = UTexture2D::CreateTransient(N, N, PF_G8);
		Lines->SRGB = false; Lines->Filter = TF_Bilinear; Lines->AddressX = TA_Clamp; Lines->AddressY = TA_Clamp; Lines->NeverStream = true;
		{
			FTexture2DMipMap& Mip = Lines->GetPlatformData()->Mips[0];
			void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Data, Line[F].GetData(), static_cast<SIZE_T>(N) * N);
			Mip.BulkData.Unlock();
			Lines->UpdateResource();
		}
		Textures.Add(Mask);
		Textures.Add(Lines);
		for (int32 Layer = 0; Layer <= Shells; ++Layer)
		{
			TArray<FVector> V1;
			for (int32 K = 0; K < V0.Num(); ++K) { V1.Add(V0[K] + V0[K].GetSafeNormal() * (DustThickness * Layer / Shells)); }
			Mesh->CreateMeshSection(F * (Shells + 1) + Layer, V1, Tri, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), Layer == 0);
			if (UMaterialInterface* Base = Layer == 0 ? Bedrock : Dust)
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
				M->SetTextureParameterValue(TEXT("Mask"), Mask);
				M->SetTextureParameterValue(TEXT("Lines"), Lines);
				M->SetTextureParameterValue(TEXT("Detail"), Detail);
				M->SetScalarParameterValue(TEXT("Shade"), 0.55f + 0.45f * Layer / Shells); // spodní vrstvy tmavší = stěny řezu jsou ve stínu
				Mesh->SetMaterial(F * (Shells + 1) + Layer, M);
				Mids.Add(M);
			}
		}
	}
}

void ALunarPlanet::Tick(float Dt)
{
	Super::Tick(Dt);
	if (N <= 0 || Textures.Num() < 13) { return; }
	if (JustDone.Num() > 0) // hotové zóny: odměna podle vzdálenosti od základny, zelené bliknutí okraje
	{
		ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		for (const int32 S : JustDone)
		{
			const int32 Pay = SectorReward(S);
			if (Eco)
			{
				Eco->AddCredits(Pay); Eco->RecordIncome(Pay);
				Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Zóna %d uklizena! +%d kr  (%d / %d zón)"), S + 1, Pay, DoneCount, LiveSectors)), 4.f);
			}
			TArray<FVector> Border;
			SectorBorder(S, Border);
			if (ALunarZoneFlash* Fl = GetWorld()->SpawnActor<ALunarZoneFlash>(Center(), FRotator::ZeroRotator)) { Fl->Init(Border, Center()); }
			UE_LOG(LogTemp, Display, TEXT("Lunar: sector %d done, reward %d, border points %d, done %d / %d"), S, Pay, Border.Num(), DoneCount, LiveSectors);
		}
		LunarAudio::Play2D(this, TEXT("SFX_ZoneDone"));
		JustDone.Reset();
		if (Eco && IsAllClean() && Eco->GetLevel(FName(TEXT("moon_clean"))) == 0) { Eco->SetLevel(FName(TEXT("moon_clean")), 1); Eco->bShowEnd = true; LunarAudio::Play2D(this, TEXT("SFX_MoonClean")); }
	}
	for (int32 F = 0; F < 6; ++F)
	{
		FIntRect& R = Dirty[F];
		if (R.Max.X < R.Min.X) { continue; }
		const int32 W = R.Max.X - R.Min.X + 1, H = R.Max.Y - R.Min.Y + 1;
		// bufer pro tento snímek zkopírujeme, ať s ním render vlákno může pracovat nezávisle
		uint8* Copy = static_cast<uint8*>(FMemory::Malloc(static_cast<SIZE_T>(W) * H * 4));
		for (int32 Y = 0; Y < H; ++Y) { FMemory::Memcpy(Copy + static_cast<SIZE_T>(Y) * W * 4, &Pix[F][(R.Min.Y + Y) * N + R.Min.X], W * 4); }
		FUpdateTextureRegion2D* Reg = new FUpdateTextureRegion2D(R.Min.X, R.Min.Y, 0, 0, W, H);
		Textures[1 + 2 * F]->UpdateTextureRegions(0, 1, Reg, W * 4, 4, Copy, [](uint8* Src, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Src); delete Regions; });
		R = FIntRect(N, N, -1, -1);
	}
}

void ALunarPlanet::ClearCell(int32 F, int32 I, int32 J)
{
	Pix[F][J * N + I].A = 0;
	Pix[F][J * N + I].R = StripeR; // vysáté políčko: odstín pruhu (128 = bez pruhu)
	Pix[F][J * N + I].G = 0;       // podloží bez dlažby
	--Remaining;
	const int32 Sec = SecId[F][J * N + I];
	--SectorRemain[Sec];
	if (!SectorDone[Sec] && SectorRemain[Sec] * 100 <= SectorTotal[Sec]) // hotovo = zbývá nejvýš 1 % (stejně jako GetSectorFraction)
	{
		SectorDone[Sec] = 1; ++DoneCount;
		if (!bQuiet) { JustDone.Add(Sec); }
	}
	// okraj vrstvy: sousední políčka s prachem ztmavnou, aby byla vidět tloušťka
	for (int32 Dj = -1; Dj <= 1; ++Dj)
	{
		for (int32 Di = -1; Di <= 1; ++Di)
		{
			const int32 X = I + Di, Y = J + Dj;
			if (X < 0 || Y < 0 || X >= N || Y >= N) { continue; }
			FColor& P = Pix[F][Y * N + X];
			if (P.A > 0) { P.R = FMath::Min<uint8>(P.R, 90); }
		}
	}
	FIntRect& R = Dirty[F];
	R.Min.X = FMath::Min(R.Min.X, FMath::Max(I - 1, 0)); R.Min.Y = FMath::Min(R.Min.Y, FMath::Max(J - 1, 0));
	R.Max.X = FMath::Max(R.Max.X, FMath::Min(I + 1, N - 1)); R.Max.Y = FMath::Max(R.Max.Y, FMath::Min(J + 1, N - 1));
}

bool ALunarPlanet::AimAt(const FVector& ViewLoc, const FVector& ViewDir, double Reach, FVector& Point) const
{
	// paprsek: krokování po 10 cm do dosahu, první bod pod horní plochou prachu (vč. ploché plošiny)
	const FVector D = ViewDir.GetSafeNormal();
	for (double S = 0.0; S <= Reach; S += 10.0)
	{
		const FVector Rel = ViewLoc + D * S - Center();
		if (Rel.Size() <= SurfaceRadius(Rel.GetSafeNormal()) + DustThickness)
		{
			double Lo = FMath::Max(0.0, S - 10.0), Hi = S; // zpřesnění na horní plochu prachu (na 10 cm krok by bod ležel uvnitř vrstvy)
			for (int32 K = 0; K < 8; ++K)
			{
				const double M = (Lo + Hi) * 0.5;
				const FVector Rm = ViewLoc + D * M - Center();
				if (Rm.Size() <= SurfaceRadius(Rm.GetSafeNormal()) + DustThickness) { Hi = M; } else { Lo = M; }
			}
			Point = ViewLoc + D * Hi;
			return true;
		}
	}
	return false;
}

bool ALunarPlanet::VacuumAtView(const FVector& ViewLoc, const FVector& ViewDir, const FVector& ViewRight, double Width, double Depth, double Reach, double MaxKg, double& Got, FVector& Point)
{
	Got = 0.0;
	if (N <= 0 || Remaining <= 0 || MaxKg <= 0.0 || !AimAt(ViewLoc, ViewDir, Reach, Point)) { LastSweepFrame = 0; return false; }
	// otisk se táhne od bodu z minulého snímku k dnešnímu, takže i úzký kartáček při chůzi nechá souvislou stopu
	const bool bSweep = LastSweepFrame + 1 == GFrameCounter && FVector::Dist(LastSweep, Point) < 200.0;
	const FVector From = bSweep ? LastSweep : Point;
	LastSweep = Point; LastSweepFrame = GFrameCounter;
	return VacuumStroke(From, Point, ViewRight, Width, Depth, MaxKg, Got, Carry);
}

bool ALunarPlanet::VacuumStroke(const FVector& From, const FVector& Point, const FVector& ViewRight, double Width, double Depth, double MaxKg, double& Got, double& InOutCarry)
{
	Got = 0.0;
	if (N <= 0 || Remaining <= 0 || MaxKg <= 0.0) { return false; }
	LastIron = LastGlow = LastAsh = 0.0; LastBlocked = 0;
	const int32 Mode = StrokeMode; StrokeMode = 0;
	bLastWebbed = ALunarNest::IsWebbed(GetWorld(), Point);
	if (bLastWebbed) { return false; } // pod pavučinou hnízda se nevysává
	// obdélníkový otisk Width x Depth (cm), Width podél ViewRight; políčka se berou celá (celá vrstva po výšce)
	const FVector Nrm = (Point - Center()).GetSafeNormal();
	FVector T1 = ViewRight - Nrm * FVector::DotProduct(ViewRight, Nrm);
	if (T1.IsNearlyZero()) { T1 = FVector::CrossProduct(Nrm, FVector::UpVector); }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Nrm, T1);
	const double Cell = Radius * UE_DOUBLE_PI * 0.5 / N, Step = Cell * 0.4;
	const int32 Sub = FMath::Clamp(FMath::CeilToInt(FVector::Dist(From, Point) / FMath::Max(Cell * 0.5, FMath::Min(Width, Depth) * 0.5)), 1, 64);
	double Budget = MaxKg / KgPerCell + InOutCarry;
	bool bDust = false;
	// pruhy jako posekaný trávník: směr tahu (nebo pohledu) ve stálé tečné bázi, 4 směry po 45°, a jemné hřebínky napříč záběrem
	FVector East = FVector::CrossProduct(FVector::UpVector, Nrm); if (East.IsNearlyZero()) { East = FVector::ForwardVector; } East.Normalize();
	const FVector North = FVector::CrossProduct(Nrm, East);
	const FVector Mv = (Point - From).SizeSquared() > 400.0 ? (Point - From) : T2;
	const double Ang = FMath::Fmod(FMath::Atan2(FVector::DotProduct(Mv, North), FVector::DotProduct(Mv, East)) + UE_DOUBLE_PI * 2.0, UE_DOUBLE_PI * 2.0);
	static const uint8 StripeOf[4] = { 180, 112, 76, 148 };   // tam a zpět = světlý a tmavý pruh (jako sekačka)
	const uint8 Stripe = StripeOf[FMath::RoundToInt(Ang / (UE_DOUBLE_PI * 0.5)) % 4];
	for (int32 K = 1; K <= Sub; ++K)
	{
		const FVector C = FMath::Lerp(From, Point, static_cast<double>(K) / Sub) - Center();
		for (double A = -Width * 0.5; A <= Width * 0.5; A += Step)
		{
			for (double B = -Depth * 0.5; B <= Depth * 0.5; B += Step)
			{
				const FVector P = C + T1 * A + T2 * B;
				int32 F, I, J;
				if (!DirToCell(P.GetSafeNormal(), F, I, J) || Pix[F][J * N + I].A == 0) { continue; }
				const uint8 Kind = Pix[F][J * N + I].G;
				if (Mode == 1 && Kind != KIron) { continue; }                          // magnet bere jen železo
				if (Mode != 1 && Kind == KIron) { LastBlocked = 1; continue; }         // železo kartáč ucpe
				if (Mode != 2 && Kind == KAsh) { LastBlocked = 3; continue; }          // prach posádky jen kartáčkem
				bDust = true;
				if (Budget < 1.0) { continue; }
				StripeR = static_cast<uint8>(FMath::Clamp(Stripe + ((FMath::FloorToInt(A / 6.0) & 1) ? 8 : -8), 0, 255));
				ClearCell(F, I, J);
				StripeR = 128;
				Budget -= 1.0; Got += KgPerCell;
				if (Kind == KIron) { LastIron += KgPerCell; } else if (Kind == KGlow) { LastGlow += KgPerCell; } else if (Kind == KAsh) { LastAsh += KgPerCell; LastAshAt = P + Center(); }
			}
		}
	}
	InOutCarry = bDust ? FMath::Min(Budget, 1.0) : 0.0;
	return bDust;
}

int32 ALunarPlanet::KindAt(const FVector& WorldPos) const
{
	int32 F, I, J;
	if (N <= 0 || !DirToCell((WorldPos - Center()).GetSafeNormal(), F, I, J) || Pix[F][J * N + I].A == 0) { return -1; }
	return Pix[F][J * N + I].G;
}

// projde políčka v kruhu kolem bodu (krok 0,4 políčka, stejně jako vysávání; políčko se může vrátit víckrát, Visit si to hlídá)
template <typename TFn> static void PlForDisc(const ALunarPlanet* Pl, const FVector& WorldPos, double RadiusCm, double Cell, TFn&& Visit)
{
	const FVector Nrm = (WorldPos - Pl->Center()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(Nrm, FVector::UpVector); if (T1.IsNearlyZero()) { T1 = FVector::ForwardVector; } T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Nrm, T1), C = WorldPos - Pl->Center();
	for (double A = -RadiusCm; A <= RadiusCm; A += Cell * 0.4) { for (double B = -RadiusCm; B <= RadiusCm; B += Cell * 0.4) { if (A * A + B * B <= RadiusCm * RadiusCm) { Visit((C + T1 * A + T2 * B).GetSafeNormal()); } } }
}

int32 ALunarPlanet::PaintKind(const FVector& WorldPos, double RadiusCm, uint8 Kind)
{
	if (N <= 0) { return 0; }
	int32 Cnt = 0;
	PlForDisc(this, WorldPos, RadiusCm, Radius * UE_DOUBLE_PI * 0.5 / N, [&](const FVector& D)
	{
		int32 F, I, J;
		if (!DirToCell(D, F, I, J)) { return; }
		FColor& P = Pix[F][J * N + I];
		if (P.A == 0 || P.G == Kind) { return; }
		P.G = Kind; ++Cnt;
		FIntRect& R = Dirty[F];
		R.Min.X = FMath::Min(R.Min.X, I); R.Min.Y = FMath::Min(R.Min.Y, J); R.Max.X = FMath::Max(R.Max.X, I); R.Max.Y = FMath::Max(R.Max.Y, J);
	});
	return Cnt;
}

void ALunarPlanet::TestRefill(const FVector& WorldPos, double RadiusCm)
{
	if (N <= 0) { return; }
	PlForDisc(this, WorldPos, RadiusCm, Radius * UE_DOUBLE_PI * 0.5 / N, [&](const FVector& D)
	{
		int32 F, I, J;
		if (!DirToCell(D, F, I, J)) { return; }
		FColor& P = Pix[F][J * N + I];
		if (P.A > 0 || P.G == 255) { return; }   // dlažba zůstane
		P = FColor(205, 0, 0, 255); ++Remaining; ++SectorRemain[SecId[F][J * N + I]];
		FIntRect& R = Dirty[F];
		R.Min.X = FMath::Min(R.Min.X, I); R.Min.Y = FMath::Min(R.Min.Y, J); R.Max.X = FMath::Max(R.Max.X, I); R.Max.Y = FMath::Max(R.Max.Y, J);
	});
}

int32 ALunarPlanet::CountKind(const FVector& WorldPos, double RadiusCm, uint8 Kind) const
{
	if (N <= 0) { return 0; }
	TSet<int32> Seen;
	PlForDisc(this, WorldPos, RadiusCm, Radius * UE_DOUBLE_PI * 0.5 / N, [&](const FVector& D)
	{
		int32 F, I, J;
		if (DirToCell(D, F, I, J) && Pix[F][J * N + I].A > 0 && Pix[F][J * N + I].G == Kind) { Seen.Add((F * N + J) * N + I); }
	});
	return Seen.Num();
}

bool ALunarPlanet::NearestKind(const FVector& WorldPos, double Max, uint8 Kind, FVector& Out) const
{
	if (N <= 0) { return false; }
	double Best = Max * Max; bool bAny = false;
	const double Cell = Radius * UE_DOUBLE_PI * 0.5 / N;
	PlForDisc(this, WorldPos, Max, Cell * 2.5, [&](const FVector& D) // řidší krok: stačí najít směr
	{
		int32 F, I, J;
		if (!DirToCell(D, F, I, J) || Pix[F][J * N + I].A == 0 || Pix[F][J * N + I].G != Kind) { return; }
		const FVector P = SurfacePoint(D) + D * DustThickness;
		const double Ds = FVector::DistSquared(P, WorldPos);
		if (Ds < Best) { Best = Ds; Out = P; bAny = true; }
	});
	return bAny;
}

int32 ALunarPlanet::SectorReward(int32 Sector) const
{
	if (!SectorSeeds.IsValidIndex(Sector)) { return 0; }
	const double Ang = FMath::Acos(FMath::Clamp(SectorSeeds[Sector].Z, -1.0, 1.0)); // úhel od pólu = vzdálenost od základny po povrchu / R
	return FMath::RoundToInt(50.0 + 950.0 * Ang / UE_DOUBLE_PI);
}

void ALunarPlanet::SectorBorder(int32 S, TArray<FVector>& Out) const
{
	Out.Reset();
	if (!SectorSeeds.IsValidIndex(S) || N <= 0) { return; }
	const FVector SeedDir = SectorSeeds[S];
	FVector T1 = FVector::CrossProduct(SeedDir, FVector::UpVector);
	if (T1.SizeSquared() < 1e-6) { T1 = FVector::ForwardVector; }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(SeedDir, T1);
	const double Ext = 1.3 * FMath::Sqrt(4.0 * UE_DOUBLE_PI / NumSectors), Step = UE_DOUBLE_PI * 0.5 / N; // okolí semínka po políčkách
	TSet<FIntVector> Seen;
	for (double A = -Ext; A <= Ext; A += Step)
	{
		for (double B = -Ext; B <= Ext; B += Step)
		{
			const FVector D = (SeedDir + T1 * A + T2 * B).GetSafeNormal();
			int32 F, I, J;
			if (!DirToCell(D, F, I, J) || SecId[F][J * N + I] != S || Line[F][J * N + I] < 200) { continue; }   // < 200: vyrytý obrazec není hranice
			const FVector P = SurfacePoint(D) + D * 4.0;
			const FIntVector Key(FMath::RoundToInt(P.X / 25.0), FMath::RoundToInt(P.Y / 25.0), FMath::RoundToInt(P.Z / 25.0)); // jeden bod na 25 cm
			if (!Seen.Contains(Key)) { Seen.Add(Key); Out.Add(P); }
		}
	}
}

void ALunarPlanet::CleanSector(int32 Sector, bool bQuietDone)
{
	if (!SectorTotal.IsValidIndex(Sector) || N <= 0) { return; }
	bQuiet = bQuietDone;
	for (int32 F = 0; F < 6; ++F) { for (int32 K = 0; K < N * N; ++K) { if (SecId[F][K] == Sector && Pix[F][K].A > 0) { ClearCell(F, K % N, K / N); } } }
	bQuiet = false;
}

void ALunarPlanet::CleanAllExcept(int32 Keep)
{
	bQuiet = true;
	for (int32 F = 0; F < 6 && N > 0; ++F) { for (int32 K = 0; K < N * N; ++K) { if (SecId[F][K] != Keep && Pix[F][K].A > 0) { ClearCell(F, K % N, K / N); } } }
	bQuiet = false;
}

void ALunarPlanet::ExportDust(TArray<uint8>& Out) const
{
	Out.Reset();
	if (N <= 0) { return; }
	const int32 Cells = 6 * N * N, Raw = (Cells + 7) / 8;
	TArray<uint8> Bits; Bits.Init(0, Raw);
	for (int32 F = 0; F < 6; ++F) { for (int32 K = 0; K < N * N; ++K) { if (Pix[F][K].A > 0) { const int32 Idx = F * N * N + K; Bits[Idx >> 3] |= 1 << (Idx & 7); } } }
	int64 Size = FCompression::CompressMemoryBound(NAME_Zlib, Raw);
	Out.SetNumUninitialized(8 + static_cast<int32>(Size));
	if (!FCompression::CompressMemory(NAME_Zlib, Out.GetData() + 8, Size, Bits.GetData(), static_cast<int64>(Raw))) { Out.Reset(); return; }
	FMemory::Memcpy(Out.GetData(), &N, 4); FMemory::Memcpy(Out.GetData() + 4, &Raw, 4);
	Out.SetNum(8 + static_cast<int32>(Size));
}

void ALunarPlanet::ImportDust(const TArray<uint8>& In)
{
	if (N <= 0 || In.Num() < 8) { return; }
	int32 SavedN = 0, Raw = 0;
	FMemory::Memcpy(&SavedN, In.GetData(), 4); FMemory::Memcpy(&Raw, In.GetData() + 4, 4);
	if (SavedN != N || Raw != (6 * N * N + 7) / 8) { UE_LOG(LogTemp, Warning, TEXT("Lunar: saved dust does not match the planet, ignored")); return; }
	TArray<uint8> Bits; Bits.SetNumUninitialized(Raw);
	if (!FCompression::UncompressMemory(NAME_Zlib, Bits.GetData(), Raw, In.GetData() + 8, In.Num() - 8)) { UE_LOG(LogTemp, Warning, TEXT("Lunar: saved dust is corrupt, ignored")); return; }
	bQuiet = true; // už dřív hotové zóny se jen označí, bez odměny
	for (int32 F = 0; F < 6; ++F)
	{
		for (int32 K = 0; K < N * N; ++K)
		{
			const int32 Idx = F * N * N + K;
			if (Pix[F][K].A > 0 && (Bits[Idx >> 3] & (1 << (Idx & 7))) == 0) { ClearCell(F, K % N, K / N); }
		}
	}
	bQuiet = false;
	UE_LOG(LogTemp, Display, TEXT("Lunar: dust loaded, cleaned %.4f, sectors done %d / %d"), GetCleanedFraction(), DoneCount, LiveSectors);
}

ALunarZoneFlash::ALunarZoneFlash()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Edge = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Edge"));
	Edge->SetupAttachment(RootComponent);
	Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(RootComponent);
	for (UInstancedStaticMeshComponent* C : { Edge, Sparks }) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); }
}

void ALunarZoneFlash::Init(const TArray<FVector>& Border, const FVector& PlanetCenter)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Edge->SetStaticMesh(Cube); Sparks->SetStaticMesh(Cube);
	if (UMaterialInterface* Base = LunarVisual::Solid())
	{
		EdgeMat = UMaterialInstanceDynamic::Create(Base, this);
		EdgeMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 1.f, 0.3f));
		EdgeMat->SetScalarParameterValue(TEXT("Glow"), 6.f);
		Edge->SetMaterial(0, EdgeMat); Sparks->SetMaterial(0, EdgeMat);
	}
	for (const FVector& P : Border)
	{
		const FVector Up = (P - PlanetCenter).GetSafeNormal();
		Ups.Add(Up);
		Edge->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Up).ToQuat(), P + Up * 3.0, FVector(0.24f, 0.24f, 0.04f)), true);
		if (FMath::FRand() < 0.6f) // zelené jiskry stoupají z okraje
		{
			const FVector Side = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
			Parts.Add({ P + Up * 5.0, Up * FMath::FRandRange(60.f, 160.f) + Side * FMath::FRandRange(0.f, 40.f), FMath::FRand() * 0.8f });
			Sparks->AddInstance(FTransform(FQuat::Identity, P, FVector(0.f)), true);
		}
	}
	SetLifeSpan(2.6f);
}

void ALunarZoneFlash::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	const float Fade = FMath::Clamp(1.f - (T - 1.6f) / 1.0f, 0.f, 1.f);
	if (EdgeMat) { EdgeMat->SetScalarParameterValue(TEXT("Glow"), (2.f + 8.f * (0.5f + 0.5f * FMath::Cos(T * UE_PI * 3.f))) * Fade); } // tři bliknutí, pak zhasne
	for (int32 K = 0; K < Parts.Num(); ++K)
	{
		const float Age = T - Parts[K].Delay;
		const float S = Age > 0.f ? 0.06f * FMath::Clamp(1.f - Age / 1.6f, 0.f, 1.f) : 0.f;
		Sparks->UpdateInstanceTransform(K, FTransform(FQuat::Identity, Parts[K].P + Parts[K].V * FMath::Max(Age, 0.f), FVector(S)), true, K == Parts.Num() - 1);
	}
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
					double Got = 0.0; FVector Pt; const FVector Rt = FRotationMatrix(Rot).GetScaledAxis(EAxis::Y);
					const double Before = P->GetRemainingDust();
					if (P->VacuumAtView(Loc, Rot.Vector(), Rt, 44.0, 14.0, 450.0, 3.0, Got, Pt)) { Taken += Got; }
					if (Step == 24) { UE_LOG(LogTemp, Display, TEXT("Lunar: planettest vacuum taken=%.1f remaining %.1f -> %.1f cleaned=%.6f"), Taken, Before, P->GetRemainingDust(), P->GetCleanedFraction()); C->PlanetLookDown(0.f); }
				}
				if (Step >= 30) { C->PlanetWalk(1.f); }
				if (Step % 20 == 0)
				{
					const FVector Rel = C->GetActorLocation() - P->Center();
					UE_LOG(LogTemp, Display, TEXT("Lunar: planettest t=%.1f h=%.1f up.dot=%.4f ground=%d dir=%s"), Step * 0.1, Rel.Size() - P->Radius - 88.0,
						FVector::DotProduct(C->GetActorUpVector(), Rel.GetSafeNormal()), C->GetCharacterMovement()->IsMovingOnGround(), *Rel.GetSafeNormal().ToCompactString());
				}
				if (Step >= 450) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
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

// lunar.zonetest: vysaje jeden sektor kousek od základny (odměna + bliknutí do logu) a zkusí uložení prachu (velikost, načtení zpět).
// lunar.cleanall: vysaje celý Měsíc kromě sektoru pod hráčem potichu, pak i ten (poslední zóna = konec hry).
static FAutoConsoleCommandWithWorld GZoneTest(TEXT("lunar.zonetest"), TEXT("Clean one sector near the base and test the dust save"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
		if (!P) { UE_LOG(LogTemp, Display, TEXT("Lunar: zonetest no planet")); return; }
		const int32 S = P->SectorOfDir(FVector(0.35, 0.1, 0.93).GetSafeNormal());
		const double Before = P->GetRemainingDust();
		ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
		const double Cr = E ? E->GetCredits() : 0.0;
		P->CleanSector(S, false);
		TArray<uint8> Saved; P->ExportDust(Saved);
		const double After = P->GetRemainingDust();
		P->ImportDust(Saved);
		UE_LOG(LogTemp, Display, TEXT("Lunar: zonetest sector %d done=%d reward=%d dust %.1f -> %.1f kg save=%d bytes reload remaining %.1f credits before %.0f"), S, P->IsSectorDone(S), P->SectorReward(S), Before, After, Saved.Num(), P->GetRemainingDust(), Cr);
	}));

static FAutoConsoleCommandWithWorld GCleanAll(TEXT("lunar.cleanall"), TEXT("Clean the whole Moon (last sector under the player triggers the end)"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
		if (!P) { return; }
		const int32 Last = P->SectorOfDir(FVector(0.35, 0.1, 0.93).GetSafeNormal());
		P->CleanAllExcept(Last);
		P->CleanSector(Last, false);
		UE_LOG(LogTemp, Display, TEXT("Lunar: cleanall done %d / %d all=%d"), P->GetDoneCount(), P->GetLiveSectors(), P->IsAllClean());
	}));

// lunar.fleettest (headless): sloty nástrojů, hotová zóna s odměnou, uložení prachu, vozidlo před garáží, celý Měsíc = konec hry. Pak skončí.
static FAutoConsoleCommandWithWorld GFleetTest(TEXT("lunar.fleettest"), TEXT("Headless test of slots, zone reward, dust save, vehicle and the end"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!P || !E) { UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest missing planet")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			E->ToolOwned[2] = true; E->AssignSlot(1, 2); E->SelectSlot(1);
			UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest slots %d,%d active %d carried(3)=%d"), E->Slots[0], E->Slots[1], E->ActiveTool, E->IsCarried(3));
			const int32 S = P->SectorOfDir(FVector(0.35, 0.1, 0.93).GetSafeNormal());
			const double Cr = E->GetCredits();
			P->CleanSector(S, false);
			TArray<uint8> Saved; P->ExportDust(Saved);
			const double Rem = P->GetRemainingDust();
			P->ImportDust(Saved);
			UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest sector %d done=%d reward=%d save=%d bytes remaining %.1f -> %.1f"), S, P->IsSectorDone(S), P->SectorReward(S), Saved.Num(), Rem, P->GetRemainingDust());
			E->bVehicleOwned = true; E->bVehPlaced = false;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, P, E, Cr]()
			{
				int32 Veh = 0;
				for (ALunarVehicle* V : TActorRange<ALunarVehicle>(W)) { ++Veh; }
				UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest credits %.0f -> %.0f vehicles=%d capacity=%.0f"), Cr, E->GetCredits(), Veh, E->VehicleCapacity());
				E->AddCredits(100000.0); const bool bR1 = E->UpgradeRobotReach(); const int32 RL = E->RobotReachLevel;
				UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest robotreach ok=%d level=%d reach=%.0f cm"), bR1, RL, LunarRobot::Reach(RL));
				const int32 Last = P->SectorOfDir(FVector(-0.4, 0.3, 0.87).GetSafeNormal());
				P->CleanAllExcept(Last);
				const bool bBefore = E->bShowEnd;
				P->CleanSector(Last, false);
				W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, P, E, bBefore]()
				{
					UE_LOG(LogTemp, Display, TEXT("Lunar: fleettest end done %d / %d all=%d showEnd %d -> %d cleaned %.4f"), P->GetDoneCount(), P->GetLiveSectors(), P->IsAllClean(), bBefore, E->bShowEnd, P->GetCleanedFraction());
					if (!GIsEditor) { FPlatformMisc::RequestExit(false); }
				}), 1.f, false);
			}), 2.f, false);
		}), 8.f, false);
	}));

// lunar.shot [trench|base]: snímky obrazovky pro kontrolu vzhledu (potřebuje grafiku, ne -nullrhi). trench: vysaje cestičku kartáčkem a vyfotí ji;
// base: obejde základnu a vyfotí ji ze čtyř stran. Soubory: Saved/Screenshots/.../HighresScreenshot0000N.png.
static FAutoConsoleCommandWithWorldAndArgs GPShot(TEXT("lunar.pshot"), TEXT("Take screenshots: trench or base"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H;
		static int32 Step = 0;
		const bool bBase = Args.Num() > 0 && Args[0] == TEXT("base"), bArrows = Args.Num() > 0 && Args[0] == TEXT("arrows"), bFleet = Args.Num() > 0 && Args[0] == TEXT("fleet");
		const bool bHall = Args.Num() > 0 && Args[0] == TEXT("hall");
		Step = 0;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, bBase, bArrows, bFleet, bHall]()
		{
			++Step;
			AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0);
			if (!C || !P || !PC) { return; }
			auto Shot = [PC]() { PC->ConsoleCommand(TEXT("HighResShot 1600x900")); }; // přes viewport, jinak se snímek neuloží
			if (bHall) // 2x větší základna: tabule BATSIGNAL, výtah, NÁSTROJE s Pavlem, garáž zvenku a plakáty uvnitř, celek zvenku
			{
				struct FPose { double X, Y, Yaw; float Pitch; };
				static const FPose Poses[] = { { 0, 520, -90, 2 }, { -650, 450, -55, -10 }, { -560, 150, -90, 4 }, { 540, 120, -90, 4 }, { -1000, -150, 180, 4 }, { 2000, 3500, -90, 6 }, { 2000, 2180, -90, 2 } };
				const int32 K = (Step - 60) / 30, T = (Step - 60) % 30;
				if (Step < 60) { return; }
				if (K >= static_cast<int32>(UE_ARRAY_COUNT(Poses))) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
				if (T == 0)
				{
					C->SetActorLocationAndRotation(P->PoleTop() + FVector(Poses[K].X, Poses[K].Y, 100), FRotator(0, Poses[K].Yaw, 0));
					C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
					C->PlanetLookDown(Poses[K].Pitch);
				}
				if (T == 20) { Shot(); }
				return;
			}
			if (bFleet) // garáž s vozidlem, kontejner s pásem k přednímu vstupu a robotem, bliknutí hotové zóny, pohled z vozidla
			{
				struct FPose { double X, Y, Yaw; float Pitch; };
				static const FPose Poses[] = { { 1000, 2350, -90, 8 }, { 760, 2450, -140, 14 }, { 400, 2250, 80, 22 }, { 0, 0, 0, 0 }, { 300, 2500, 110, 35 } };
				const int32 K = (Step - 60) / 30, T = (Step - 60) % 30;
				ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
				ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
				if (Step < 60 || !E || !B) { return; }
				if (K >= static_cast<int32>(UE_ARRAY_COUNT(Poses))) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
				if (Step == 60)
				{
					C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0));
					E->bVehicleOwned = true; E->bVehPlaced = false; E->AddCredits(10000.0);
					const FVector O = P->PoleTop();
					const int32 Ct = B->AddSeg(O + FVector(190, 2010, 0), FVector(0, -1, 0), 3); // kontejner venku, pás k přednímu vstupu
					for (int32 I = 0; I < 15; ++I) { B->AddSeg(O + FVector(190, 1910 - 100 * I, 0), FVector(0, -1, 0)); }
					B->ContainerAdd(Ct, 120.0);
					for (ALunarRobots* R : TActorRange<ALunarRobots>(W)) { R->Add(B->ContainerPos(Ct), 6.f); R->Add(B->ContainerPos(Ct), 30.f); }
				}
				if (K == 2 && T == 0) { P->CleanSector(P->SectorAt(P->PoleTop() + FVector(500, 2900, 0)), false); } // zelené bliknutí
				if (K == 3 && T == 0) // nasednout do vozidla
				{
					for (ALunarVehicle* V : TActorRange<ALunarVehicle>(W)) { C->EnterVehicleFor(V, E); break; }
				}
				if (T == 0 && K != 3)
				{
					C->SetActorLocationAndRotation(P->PoleTop() + FVector(Poses[K].X, Poses[K].Y, 100), FRotator(0, Poses[K].Yaw, 0));
					C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
					C->PlanetLookDown(Poses[K].Pitch);
				}
				if (T == (K == 2 ? 9 : 20)) { Shot(); }
				return;
			}
			if (bArrows) // kontrola směru šipek: rovně +X, rovně +Y, zatáčka doprava (+X na +Y); pohled shora, nahoře na snímku je +X
			{
				if (Step == 60)
				{
					C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0));
					if (ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr)
					{
						const FVector O = P->PoleTop();
						B->AddSeg(O + FVector(2900, -70, 0), FVector(1, 0, 0));
						B->AddSeg(O + FVector(2780, 20, 0), FVector(1, 0, 0), 2); // lis
						B->AddSeg(O + FVector(2900, 70, 0), FVector(0, 1, 0));
						B->AddSeg(O + FVector(2750, -300, 0), FVector(1, 0, 0));
						B->AddSeg(O + FVector(2850, -300, 0), FVector(1, 0, 0), 1);
						B->AddSeg(O + FVector(2850, -200, 0), FVector(0, 1, 0));
					}
					C->SetActorLocationAndRotation(P->PoleTop() + FVector(2680, -150, 100), FRotator(0, 0, 0));
					C->PlanetLookDown(38.f);
				}
				if (Step == 90) { Shot(); }
				if (Step == 120) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
				return;
			}
			if (bBase) // pózy kolem základny (cm od PoleTop, otočení, sklon pohledu); každá 3 s, snímek po 2 s
			{
				struct FPose { double X, Y, Yaw; float Pitch; };
				static const FPose Poses[] = { { 0, 50, 0, 3 }, { 0, 50, 180, 3 }, { 0, 120, -90, 8 }, { 0, 1500, -90, 6 }, { 1700, 1300, -140, 8 }, { -300, -1450, 75, 6 }, { -1800, 300, -10, 8 }, { 160, -1250, 100, 18 } };
				const int32 K = (Step - 60) / 30, T = (Step - 60) % 30;
				if (Step < 60) { return; }
				if (K >= static_cast<int32>(UE_ARRAY_COUNT(Poses))) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
				if (T == 0)
				{
					if (K == 0) { C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0)); }
					if (K == 7) { for (ALunarBelts* B : TActorRange<ALunarBelts>(W)) { B->PutCanister(P->PoleTop() + FVector(0, -1000, 0), 5.0); B->PutCanister(P->PoleTop() + FVector(0, -1080, 0), 5.0); } }
					if (K == 0) // pás od vstupu přijímače ven se dvěma kanystry (kontrola šipek a velikosti)
					{
						if (ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr)
						{
							for (int32 I = 0; I < 6; ++I) { B->AddSeg(P->PoleTop() + FVector(0, -510 - 100 * I, 0), FVector(0, 1, 0)); }
						}
					}
					C->SetActorLocationAndRotation(P->PoleTop() + FVector(Poses[K].X, Poses[K].Y, 100), FRotator(0, Poses[K].Yaw, 0));
					C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
					C->PlanetLookDown(Poses[K].Pitch);
				}
				if (T == 20) { Shot(); }
				return;
			}
			// trench: za plošinou (y = -21 m) jde po přímce k -Y a vysává pruh 30 x 12 cm; pak pohled zpět na stopu
			if (Step == 60) { C->EnterPlanet(P, FVector(0, 0, 1), FVector(1, 0, 0)); }
			if (Step == 62 || (Step > 80 && Step <= 160)) { C->SetActorLocationAndRotation(P->PoleTop() + FVector(0, -2100 - 4.0 * FMath::Max(0, Step - 80), 100), FRotator(0, -90, 0)); C->PlanetLookDown(40.f); }
			if (Step == 75) { Shot(); } // nedotčený prach
			if (Step > 80 && Step <= 160)
			{
				FVector Loc; FRotator Rot; PC->GetPlayerViewPoint(Loc, Rot);
				double Got = 0.0; FVector Pt;
				P->VacuumAtView(Loc, Rot.Vector(), FRotationMatrix(Rot).GetScaledAxis(EAxis::Y), 30.0, 12.0, 450.0, 100.0, Got, Pt);
			}
			if (Step == 170) { C->SetActorLocationAndRotation(P->PoleTop() + FVector(40, -2850, 100), FRotator(0, 90, 0)); C->PlanetLookDown(30.f); }
			if (Step == 190) { Shot(); }
			if (Step == 200) { C->SetActorLocationAndRotation(P->PoleTop() + FVector(-60, -2420, 100), FRotator(0, 0, 0)); C->PlanetLookDown(55.f); }
			if (Step == 220) { Shot(); }
			if (Step >= 240) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			if (Step >= 320) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 0.1f, true);
	}));
