// Lunar Dust Co. - a patch of regolith made of 2.5 cm voxel columns that the hand drill digs away.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DrillField.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ADrillField : public AActor
{
	GENERATED_BODY()
public:
	ADrillField();

	static constexpr int32 N = 80;       // columns per side (80 x 2.5 cm = 2 m)
	static constexpr int32 MaxH = 12;    // voxels per column (30 cm)
	static constexpr float Voxel = 2.5f; // cm
	static constexpr int32 TileCols = 8;       // sediment tile = 8 x 8 columns = 20 x 20 cm
	static constexpr int32 Tiles = N / TileCols; // tiles per side

	/** Seconds one sediment layer (one voxel on every column of a tile) needs under open sky. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float SecondsPerLayer = 6.f;

	/** Under a roof sediment runs at this share of the open-sky speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sediment")
	float RoofFactor = 0.2f;

	/** Digs a Width x Width column, Depth voxels deep, where the view ray hits the patch (reach 3.5 m). Removes at most MaxVoxels; returns how many. */
	int32 Drill(const FVector& Eye, const FVector& Dir, int32 Width, int32 Depth, int32 MaxVoxels);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	UInstancedStaticMeshComponent* Cubes;
	TArray<uint8> H;
	float Settle = 0.f;
	float RoofTimer = 0.f;
	TArray<float> TileAcc;  // sediment collected per 20 x 20 cm tile; at 1.0 a layer is laid
	TArray<uint8> TileRoof; // 1 = something blocks the sky above the tile
	void Refresh(int32 Index);
};