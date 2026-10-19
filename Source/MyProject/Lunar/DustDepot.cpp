#include "Lunar/DustDepot.h"
#include "Lunar/LunarVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADustDepot::ADustDepot()
{
	// Placeholder visual: engine cube until the Blender container exists.
	UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	RootComponent = Box;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Box->SetStaticMesh(Cube.Object); }
	Box->SetRelativeScale3D(FVector(2.0, 2.0, 1.0));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADustDepot::BeginPlay()
{
	Super::BeginPlay();
	LunarVisual::Tint(Cast<UPrimitiveComponent>(RootComponent), LunarVisual::Depot);
}
