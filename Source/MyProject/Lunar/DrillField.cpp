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
	// Dust slowly settles back into the holes: ~20 random columns per 0.5 s, each that is dug grows by one voxel.
	// Under open sky it settles at full speed; under a roof (anything blocking a ray straight up) only 1 in 5 tries counts.
	Settle += Dt;
	if (Settle < 0.5f) { return; }
	Settle = 0.f;
	bool bAny = false;
	for (int32 K = 0; K < 20; ++K)
	{
		const int32 I = FMath::RandRange(0, N * N - 1);
		if (H[I] >= MaxH) { continue; }
		const FVector Top = GetActorLocation() + FVector((I % N - N / 2 + 0.5f) * Voxel, (I / N - N / 2 + 0.5f) * Voxel, H[I] * Voxel + 1.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(Settle), false, this);
		const bool bRoof = GetWorld()->LineTraceSingleByChannel(Hit, Top, Top + FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params);
		if (bRoof && FMath::FRand() > 0.2f) { continue; }
		++H[I]; Refresh(I); bAny = true;
	}
	if (bAny) { Cubes->MarkRenderStateDirty(); }
}