// Lunar Dust Co. - a night enemy: walks straight to the base and blows up on it.
// Plochá aréna: brouk (SM_Beetle). Kulatý Měsíc: pavouk (SM_Spider_*) chodí po povrchu koule, 8 nohou ze 3 článků
// došlapuje na zem (procedurální kroky + 2kloubové IK, bez kostry), ve dvou skupinách střídavě jako skutečný pavouk.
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

	/** Kulatý Měsíc: z brouka udělá pavouka (model, nohy) a chůzi vede po povrchu planety k Goal (PoleTop). */
	void InitSpider(class ALunarPlanet* InPlanet);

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
	// pavouk na planetě
	struct FLeg
	{
		USceneComponent* Hip = nullptr; UStaticMeshComponent* A = nullptr; UStaticMeshComponent* B = nullptr; UStaticMeshComponent* C = nullptr;
		FVector HipLocal = FVector::ZeroVector; float Yaw = 0.f, Reach = 0.f; int32 Group = 0;
		FVector Foot = FVector::ZeroVector, From = FVector::ZeroVector, To = FVector::ZeroVector; float StepT = -1.f;
	};
	TWeakObjectPtr<class ALunarPlanet> Planet;
	TArray<FLeg> Legs;
	float BaseScale = 1.f;
	FVector Ground(const FVector& P) const;   // bod na povrchu planety pod P
	void TickSpider(float Dt);
	void SolveLeg(FLeg& L, const FTransform& T);
};