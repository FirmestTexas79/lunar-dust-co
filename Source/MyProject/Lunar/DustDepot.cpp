#include "Lunar/DustDepot.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/DustZone.h" // LunarEconomySubsystem.h needs the complete type
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADustDepot::ADustDepot()
{
	// Placeholder visual: engine cube until the Blender container exists.
	UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); // the actor stays on the loading spot, only the rocket mesh is offset
	Box->SetupAttachment(RootComponent);
	Box->SetMobility(EComponentMobility::Movable); // the mesh and its place change when the rocket is upgraded
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Box->SetStaticMesh(Cube.Object); }
	Box->SetRelativeScale3D(FVector(2.0, 2.0, 1.0));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrimaryActorTick.bCanEverTick = true;
}

void ADustDepot::SetLevel(int32 NewLevel)
{
	NewLevel = FMath::Clamp(NewLevel, 1, 3);
	const TCHAR* Paths[3] = { TEXT("/Game/Art/Meshes/SM_Depot_1.SM_Depot_1"), TEXT("/Game/Art/Meshes/SM_Depot_2.SM_Depot_2"), TEXT("/Game/Art/Meshes/SM_Depot_3.SM_Depot_3") };
	UStaticMeshComponent* Box = FindComponentByClass<UStaticMeshComponent>();
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Paths[NewLevel - 1]);
	if (!Box || !M) { return; } // no model yet: keep the placeholder block
	Level = NewLevel;
	UE_LOG(LogTemp, Display, TEXT("Lunar: depot level %d at %s"), Level, *GetActorLocation().ToString());
	static const float PadR[3] = { 260.f, 420.f, 600.f };
	Box->SetStaticMesh(M);
	Box->SetRelativeScale3D(FVector(1.0));
	Box->SetRelativeLocation(FVector(-(PadR[NewLevel - 1] + 120.f), 0.f, -50.f)); // the rocket stands beside the loading spot, drones and the player come to the spot
}

void ADustDepot::Tick(float Dt)
{
	Super::Tick(Dt);
	Check -= Dt;
	if (Check > 0.f) { return; }
	Check = 1.f;
	if (const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		const int32 Want = 1 + Eco->GetLevel(FName(TEXT("rocket")));
		if (Want != Level) { SetLevel(Want); }
	}
}

void ADustDepot::BeginPlay()
{
	Super::BeginPlay();
	SetLevel(1);
	if (Level == 0) { LunarVisual::Tint(FindComponentByClass<UStaticMeshComponent>(), LunarVisual::Depot); } // placeholder block only
}

void ADustDepot::LaunchFx()
{
	const FBoxSphereBounds B = FindComponentByClass<UStaticMeshComponent>()->Bounds;
	const FVector Foot = B.Origin - FVector(0, 0, B.BoxExtent.Z) + FVector(0, 0, 60);
	LunarFx::Burst(GetWorld(), Foot, FLinearColor(1.f, 0.6f, 0.15f), 10 + 4 * Level);
	LunarFx::Burst(GetWorld(), Foot + FVector(0, 0, 40), FLinearColor(0.9f, 0.9f, 0.95f), 8 + 4 * Level);
}
