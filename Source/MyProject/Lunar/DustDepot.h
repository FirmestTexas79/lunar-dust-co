// Lunar Dust Co. - the storage spot where drones drop the dust they carry.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DustDepot.generated.h"

UCLASS()
class MYPROJECT_API ADustDepot : public AActor
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** The depot is a rocket that grows with the "rocket" upgrade (1..3). The actor stays at the loading spot beside it. */
	void SetLevel(int32 NewLevel);
	/** Exhaust cloud under the rocket (called when the player ships cargo home). */
	void LaunchFx();
	int32 Level = 0;
	float Check = 0.f;

public:
	ADustDepot();

	/** Piles delivered so far (cosmetic counter shown in the HUD). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	int32 Delivered = 0;
};
