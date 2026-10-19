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

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	bool bUnlocked = false;

	/** Pays UnlockCost and adds Capacity to the economy. Returns false if locked out by price. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool TryUnlock();
};
