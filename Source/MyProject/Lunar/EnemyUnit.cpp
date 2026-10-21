#include "Lunar/EnemyUnit.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

AEnemyUnit::AEnemyUnit()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Beetle(TEXT("/Game/Art/Meshes/SM_Beetle.SM_Beetle"));
	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	bBeetle = Beetle.Succeeded();
	if (bBeetle) { Body->SetStaticMesh(Beetle.Object); } // space beetle from Blender (faces +X), keeps M_Palette
	else if (Cube.Succeeded()) { Body->SetStaticMesh(Cube.Object); Body->SetRelativeScale3D(FVector(0.5, 0.5, 0.9)); } // 50 x 50 x 90 cm
	// Only shots (visibility traces) see the enemy; nobody collides with it.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AEnemyUnit::Init(ADayNightDirector* InDirector, const FVector& InGoal, float InHealth, float InSpeed, double InBounty)
{
	Director = InDirector;
	Goal = InGoal;
	Health = InHealth;
	Speed = InSpeed;
	Bounty = InBounty;
	if (!bBeetle) { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), LunarVisual::Enemy); }
}

void AEnemyUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashLeft > 0.f && (FlashLeft -= DeltaSeconds) <= 0.f)
	{
		if (bBeetle) { SetActorScale3D(FVector(1.0)); }
		else { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), LunarVisual::Enemy); }
	}
	const FVector Pos = GetActorLocation();
	const FVector Flat(Goal.X - Pos.X, Goal.Y - Pos.Y, 0.0);
	if (Flat.Size() < 650.0) // reached the base: damage it and blow up
	{
		if (Director.IsValid()) { Director->DamageBase(BaseDamage); }
		LunarFx::Burst(GetWorld(), Pos, FLinearColor(3.f, 1.2f, 0.2f), 12); // explodes on the base
		Destroy();
		return;
	}
	const FVector Step = Flat.GetSafeNormal() * Speed * DeltaSeconds;
	const float Bob = FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f + GetUniqueID()) * 6.f; // ponytail: a bobbing walk instead of an animation
	SetActorLocation(FVector(Pos.X + Step.X, Pos.Y + Step.Y, Goal.Z + (bBeetle ? 12.0 + Bob * 0.3 : 45.0 + Bob))); // the beetle wades through the dust on its legs
	SetActorRotation(FRotator(0.f, Flat.Rotation().Yaw, 0.f));
}

bool AEnemyUnit::TakeHit(float Damage)
{
	Health -= Damage;
	if (Health > 0.f)
	{
		FlashLeft = 0.08f;
		if (bBeetle) { SetActorScale3D(FVector(1.15)); } // hit: a short swell (the palette material has no tint)
		else { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), FLinearColor(4.f, 4.f, 4.f)); }
		return false;
	}
	LunarFx::Burst(GetWorld(), GetActorLocation(), LunarVisual::Enemy);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->AddCredits(Bounty); }
	LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.6f);
	Destroy();
	return true;
}