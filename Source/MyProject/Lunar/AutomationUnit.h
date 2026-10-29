// Lunar Dust Co. - a drone/robot that sucks ground dust in unlocked locations and visibly carries it to the depot. Income itself is
// computed by ULunarEconomySubsystem (AutoIncome upgrades); this actor is the visible side of it.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AutomationUnit.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API AAutomationUnit : public AActor
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;

public:
	AAutomationUnit();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	float Speed = 140.f;

	/** Ground robot (SM_Robot) instead of the flying drone. Call right after spawning. */
	void MakeGround();
	bool IsGround() const { return bGround; }

private:
	enum class EState : uint8 { ToZone, Loading, ToDepot, Unloading };

	UPROPERTY()
	UStaticMeshComponent* Cargo;
	UPROPERTY()
	class UAudioComponent* MotorSnd = nullptr;
	UPROPERTY()
	class UAudioComponent* SuckSnd = nullptr;

	bool bGround = false;
	EState State = EState::ToZone;
	FVector Target = FVector::ZeroVector;
	bool bHasTarget = false;
	float WaitLeft = 0.f;
	float SinceDelivery = 0.f;
	TWeakObjectPtr<class ADroneTerminal> Home; // terminal duty: work within its radius and sell there
	double CargoDust = 0.0;
	bool bIdle = false; // no terminal: parked at the depot
	int32 CountAt(const class ADroneTerminal* DT) const; // time since the last payout; credits arrive when the cargo does

	/** Picks the next leg for the current state. Falls back to hovering in place if there is no zone/depot yet. */
	void PickTarget();
};
