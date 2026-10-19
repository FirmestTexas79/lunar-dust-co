#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

ADustZone::ADustZone()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool ADustZone::TryUnlock()
{
	ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	if (bUnlocked || !Eco || Eco->GetCredits() < UnlockCost)
	{
		return false;
	}
	Eco->AddCredits(-UnlockCost);
	Eco->AddZoneCapacity(Capacity);
	bUnlocked = true;
	return true;
}
