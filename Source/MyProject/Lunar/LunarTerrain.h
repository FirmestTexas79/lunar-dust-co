// Lunar Dust Co. - the diggable ground: a sparse voxel world, 25 cm voxels, 300 x 200 m, 50 m deep.
// Everything starts solid and is NOT stored; only dug voxels are. Meshes (with collision) exist only around dug voxels.
// Rules: the top 1 m outside the 5x5 m dig zones is a protected slab (static boxes) so the surface stays walkable;
// inside a zone you may dig from the top, anywhere else only deeper than 1 m (tunnels between locations).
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

	static constexpr float V = 25.f;                       // voxel edge, cm
	static constexpr int32 NX = 1200; // 300 m
	static constexpr int32 NY = 800;  // 200 m
	static constexpr int32 NZ = 200;  // 50 m deep
	static constexpr int32 C = 10;                         // chunk = 10 voxels (2.5 m)
	static constexpr int32 TopProtected = 4;               // 1 m
	static constexpr int32 ZoneVox = 20;                   // 5 m

	/** Voxel corner (x, y) of dig zone I (0..2) and its rectangle in world cm. */
	static FIntPoint ZoneMin(int32 I);
	static FBox2D ZoneRect(int32 I);

	/** Digs where the view ray hits this terrain: a Width x Width x Width bit when looking up/down, a Width wide, 2 m high tunnel (from the player's feet) when looking sideways.
	 *  Stops when the dust would exceed MaxDust (backpack). Returns true if anything was dug. Deeper voxels give more dust. */
	bool DigAtView(const FVector& Eye, const FVector& Dir, const FVector& Feet, int32 Width, double MaxDust, double& OutDust, int32& OutVoxels);

	bool IsDug(int32 X, int32 Y, int32 Z) const;
	bool InZone(int32 X, int32 Y) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** voxel solid but never diggable (top slab outside zones, world border, bottom layer) */
	bool IsProtected(int32 X, int32 Y, int32 Z) const;
	bool DigVoxel(int32 X, int32 Y, int32 Z);
	void MarkDirty(int32 X, int32 Y, int32 Z);
	void BuildChunk(const FIntVector& CC);
	FIntVector ToVoxel(const FVector& World) const;

	TMap<FIntVector, TSet<int32>> Dug; // chunk -> local indices of dug voxels
	TSet<FIntVector> Dirty;
	UPROPERTY()
	TMap<FIntVector, UProceduralMeshComponent*> Meshes;
	UPROPERTY()
	UMaterialInstanceDynamic* Mat = nullptr;
};