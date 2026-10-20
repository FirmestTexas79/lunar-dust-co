// Lunar Dust Co. - the diggable ground: a sparse voxel world, 300 x 200 m, 50 m deep, dug in 2.5 cm voxels.
// Everything starts solid and is NOT stored; only dug voxels are. Meshes (with collision) exist only around dug voxels.
// Rules: the top 1 m outside the 5x5 m dig zones is a protected slab (static boxes) so the surface stays walkable;
// inside a zone you may dig from the top, anywhere else only deeper than 1 m (tunnels between locations).
// Dust settles back per 25 cm cell (10 x 10 voxel columns): when the cell's counter overflows, one voxel layer is laid on every column.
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
	static constexpr int32 TopProtected = 40; // 1 m
	static constexpr int32 ZoneVox = 200;     // 5 m
	static constexpr int32 SedCell = 10;      // sediment cell = 10 voxels = 25 cm

	/** Seconds one sediment layer (one voxel on every column of a 25 cm cell) needs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float SecondsPerLayer = 6.f;

	/** Voxel corner (x, y) of dig zone I (0..2) and its rectangle in world cm. */
	static FIntPoint ZoneMin(int32 I);
	static FBox2D ZoneRect(int32 I);

	/** Digs a Width x Width x Width bit of voxels (2.5 cm each) where the view ray hits the terrain (reach 2.5 m).
	 *  Stops when the dust would exceed MaxDust (backpack). Returns true if anything was dug. Deeper voxels give more dust. */
	bool DigAtView(const FVector& Eye, const FVector& Dir, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels);

	bool IsDug(int32 X, int32 Y, int32 Z) const;
	bool InZone(int32 X, int32 Y) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** voxel solid but never diggable (top slab outside zones, world border, bottom layer) */
	bool IsProtected(int32 X, int32 Y, int32 Z) const;
	bool DigVoxel(int32 X, int32 Y, int32 Z);
	void FillVoxel(int32 X, int32 Y, int32 Z); // sediment: dug -> solid again
	void MarkDirty(int32 X, int32 Y, int32 Z);
	void BuildChunk(const FIntVector& CC);
	FIntVector ToVoxel(const FVector& World) const;

	TMap<FIntVector, TSet<int32>> Dug; // chunk -> local indices of dug voxels
	TSet<FIntVector> Dirty;
	TMap<FIntPoint, float> Sediment;   // 25 cm cell -> collected sediment (1.0 = one layer)
	float SedTimer = 0.f;
	UPROPERTY()
	TMap<FIntVector, UProceduralMeshComponent*> Meshes;
	UPROPERTY()
	UMaterialInstanceDynamic* Mat = nullptr;
};
