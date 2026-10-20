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
	void Refresh(int32 Index);
};