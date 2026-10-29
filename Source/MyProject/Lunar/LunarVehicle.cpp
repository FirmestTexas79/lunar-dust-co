#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarTools.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ALunarVehicle::ALunarVehicle()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCastShadow(false);
}

void ALunarVehicle::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, LunarVehicles::Defs[0].Mesh)) { Body->SetStaticMesh(M); }
}
