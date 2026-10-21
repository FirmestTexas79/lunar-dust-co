#include "Lunar/AutomationUnit.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/DustZone.h" // LunarEconomySubsystem.h needs the complete type
#include "Lunar/LunarTerrain.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarTypes.h"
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

int32 AAutomationUnit::CountAt(const ADroneTerminal* DT) const
{
	int32 N = 0;
	for (const AAutomationUnit* U : TActorRange<AAutomationUnit>(GetWorld())) { if (U->Home.Get() == DT) { ++N; } }
	return N;
}

void AAutomationUnit::PickTarget()
{
	bHasTarget = true;
	if (State == EState::ToZone)
	{
		// A random spot of ground dust anywhere in the unlocked locations (dust settles everywhere). ponytail: random pick, no "dustiest spot" search.
		const ALunarTerrain* T = TActorIterator<ALunarTerrain>(GetWorld()) ? *TActorIterator<ALunarTerrain>(GetWorld()) : nullptr;
		Target = GetActorLocation(); // nothing found: hover and retry
		if (T && !T->IsOpenAt(GetActorLocation().X, GetActorLocation().Y)) // stranded outside the unlocked locations: fly home to the depot first
		{
			const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr;
			if (Depot) { Target = Depot->GetActorLocation() + FVector(0, 0, bGround ? 0.f : 140.f); }
			return;
		}
		// Terminal duty: units fill the free places of terminals (AssignedDrones) and leave when a place is taken away.
		if (Home.IsValid() && CountAt(Home.Get()) > Home->AssignedDrones) { Home.Reset(); }
		if (!Home.IsValid())
		{
			for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { if (CountAt(DT) < DT->AssignedDrones) { Home = DT; break; } }
		}
		if (Home.IsValid())
		{
			for (int32 Try = 0; T && Try < 10; ++Try)
			{
				const FVector2D Off = FMath::RandPointInCircle(Home->Radius);
				const FVector P = Home->GetActorLocation() + FVector(Off.X, Off.Y, 0.0);
				if (T->IsOpenAt(P.X, P.Y)) { Target = FVector(P.X, P.Y, LunarArena::Floor.Z + (bGround ? 0.f : 140.f)); break; }
			}
			return;
		}
		for (int32 Try = 0; T && Try < 30; ++Try)
		{
			const FVector P(FMath::FRandRange(LunarArena::WorldMinX + 500.0, LunarArena::WorldMaxX - 500.0), FMath::FRandRange(LunarArena::WorldMinY + 500.0, LunarArena::WorldMaxY - 500.0), LunarArena::Floor.Z);
			// the target and the straight way there must be in unlocked locations (the barriers go up to the sky)
			bool bOk = true;
			for (int32 K = 0; K <= 20 && bOk; ++K) { const FVector Q = FMath::Lerp(GetActorLocation(), P, K / 20.0); bOk = T->IsOpenAt(Q.X, Q.Y); }
			if (bOk) { Target = P + FVector(0, 0, bGround ? 0.f : 140.f); break; }
		}
	}
	else // ToDepot
	{
		const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr;
		Target = (Home.IsValid() ? Home->GetActorLocation() : (Depot ? Depot->GetActorLocation() : GetActorLocation())) + FVector(0, 0, bGround ? 0.f : 180.f);
	}
}

void AAutomationUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceDelivery += DeltaSeconds;
	if (WaitLeft > 0.f) { WaitLeft -= DeltaSeconds; return; }

	if (State == EState::Loading)
	{
		// Suck the dust of the 25 cm cells under the unit (it settles there again over time).
		ALunarTerrain* T = TActorIterator<ALunarTerrain>(GetWorld()) ? *TActorIterator<ALunarTerrain>(GetWorld()) : nullptr;
		double Got = 0.0; FVector Where;
		if (T && T->VacuumAtView(GetActorLocation() + FVector(0, 0, bGround ? 100.f : 0.f), FVector(0, 0, -1), 2.0, Got, Where) && Got > 0.0) { CargoDust = Got; Cargo->SetVisibility(true); State = EState::ToDepot; }
		else { State = EState::ToZone; } // no dust here (a rock, a building, already sucked): try another spot
		bHasTarget = false;
		return;
	}
	if (State == EState::Unloading)
	{
		Cargo->SetVisibility(false);
		if (Home.IsValid()) // terminal: the cargo is sold right here, on top of the drone pay
		{
			if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->PayDrone(SinceDelivery); E->SellDirect(CargoDust); }
			Home->Sold += CargoDust;
			SinceDelivery = 0.f;
		}
		else if (const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr)
		{
			const_cast<ADustDepot*>(Depot)->Delivered++;
		if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->PayDrone(SinceDelivery); }
		SinceDelivery = 0.f;
		}
		CargoDust = 0.0;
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
		if (State == EState::ToZone) { State = EState::Loading; WaitLeft = 0.8f; }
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
