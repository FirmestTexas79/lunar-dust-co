// Lunar Dust Co. - an area of the base with dust. Unlocking it raises the dust supply (income cap).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DustZone.generated.h"

UCLASS()
class MYPROJECT_API ADustZone : public AActor
{
	GENERATED_BODY()

public:
	ADustZone();

	/** Credits/s of dust supply this zone adds when unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double Capacity = 50.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double UnlockCost = 100.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	FString ZoneName = TEXT("Sector");

	/** Fraction of Capacity per second at which dust re-settles. 0.25 = zone sustains 25% of its cap long-term. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double SettleFraction = 0.25;

	/** Current dust stock in credits (0..MaxDust). Income above the base supply drains it. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	double Dust = 0.0;

	/** Full stock = 20 s of the zone at full capacity. */
	double MaxDust() const { return Capacity * 20.0; }

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	bool bUnlocked = false;

	/** Pays UnlockCost and adds Capacity to the economy. Returns false if locked out by price. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool TryUnlock();
};
