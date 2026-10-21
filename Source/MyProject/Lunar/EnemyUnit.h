// Lunar Dust Co. - a night enemy: walks straight to the base and blows up on it.
// Placeholder body (engine cube) until the enemy model is made in Blender.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyUnit.generated.h"

class ADayNightDirector;

UCLASS()
class MYPROJECT_API AEnemyUnit : public AActor
{
	GENERATED_BODY()

public:
	AEnemyUnit();
	virtual void Tick(float DeltaSeconds) override;

	/** Call right after spawning. Goal is the base position (its Z is the floor level). */
	void Init(ADayNightDirector* InDirector, const FVector& InGoal, float InHealth, float InSpeed, double InBounty);

	/** Returns true if this hit killed it (and pays the bounty). */
	bool TakeHit(float Damage);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Health = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Speed = 170.f;

	/** Base integrity lost when it reaches the base. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float BaseDamage = 10.f;

private:
	TWeakObjectPtr<ADayNightDirector> Director;
	FVector Goal = FVector::ZeroVector;
	double Bounty = 5.0;
	float FlashLeft = 0.f; // white hit flash
private:
	bool bBeetle = false; // SM_Beetle found: no tint, wades lower
};