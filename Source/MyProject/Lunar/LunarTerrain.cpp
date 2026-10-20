#include "Lunar/LunarTerrain.h"
#include "Lunar/LunarTypes.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

namespace
{
	int32 FloorDiv(int32 A, int32 B) { return FMath::FloorToInt(static_cast<float>(A) / B); }
}

ALunarTerrain::ALunarTerrain()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FIntPoint ALunarTerrain::ZoneMin(int32 I)
{
	const FVector2D Ctr = LunarArena::ZoneCenter[I];
	return FIntPoint(FMath::RoundToInt((Ctr.X - 250.0 - LunarArena::WorldMinX) / V), FMath::RoundToInt((Ctr.Y - 250.0 - LunarArena::WorldMinY) / V));
}

FBox2D ALunarTerrain::ZoneRect(int32 I)
{
	const FIntPoint M = ZoneMin(I);
	const FVector2D Min(LunarArena::WorldMinX + M.X * V, LunarArena::WorldMinY + M.Y * V);
	return FBox2D(Min, Min + FVector2D(ZoneVox * V, ZoneVox * V));
}

bool ALunarTerrain::InZone(int32 X, int32 Y) const
{
	for (int32 I = 0; I < 3; ++I)
	{
		const FIntPoint M = ZoneMin(I);
		if (X >= M.X && X < M.X + ZoneVox && Y >= M.Y && Y < M.Y + ZoneVox) { return true; }
	}
	return false;
}

bool ALunarTerrain::IsProtected(int32 X, int32 Y, int32 Z) const
{
	if (X < 0 || X >= NX || Y < 0 || Y >= NY || Z >= NZ - 1) { return true; }
	return Z < TopProtected && !InZone(X, Y);
}

bool ALunarTerrain::IsDug(int32 X, int32 Y, int32 Z) const
{
	const TSet<int32>* S = Dug.Find(FIntVector(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C)));
	return S && S->Contains((Z - FloorDiv(Z, C) * C) * C * C + (Y - FloorDiv(Y, C) * C) * C + (X - FloorDiv(X, C) * C));
}

FIntVector ALunarTerrain::ToVoxel(const FVector& W) const
{
	const FVector L = W - GetActorLocation();
	return FIntVector(FMath::FloorToInt(L.X / V), FMath::FloorToInt(L.Y / V), FMath::FloorToInt(-L.Z / V));
}

void ALunarTerrain::MarkDirty(int32 X, int32 Y, int32 Z)
{
	Dirty.Add(FIntVector(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C)));
}

bool ALunarTerrain::DigVoxel(int32 X, int32 Y, int32 Z)
{
	if (Z < 0 || IsProtected(X, Y, Z) || IsDug(X, Y, Z)) { return false; }
	const FIntVector CC(FloorDiv(X, C), FloorDiv(Y, C), FloorDiv(Z, C));
	Dug.FindOrAdd(CC).Add((Z - CC.Z * C) * C * C + (Y - CC.Y * C) * C + (X - CC.X * C));
	// the chunk itself and the chunks of the six neighbours (their faces next to this voxel change)
	MarkDirty(X, Y, Z); MarkDirty(X + 1, Y, Z); MarkDirty(X - 1, Y, Z); MarkDirty(X, Y + 1, Z); MarkDirty(X, Y - 1, Z); MarkDirty(X, Y, Z + 1); MarkDirty(X, Y, Z - 1);
	return true;
}

bool ALunarTerrain::DigAtView(const FVector& Eye, const FVector& Dir, const FVector& Feet, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels)
{
	OutDust = 0.0; OutVoxels = 0;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Dig), true); // complex: the chunk meshes only have triangle collision
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 400.f, ECC_Visibility, Params) || Hit.GetActor() != this) { return false; }
	const FIntVector Vx = ToVoxel(Hit.ImpactPoint - Hit.ImpactNormal * (V * 0.5f));
	const int32 H0 = Width / 2;
	FIntVector Min, Size;
	if (FMath::Abs(Dir.Z) > 0.6f) { Size = FIntVector(Width, Width, Width); Min = FIntVector(Vx.X - H0, Vx.Y - H0, Dir.Z < 0.f ? Vx.Z : Vx.Z - Width + 1); }
	else
	{
		const int32 Fz = ToVoxel(Feet + FVector(0, 0, 2.f)).Z; // the voxel row the feet stand in
		Size = FIntVector(Width, Width, 8);
		Min = FIntVector(Vx.X - H0, Vx.Y - H0, Fz - 7);
	}
	for (int32 Z = Min.Z; Z < Min.Z + Size.Z; ++Z)
	{
		for (int32 Y = Min.Y; Y < Min.Y + Size.Y; ++Y)
		{
			for (int32 X = Min.X; X < Min.X + Size.X; ++X)
			{
				if (Z < 0 || IsProtected(X, Y, Z) || IsDug(X, Y, Z)) { continue; }
				const double Dust = 0.02 * (1.0 + Z * V / 1000.0); // ponytail: +100 % per 10 m depth
				if (OutDust + Dust > MaxDust) { return OutVoxels > 0; }
				DigVoxel(X, Y, Z);
				OutDust += Dust; ++OutVoxels;
			}
		}
	}
	return OutVoxels > 0;
}

void ALunarTerrain::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Mat = UMaterialInstanceDynamic::Create(Base, this);
		Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.34f, 0.32f, 0.30f));
	}
	for (int32 I = 0; I < 3; ++I) // the zone surfaces need their top faces
	{
		const FIntPoint M = ZoneMin(I);
		for (int32 CY = FloorDiv(M.Y, C); CY <= FloorDiv(M.Y + ZoneVox - 1, C); ++CY)
		{
			for (int32 CX = FloorDiv(M.X, C); CX <= FloorDiv(M.X + ZoneVox - 1, C); ++CX) { Dirty.Add(FIntVector(CX, CY, 0)); }
		}
	}
}

void ALunarTerrain::Tick(float Dt)
{
	Super::Tick(Dt);
	int32 Budget = 4; // chunk rebuilds per frame
	for (auto It = Dirty.CreateIterator(); It && Budget > 0; ++It, --Budget)
	{
		BuildChunk(*It);
		It.RemoveCurrent();
	}
}

void ALunarTerrain::BuildChunk(const FIntVector& CC)
{
	TArray<FVector> Vtx, Nrm;
	TArray<int32> Tri;
	// A square face on a voxel boundary, wound clockwise seen from its normal side (UE is left-handed).
	auto Quad = [&](FVector O, int32 Axis, int32 NSign)
	{
		FVector U(0.0), W(0.0), N(0.0);
		U[(Axis + 1) % 3] = V; W[(Axis + 2) % 3] = V; N[Axis] = NSign;
		FVector Q[4] = { O, O + U, O + U + W, O + W };
		if (NSign < 0) { Q[1] = O + W; Q[3] = O + U; }
		const int32 B = Vtx.Num();
		for (const FVector& P : Q) { Vtx.Add(P); Nrm.Add(N); }
		Tri.Append({ B, B + 1, B + 2, B, B + 2, B + 3 });
	};
	// Does the voxel next to a dug one need a wall face? (solid and diggable, or the world border / bottom; not air, not the surface slab)
	auto Wall = [&](int32 X, int32 Y, int32 Z)
	{
		if (Z < 0 || IsDug(X, Y, Z)) { return false; }
		if (X < 0 || X >= NX || Y < 0 || Y >= NY || Z >= NZ - 1) { return true; }
		return !IsProtected(X, Y, Z);
	};
	struct FDir { int32 DX, DY, DZ, Axis, Sign; };
	static const FDir Dirs[6] = { { 1, 0, 0, 0, 1 }, { -1, 0, 0, 0, -1 }, { 0, 1, 0, 1, 1 }, { 0, -1, 0, 1, -1 }, { 0, 0, 1, 2, -1 }, { 0, 0, -1, 2, 1 } };

	if (const TSet<int32>* S = Dug.Find(CC))
	{
		for (const int32 Idx : *S)
		{
			const int32 X = CC.X * C + Idx % C, Y = CC.Y * C + (Idx / C) % C, Z = CC.Z * C + Idx / (C * C);
			for (const FDir& D : Dirs)
			{
				if (!Wall(X + D.DX, Y + D.DY, Z + D.DZ)) { continue; }
				FVector O(X * V, Y * V, -(Z + 1) * V); // min corner of the dug voxel
				O[D.Axis] += D.Sign > 0 ? V : 0.f;
				Quad(O, D.Axis, -D.Sign);
			}
		}
	}
	if (CC.Z == 0) // the untouched surface inside a zone
	{
		for (int32 LY = 0; LY < C; ++LY)
		{
			for (int32 LX = 0; LX < C; ++LX)
			{
				const int32 X = CC.X * C + LX, Y = CC.Y * C + LY;
				if (InZone(X, Y) && !IsDug(X, Y, 0)) { Quad(FVector(X * V, Y * V, 0.0), 2, 1); }
			}
		}
	}

	if (Vtx.Num() > 0) { UE_LOG(LogTemp, Display, TEXT("Lunar: terrain chunk %d,%d,%d built, %d verts"), CC.X, CC.Y, CC.Z, Vtx.Num()); }
	UProceduralMeshComponent** Found = Meshes.Find(CC);
	if (!Found)
	{
		if (Vtx.Num() == 0) { return; }
		UProceduralMeshComponent* PM = NewObject<UProceduralMeshComponent>(this);
		PM->SetupAttachment(RootComponent);
		PM->bUseAsyncCooking = true;
		PM->bUseComplexAsSimpleCollision = true;
		PM->SetCastShadow(true);
		PM->RegisterComponent();
		PM->SetRelativeLocation(FVector::ZeroVector);
		if (Mat) { PM->SetMaterial(0, Mat); }
		Found = &Meshes.Add(CC, PM);
	}
	if (Vtx.Num() == 0) { (*Found)->ClearMeshSection(0); return; }
	(*Found)->CreateMeshSection(0, Vtx, Tri, Nrm, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
}
// lunar.digtest: after 4 s digs 12 bits straight down in the middle of zone 1, then a sideways tunnel, logs what happened and quits (headless check).
static FAutoConsoleCommandWithWorld GDigTest(TEXT("lunar.digtest"), TEXT("Digs a test shaft and tunnel in zone 1 and exits"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(W))
			{
				const FBox2D Z = ALunarTerrain::ZoneRect(0);
				const FVector Mid(Z.GetCenter().X, Z.GetCenter().Y, LunarArena::Floor.Z);
				int32 Total = 0; double Dust = 0.0;
				for (int32 i = 0; i < 12; ++i)
				{
					double D = 0.0; int32 N = 0;
					if (T->DigAtView(Mid + FVector(0, 0, 200), FVector(0, 0, -1), Mid, 3, 1000.0, D, N)) { Total += N; Dust += D; }
				}
				UE_LOG(LogTemp, Display, TEXT("Lunar: digtest shaft dug %d voxels, %.2f dust"), Total, Dust);
			}
			FTimerHandle H2;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([]() { FPlatformMisc::RequestExit(false); }), 3.f, false);
		}), 4.f, false);
	}));