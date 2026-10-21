// Lunar Dust Co. - the whole ground: a sparse voxel world, 300 x 200 m, 50 m deep, dug in 5 cm voxels.
// Everything starts solid and is NOT stored; only dug voxels are. The untouched surface is drawn by big flat tiles (with collision);
// chunks that contain dug voxels draw themselves (walls + their own top faces) and the tile leaves them out.
// Dust settles EVERYWHERE on a grid of 25 cm cells (a thin layer drawn above the ground, thicker = more dust); the vacuum (LMB) and the
// drones take it from the cells. Under the dust is a 1 m hard crust that only the three dig spots (5 x 5 m, one per location) go through;
// deeper than 1 m the drill goes sideways too. A 25 cm cell over a hole stays a 25 cm cell: its dust is laid into the hole below it
// as layers of the small 5 cm voxels until the hole is full again.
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

	static constexpr float V = 5.f;        // voxel edge, cm (the drill takes one 5 cm cube at a time)
	static constexpr int32 NX = 6000;      // 300 m
	static constexpr int32 NY = 4000;      // 200 m
	static constexpr int32 NZ = 1000;      // 50 m deep
	static constexpr int32 C = 16;         // chunk = 16 voxels (80 cm)
	static constexpr int32 SedCell = 5;    // dust cell = 5 voxels = 25 cm
	static constexpr int32 TileChunks = 25; // surface tile = 25 chunks = 20 m
	static constexpr int32 NCX = NX / SedCell; // 1200 dust cells along X
	static constexpr int32 NCY = NY / SedCell; // 800 dust cells along Y
	static constexpr int32 TileCells = TileChunks * C / SedCell; // 80 dust cells per 20 m surface tile
	static constexpr int32 CrustDepth = 20; // under the dust 1 m of hard crust keeps the surface walkable; only the dig spots go through it

	/** Seconds an empty 25 cm cell needs to fill up with dust again (over a hole: 2 voxel layers). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float FillSeconds = 600.f; // 10 minutes: the player has to move on and automate

	/** Dust in a full 25 cm cell. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float MaxCellDust = 4.f;

	/** Drawn thickness of a full dust layer, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float DustHeight = 25.f;

	/** Dust one voxel is worth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dust")
	double DustPerVoxel = 0.16;

	/** Location (0 base, 1 surroundings, 2 crater) of a world position, -1 outside all of them. */
	static int32 RegionOf(double WorldX, double WorldY);
	bool bOpen[3] = { true, false, false }; // unlocked locations (set from the dust zones)
	bool IsOpenAt(double WorldX, double WorldY) const { const int32 R = RegionOf(WorldX, WorldY); return R >= 0 && bOpen[R]; }
	/** Set when the last dig / vacuum aimed at a locked location. */
	bool bLastLocked = false;
	/** Set when the last dig hit the hard crust outside a dig spot. */
	bool bLastCrust = false;
	/** One of the three 5 x 5 m dig spots (one per location), the only way through the crust. */
	static bool InDigSpot(double WorldX, double WorldY);

	/** Digs a Width x Width x Width bit of voxels (5 cm each) where the view ray hits the terrain (reach 2.5 m).
	 *  Stops when the dust would exceed MaxDust (backpack). Returns true if anything was dug. Deeper voxels give more dust. */
	bool DigAtView(const FVector& Eye, const FVector& Dir, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels);

	/** Vacuum: takes up to Budget dust from the aimed 25 cm cell, then its 8 neighbours. True when it got some dust. */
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
	TArray<float> CellDust;            // dust on every 25 cm cell (0..MaxCellDust), index Y * NCX + X
	TSet<FIntPoint> PitCells;          // cells with a hole at the surface: their dust goes into the hole
	TSet<FIntPoint> DirtyDust;         // surface tiles whose dust layer must be redrawn
	TArray<int8> CellRegion;           // location of every cell (-1 = none: no dust ever)
	bool bDusted[3] = { false, false, false }; // a location gets its dust the moment it opens
	void MarkDust(int32 CX, int32 CY); // the tile of the cell and of its neighbours (their side walls) must be redrawn
	TArray<TWeakObjectPtr<AActor>> Barriers;
	/** Blue see-through walls (up to the sky) around the unlocked locations. */
	void BuildBarriers();
	int32 DustLevel(int32 CX, int32 CY) const; // 0..8, what is drawn
	void BuildDustTile(const FIntPoint& T);
	float SedTimer = 0.f, ZoneTimer = 0.f;
	UPROPERTY()
	TMap<FIntVector, UProceduralMeshComponent*> Meshes;
	UPROPERTY()
	TMap<FIntPoint, UProceduralMeshComponent*> Tiles;
	UPROPERTY()
	TMap<FIntPoint, UProceduralMeshComponent*> DustTiles;
	UPROPERTY()
	UMaterialInstanceDynamic* Mat = nullptr;
	UPROPERTY()
	UMaterialInstanceDynamic* MatDust = nullptr;
};
