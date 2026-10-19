#include "Lunar/AutomationUnit.h"
#include "Lunar/DustZone.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AAutomationUnit::AAutomationUnit()
{
	PrimaryActorTick.bCanEverTick = true;
	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	// Placeholder visual: engine sphere until the Blender drone exists.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) { Body->SetStaticMesh(Sphere.Object); }
	Body->SetRelativeScale3D(FVector(0.4));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAutomationUnit::PickTarget()
{
	TArray<FVector> Spots;
	for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
	{
		if (Z->bUnlocked) { Spots.Add(Z->GetActorLocation()); }
	}
	const FVector Center = Spots.Num() ? Spots[FMath::RandRange(0, Spots.Num() - 1)] : GetActorLocation();
	Target = Center + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(120.f, 220.f));
	bHasTarget = true;
}

void AAutomationUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (WaitLeft > 0.f) { WaitLeft -= DeltaSeconds; return; }
	if (!bHasTarget) { PickTarget(); }

	const FVector Pos = FMath::VInterpConstantTo(GetActorLocation(), Target, DeltaSeconds, Speed);
	SetActorLocation(Pos);
	if (FVector::DistSquared(Pos, Target) < 25.f)
	{
		bHasTarget = false;
		WaitLeft = FMath::FRandRange(0.5f, 1.5f); // hover briefly = "cleaning"
	}
}
