// Lunar Dust Co. - the whole ground: a sparse voxel world, 300 x 200 m, 50 m deep, dug in 2.5 cm voxels.
// Everything starts solid and is NOT stored; only dug voxels are. The untouched surface is drawn by big flat tiles (with collision);
// chunks that contain dug voxels draw themselves (walls + their own top faces) and the tile leaves them out.
// Dust is the top DustDepth voxel layers of the ground: the vacuum (LMB) sucks them anywhere. Under it is a 1 m hard crust that only the
// three dig spots (5 x 5 m, one per location) go through; deeper than 1 m the drill can go sideways in any direction.
// Dust settles back per 25 cm cell (10 x 10 voxel columns): when the cell's counter overflows, one voxel layer is laid on every column.
// The map is split into 3 locations (base, surroundings, crater) that are unlocked one by one; a locked location cannot be dug or vacuumed.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LunarTerrain.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class MYPROJECT_API ALunarTerrain : public AActor
{
	GENERATED_BODY()
public:
	ALunarTerrain();

	static constexpr float V = 2.5f;       // voxel edge, cm
	static constexpr int32 NX = 12000;     // 300 m
	static constexpr int32 NY = 8000;      // 200 m
	static constexpr int32 NZ = 2000;      // 50 m deep
	static constexpr int32 C = 16;         // chunk = 16 voxels (40 cm)
	static constexpr int32 SedCell = 10;   // sediment cell = 10 voxels = 25 cm
	static constexpr int32 TileChunks = 50; // surface tile = 50 chunks = 20 m
	static constexpr int32 DustDepth = 2;  // the top 2 voxel layers (5 cm) are loose dust the vacuum can take
	static constexpr int32 CrustDepth = 40; // under the dust 1 m of hard crust keeps the surface walkable; only the dig spots go through it

	/** Seconds one sediment layer (one voxel on every column of a 25 cm cell) needs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float SecondsPerLayer = 6.f;

	/** Dust one voxel is worth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dust")
	double DustPerVoxel = 0.02;

	/** Location (0 base, 1 surroundings, 2 crater) of a world position. */
	static int32 RegionOf(double WorldX, double WorldY);
	bool bOpen[3] = { true, false, false }; // unlocked locations (set from the dust zones)
	/** Set when the last dig / vacuum aimed at a locked location. */
	bool bLastLocked = false;
	/** Set when the last dig hit the hard crust outside a dig spot. */
	bool bLastCrust = false;
	/** One of the three 5 x 5 m dig spots (one per location), the only way through the crust. */
	static bool InDigSpot(double WorldX, double WorldY);

	/** Digs a Width x Width x Width bit of voxels (2.5 cm each) where the view ray hits the terrain (reach 2.5 m).
	 *  Stops when the dust would exceed MaxDust (backpack). Returns true if anything was dug. Deeper voxels give more dust. */
	bool DigAtView(const FVector& Eye, const FVector& Dir, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels);

	/** Vacuum: takes up to Budget dust from the top dust layers around the aimed point (radius 60 cm). True when it has a target. */
	bool VacuumAtView(const FVector& Eye, const FVector& Dir, double Budget, double& OutDust, FVector& OutPoint);

	bool IsDug(int32 X, int32 Y, int32 Z) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** voxel solid but never diggable (world border, bottom layer, locked location) */
	bool IsProtected(int32 X, int32 Y, int32 Z) const;
	bool DigVoxel(int32 X, int32 Y, int32 Z);
	void FillVoxel(int32 X, int32 Y, int32 Z); // sediment: dug -> solid again
	void MarkDirty(int32 X, int32 Y, int32 Z);
	void BuildChunk(const FIntVector& CC);
	void BuildTile(const FIntPoint& T);
	void TileOf(const FIntVector& CC);
	FIntVector ToVoxel(const FVector& World) const;

	TMap<FIntVector, TSet<int32>> Dug; // chunk -> local indices of dug voxels
	TSet<FIntVector> Dirty;
	TSet<FIntPoint> DirtyTiles;
	TMap<FIntPoint, float> Sediment;   // 25 cm cell -> collected sediment (1.0 = one layer)
	float SedTimer = 0.f, ZoneTimer = 0.f;
	double VacCarry = 0.0;
	UPROPERTY()
	TMap<FIntVector, UProceduralMeshComponent*> Meshes;
	UPROPERTY()
	TMap<FIntPoint, UProceduralMeshComponent*> Tiles;
	UPROPERTY()
	UMaterialInstanceDynamic* Mat = nullptr;
};
