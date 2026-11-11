#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarEconomySubsystem.h"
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
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const FLunarVehicleDef& D = Eco ? Eco->VehDef() : LunarVehicles::Defs[0];
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, D.Mesh)) { Body->SetStaticMesh(M); }
	if (D.Drum) // sběrač: kartáčový válec pod krytem vpředu
	{
		Drum = NewObject<UStaticMeshComponent>(this);
		Drum->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, D.Drum));
		Drum->SetupAttachment(Body); Drum->SetRelativeLocation(FVector(275.f, 0.f, 45.f));
		Drum->SetCollisionEnabled(ECollisionEnabled::NoCollision); Drum->SetCastShadow(false);
		Drum->RegisterComponent();
	}
}
