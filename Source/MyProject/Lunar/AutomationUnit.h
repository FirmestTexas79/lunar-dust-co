// Lunar Dust Co. - a drone/robot that visibly cleans unlocked zones. Income itself is computed by
// ULunarEconomySubsystem (AutoIncome upgrades); this actor is the visible side of it.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AutomationUnit.generated.h"

UCLASS()
class MYPROJECT_API AAutomationUnit : public AActor
{
	GENERATED_BODY()

public:
	AAutomationUnit();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Speed = 350.f;

private:
	FVector Target = FVector::ZeroVector;
	bool bHasTarget = false;
	float WaitLeft = 0.f;

	/** Picks a random point above a random unlocked zone, or hovers near the unit if none is unlocked. */
	void PickTarget();
};
