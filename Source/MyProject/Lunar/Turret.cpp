#include "Lunar/Turret.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

ATurret::ATurret()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	UStaticMeshComponent* Foot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Foot"));
	RootComponent = Foot;
	if (Cylinder.Succeeded()) { Foot->SetStaticMesh(Cylinder.Object); }
	Foot->SetRelativeScale3D(FVector(0.6, 0.6, 0.6)); // 60 cm wide, 60 cm tall
	Foot->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);
	Pivot->SetRelativeLocation(FVector(0, 0, 60)); // children inherit the foot scale 0.6: 36 cm above the centre, just over the foot

	Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
	Barrel->SetupAttachment(Pivot);
	if (Cube.Succeeded()) { Barrel->SetStaticMesh(Cube.Object); }
	Barrel->SetRelativeLocation(FVector(40, 0, 0));
	Barrel->SetRelativeScale3D(FVector(1.0, 0.2, 0.2)); // with the inherited 0.6: 60 x 12 x 12 cm
	Barrel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATurret::BeginPlay()
{
	Super::BeginPlay();
	LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), LunarVisual::Turret);
	LunarVisual::Tint(Barrel, LunarVisual::Turret);
}

void ATurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Cooldown -= DeltaSeconds;

	AEnemyUnit* Target = nullptr;
	float Best = Range * Range;
	for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld()))
	{
		const float D = FVector::DistSquared(E->GetActorLocation(), GetActorLocation());
		if (D < Best) { Best = D; Target = E; }
	}
	if (!Target) { return; }

	const FVector Dir = Target->GetActorLocation() - GetActorLocation();
	const FRotator Want(0.f, Dir.Rotation().Yaw, 0.f);
	Pivot->SetWorldRotation(FMath::RInterpConstantTo(Pivot->GetComponentRotation(), Want, DeltaSeconds, 360.f));

	if (Cooldown > 0.f) { return; }
	Cooldown = FireInterval;
	double Extra = 0.0;
	if (const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Extra = Eco->GetEffectSum(ELunarUpgradeEffect::TurretDamage); }
	LunarFx::Tracer(GetWorld(), Barrel->GetComponentLocation() + Pivot->GetForwardVector() * 30.f, Target->GetActorLocation());
	LunarAudio::Play2D(this, TEXT("SFX_Shoot"), 0.25f);
	Target->TakeHit(BaseDamage + static_cast<float>(Extra));
}
