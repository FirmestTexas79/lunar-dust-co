#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADustZone::ADustZone()
{
	PrimaryActorTick.bCanEverTick = false;
	// Placeholder visual: flat engine cube pad until the Blender models exist.
	UStaticMeshComponent* Pad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pad"));
	RootComponent = Pad;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Pad->SetStaticMesh(Cube.Object); }
	Pad->SetRelativeScale3D(FVector(3.0, 3.0, 0.1));
	Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool ADustZone::TryUnlock()
{
	ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	if (bUnlocked || !Eco || Eco->GetCredits() < UnlockCost)
	{
		return false;
	}
	Eco->AddCredits(-UnlockCost);
	bUnlocked = true;
	Dust = MaxDust();
	Eco->RegisterZone(this);
	return true;
}
