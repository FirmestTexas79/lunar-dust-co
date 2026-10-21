// Lunar Dust Co. - a drone terminal the player places on the ground (T, 500 credits). Drones assigned to it (E +1, R -1 next to it)
// suck the dust within Radius around it and sell it right here; the player can sell here too (F).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DroneTerminal.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ADroneTerminal : public AActor
{
	GENERATED_BODY()
public:
	ADroneTerminal();
	virtual void BeginPlay() override;

	static constexpr double Cost = 500.0;

	/** Work radius of its drones, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Radius = 500.f;

	/** How many drones the player gave this terminal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	int32 AssignedDrones = 0;

	/** Dust sold here (for the label). */
	double Sold = 0.0;

private:
	UPROPERTY()
	UStaticMeshComponent* Body;
	UPROPERTY()
	UStaticMeshComponent* Disc; // the work radius on the ground
	bool bModel = false;
};
