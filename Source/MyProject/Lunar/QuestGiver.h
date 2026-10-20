// Lunar Dust Co. - quest givers standing in the arena (placeholder cubes). E near them talks / hands in.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuestGiver.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class ULunarEconomySubsystem;

UCLASS()
class AQuestGiver : public AActor
{
	GENERATED_BODY()
public:
	AQuestGiver();

	/** 0 Netlink Pavel, 1 duch astronauta, 2 hodn\u00fd mimozem\u0161\u0165an (table in the cpp). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lunar")
	int32 QuestIndex = 0;

	/** Player pressed E next to this NPC. */
	void Talk(ULunarEconomySubsystem* Eco);

	/** Blueprint hook: dialogue/quest state changed (0 = accepted, 1 = reward paid). Use it for voice lines, effects. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Lunar")
	void OnQuestEvent(int32 Kind);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	UStaticMeshComponent* Body;
	UPROPERTY()
	UTextRenderComponent* Label;
};