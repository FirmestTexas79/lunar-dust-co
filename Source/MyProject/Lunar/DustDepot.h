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

public:
	ADustDepot();

	/** Piles delivered so far (cosmetic counter shown in the HUD). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	int32 Delivered = 0;
};
