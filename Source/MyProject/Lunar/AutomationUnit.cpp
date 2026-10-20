#include "Lunar/AutomationUnit.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/DustZone.h"
#include "Lunar/DustDepot.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AAutomationUnit::AAutomationUnit()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DroneMesh(TEXT("/Game/Art/Meshes/SM_Drone.SM_Drone"));
	const bool bDrone = DroneMesh.Succeeded();

	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	// Placeholder visual: engine sphere until the Blender drone exists.
	if (bDrone) { Body->SetStaticMesh(DroneMesh.Object); }
	else if (Sphere.Succeeded()) { Body->SetStaticMesh(Sphere.Object); }
	Body->SetRelativeScale3D(FVector(bDrone ? 1.5 : 0.4)); // drone mesh is ~47 cm wide
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Cargo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cargo"));
	Cargo->SetupAttachment(RootComponent);
	if (Sphere.Succeeded()) { Cargo->SetStaticMesh(Sphere.Object); }
	Cargo->SetRelativeLocation(FVector(0, 0, bDrone ? -14 : -70));
	Cargo->SetRelativeScale3D(FVector(bDrone ? 0.12 : 0.45)); // relative to the body, so ~18 cm
	Cargo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cargo->SetVisibility(false);
}

void AAutomationUnit::MakeGround()
{
	bGround = true;
	Speed = 220.f;
	UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(GetRootComponent());
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Robot.SM_Robot")))
	{
		Body->SetStaticMesh(M);
		Body->SetRelativeScale3D(FVector(1.2));
		Cargo->SetRelativeLocation(FVector(0, 0, 75));
		Cargo->SetRelativeScale3D(FVector(0.15));
	}
}

void AAutomationUnit::PickTarget()
{
	bHasTarget = true;
	if (State == EState::ToZone)
	{
		TArray<ADustZone*> Choices;
		for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
		{
			if (Z->bUnlocked && Z->GetVisiblePiles() > 0) { Choices.Add(Z); }
		}
		if (Choices.Num() == 0) { Target = GetActorLocation(); Zone.Reset(); return; } // nothing to carry: hover
		Zone = Choices[FMath::RandRange(0, Choices.Num() - 1)];
		Target = Zone->GetActorLocation() + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), bGround ? 0.f : 140.f);
	}
	else // ToDepot
	{
		const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr;
		Target = (Depot ? Depot->GetActorLocation() : GetActorLocation()) + FVector(0, 0, bGround ? 0.f : 180.f);
	}
}

void AAutomationUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceDelivery += DeltaSeconds;
	if (WaitLeft > 0.f) { WaitLeft -= DeltaSeconds; return; }

	if (State == EState::Loading)
	{
		if (Zone.IsValid() && Zone->GetVisiblePiles() > 0) { Zone->NotePickup(); Cargo->SetVisibility(true); State = EState::ToDepot; }
		else { State = EState::ToZone; } // someone else took the last pile
		bHasTarget = false;
		return;
	}
	if (State == EState::Unloading)
	{
		Cargo->SetVisibility(false);
		if (const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr)
		{
			const_cast<ADustDepot*>(Depot)->Delivered++;
		if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->PayDrone(SinceDelivery); }
		SinceDelivery = 0.f;
		}
		State = EState::ToZone;
		bHasTarget = false;
		return;
	}

	if (!bHasTarget) { PickTarget(); }
	const FVector Pos = FMath::VInterpConstantTo(GetActorLocation(), Target, DeltaSeconds, Speed);
	if (!Pos.Equals(GetActorLocation(), 0.01)) { SetActorRotation(FRotator(0.f, (Pos - GetActorLocation()).Rotation().Yaw + 90.f, 0.f)); } // Blender front is -Y in Unreal
	SetActorLocation(Pos);
	if (FVector::DistSquared(Pos, Target) < 25.f)
	{
		bHasTarget = false;
		if (State == EState::ToZone && Zone.IsValid()) { State = EState::Loading; WaitLeft = 0.8f; }
		else if (State == EState::ToDepot) { State = EState::Unloading; WaitLeft = 0.5f; }
		else { WaitLeft = 1.0f; } // nothing to do yet: retry later
	}
}

void AAutomationUnit::BeginPlay()
{
	Super::BeginPlay();
	UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(RootComponent);
	if (Body && Body->GetStaticMesh() && Body->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/"))) { LunarVisual::Tint(Body, LunarVisual::Drone); } // Blender models keep M_Palette
	LunarVisual::Tint(Cargo, LunarVisual::Cargo);
}
