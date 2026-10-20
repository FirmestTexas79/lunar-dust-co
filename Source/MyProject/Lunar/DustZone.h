// Lunar Dust Co. - an area of the base with dust. Unlocking it raises the dust supply (income cap).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DustZone.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class MYPROJECT_API ADustZone : public AActor
{
	GENERATED_BODY()

public:
	ADustZone();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Credits/s of dust supply this zone adds when unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double Capacity = 50.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double UnlockCost = 100.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	FString ZoneName = TEXT("Sector");

	/** Fraction of Capacity per second at which dust re-settles. 0.25 = zone sustains 25% of its cap long-term. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	double SettleFraction = 0.5;

	/** Current dust stock in credits (0..MaxDust). Income above the base supply drains it. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	double Dust = 0.0;

	/** Full stock = 20 s of the zone at full capacity. */
	double MaxDust() const { return Capacity * 5.0; }

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Lunar")
	bool bUnlocked = false;

	/** Pays UnlockCost and adds Capacity to the economy. Returns false if locked out by price. */
	UFUNCTION(BlueprintCallable, Category = "Lunar")
	bool TryUnlock();

	/** A drone picked up a pile: hides one visible pile until it re-settles (cosmetic, economy is separate). */
	void NotePickup(float Amount = 1.f) { Taken += Amount; }

	/** Piles on the pad that can be taken right now (visible ones). */
	int32 GetVisiblePiles() const { return Shown; }

	/** World position of a random visible pile (start of the dust motes flying into the vacuum). */
	bool GetRandomPilePos(FVector& Out) const
	{
		if (Shown <= 0 || PilePos.Num() < Shown) { return false; }
		Out = GetActorTransform().TransformPosition(PilePos[FMath::RandRange(0, Shown - 1)]);
		return true;
	}

private:
	static constexpr int32 PileCount = 40;
	static constexpr float RespawnPerSecond = 2.0f; // drone-carried piles come back fast

	UPROPERTY()
	UInstancedStaticMeshComponent* Piles;

	TArray<FVector> PilePos;
	float Taken = 0.f;
	int32 Shown = -1;
};
