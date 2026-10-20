#include "Lunar/DrillField.h"
#include "Lunar/LunarVisual.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADrillField::ADrillField()
{
	PrimaryActorTick.bCanEverTick = true;
	Cubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Cubes"));
	RootComponent = Cubes;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Cubes->SetStaticMesh(Cube.Object); }
	Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision); // ponytail: the patch has no collision, you stand in it; digging is a ray march over the heights
	Cubes->SetCastShadow(false);
	H.Init(MaxH, N * N);
	TileAcc.Init(0.f, Tiles * Tiles);
	TileRoof.Init(0, Tiles * Tiles);
}

void ADrillField::Refresh(int32 I)
{
	const int32 X = I % N, Y = I / N;
	const float Hc = H[I] * Voxel;
	const FVector Pos = GetActorLocation() + FVector((X - N / 2 + 0.5f) * Voxel, (Y - N / 2 + 0.5f) * Voxel, Hc * 0.5f);
	const FVector Scale(Voxel / 100.f, Voxel / 100.f, FMath::Max(Hc, 0.001f) / 100.f);
	Cubes->UpdateInstanceTransform(I, FTransform(FRotator::ZeroRotator, Pos, H[I] ? Scale : FVector::ZeroVector), true, false, true);
}

void ADrillField::BeginPlay()
{
	Super::BeginPlay();
	LunarVisual::Tint(Cubes, FLinearColor(0.38f, 0.36f, 0.34f));
	for (int32 I = 0; I < N * N; ++I) { Cubes->AddInstance(FTransform::Identity); Refresh(I); }
	Cubes->MarkRenderStateDirty();
}

int32 ADrillField::Drill(const FVector& Eye, const FVector& Dir, int32 Width, int32 Depth, int32 MaxVoxels)
{
	// March the view ray in 1 cm steps until it is inside a column that still has height.
	const FVector Loc = GetActorLocation();
	int32 CX = -1, CY = -1;
	for (float D = 0.f; D < 350.f; D += 1.f)
	{
		const FVector L = Eye + Dir * D - Loc;
		const int32 X = FMath::FloorToInt(L.X / Voxel) + N / 2, Y = FMath::FloorToInt(L.Y / Voxel) + N / 2;
		if (X >= 0 && X < N && Y >= 0 && Y < N && L.Z >= 0.f && L.Z <= H[Y * N + X] * Voxel) { CX = X; CY = Y; break; }
	}
	if (CX < 0) { return 0; }
	int32 Removed = 0;
	for (int32 DY = 0; DY < Width; ++DY)
	{
		for (int32 DX = 0; DX < Width; ++DX)
		{
			const int32 X = CX - Width / 2 + DX, Y = CY - Width / 2 + DY;
			if (X < 0 || X >= N || Y < 0 || Y >= N) { continue; }
			const int32 I = Y * N + X;
			const int32 Take = FMath::Min3<int32>(Depth, H[I], MaxVoxels - Removed);
			if (Take <= 0) { continue; }
			H[I] -= Take; Removed += Take; Refresh(I);
		}
	}
	if (Removed > 0) { Cubes->MarkRenderStateDirty(); }
	return Removed;
}

void ADrillField::Tick(float Dt)
{
	Super::Tick(Dt);
	// Sediment per 20 x 20 cm tile: every tile with a deficit collects dust (open sky full speed, roofed slower). When its
	// counter passes 1, a layer of one voxel is laid on EVERY column of the tile (so a zigzag floor stays zigzag, just higher).
	Settle += Dt;
	if (Settle < 0.5f) { return; }
	const float Step = Settle;
	Settle = 0.f;
	RoofTimer -= Step;
	const bool bRecheck = RoofTimer <= 0.f;
	if (bRecheck) { RoofTimer = 10.f; }
	bool bAny = false;
	for (int32 T = 0; T < Tiles * Tiles; ++T)
	{
		const int32 TX = T % Tiles, TY = T / Tiles;
		if (bRecheck)
		{
			const FVector Top = GetActorLocation() + FVector(((TX + 0.5f) * TileCols - N / 2) * Voxel, ((TY + 0.5f) * TileCols - N / 2) * Voxel, MaxH * Voxel + 1.f);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(Sediment), false, this);
			TileRoof[T] = GetWorld()->LineTraceSingleByChannel(Hit, Top, Top + FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params) ? 1 : 0;
		}
		bool bDeficit = false;
		for (int32 CY = 0; CY < TileCols && !bDeficit; ++CY)
		{
			for (int32 CX = 0; CX < TileCols; ++CX) { if (H[(TY * TileCols + CY) * N + TX * TileCols + CX] < MaxH) { bDeficit = true; break; } }
		}
		if (!bDeficit) { TileAcc[T] = 0.f; continue; }
		TileAcc[T] += Step / FMath::Max(0.1f, SecondsPerLayer) * (TileRoof[T] ? RoofFactor : 1.f);
		if (TileAcc[T] < 1.f) { continue; }
		TileAcc[T] -= 1.f;
		for (int32 CY = 0; CY < TileCols; ++CY)
		{
			for (int32 CX = 0; CX < TileCols; ++CX)
			{
				const int32 I = (TY * TileCols + CY) * N + TX * TileCols + CX;
				if (H[I] < MaxH) { ++H[I]; Refresh(I); }
			}
		}
		bAny = true;
	}
	if (bAny) { Cubes->MarkRenderStateDirty(); }
}