// Lunar Dust Co. - automatic defense turret. Shoots the nearest night enemy in range; damage grows with the TurretDamage upgrades.
// Placeholder body (engine cylinder + cube) until the turret model is made in Blender.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Turret.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ATurret : public AActor
{
	GENERATED_BODY()

public:
	ATurret();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Range = 2500.f;

	/** Seconds between two shots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float FireInterval = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float BaseDamage = 8.f;

private:
	UPROPERTY()
	USceneComponent* Pivot;

	UPROPERTY()
	UStaticMeshComponent* Barrel;

	float Cooldown = 0.f;
};