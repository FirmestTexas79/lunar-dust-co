#include "Lunar/DustZone.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

ADustZone::ADustZone()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Placeholder visuals: engine cube pad and cube dust piles until the Blender models exist.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	UStaticMeshComponent* Pad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pad"));
	Pad->SetupAttachment(RootComponent);
	if (Cube.Succeeded()) { Pad->SetStaticMesh(Cube.Object); }
	Pad->SetRelativeScale3D(FVector(3.0, 3.0, 0.1));
	Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Piles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Piles"));
	Piles->SetupAttachment(RootComponent);
	if (Cube.Succeeded()) { Piles->SetStaticMesh(Cube.Object); }
	Piles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADustZone::BeginPlay()
{
	Super::BeginPlay();
	for (UActorComponent* C : GetComponents()) // the pad is the plain mesh, the piles the instanced one
	{
		if (UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) { LunarVisual::Tint(S, S == Piles ? LunarVisual::Dust : LunarVisual::Pad); }
	}
	FRandomStream Rand(GetUniqueID());
	for (int32 i = 0; i < PileCount; ++i)
	{
		PilePos.Add(FVector(Rand.FRandRange(-140.f, 140.f), Rand.FRandRange(-140.f, 140.f), 10.f));
	}
}

void ADustZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Taken = FMath::Max(0.f, Taken - RespawnPerSecond * DeltaSeconds); // piles settle back
	const double Fill = (bUnlocked && MaxDust() > 0.0) ? Dust / MaxDust() : 0.0;
	const int32 Target = FMath::Clamp(FMath::RoundToInt(PileCount * static_cast<float>(Fill) - Taken), Dust > 1.0 ? 2 : 0, PileCount); // piles follow the dust percentage 1:1, at least 2 while any dust is left
	if (Target == Shown || PilePos.Num() != PileCount)
	{
		return;
	}
	Shown = Target;
	Piles->ClearInstances();
	for (int32 i = 0; i < Shown; ++i)
	{
		Piles->AddInstance(FTransform(FRotator(0.f, i * 37.f, 0.f), PilePos[i], FVector(0.2, 0.2, 0.1)));
	}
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
	if (!Eco->IsLoading() && UnlockCost > 0.0) { LunarAudio::Play2D(this, TEXT("SFX_Unlock")); }
	return true;
}
