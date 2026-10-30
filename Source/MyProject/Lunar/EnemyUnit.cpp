#include "Lunar/EnemyUnit.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarPlanet.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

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
		if (bBeetle || Planet.IsValid()) { SetActorScale3D(FVector(BaseScale)); }
		else { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), LunarVisual::Enemy); }
	}
	if (Planet.IsValid()) { TickSpider(DeltaSeconds); return; }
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
		if (bBeetle || Planet.IsValid()) { SetActorScale3D(FVector(BaseScale * 1.15f)); } // hit: a short swell (the palette/texture material has no tint)
		else { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), FLinearColor(4.f, 4.f, 4.f)); }
		return false;
	}
	LunarFx::Burst(GetWorld(), GetActorLocation(), LunarVisual::Enemy);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->AddCredits(Bounty); }
	LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.6f);
	Destroy();
	return true;
}
// ---------- pavouk na kulatém Měsíci ----------
namespace
{
	constexpr float SpLA = 130.f, SpLB = 150.f, SpLC = 75.f;              // délky článků (cm, jako v Art/Spider_v2.blend)
	constexpr float SpAnkle = -60.f;                                       // poslední článek míří 60° šikmo dolů
	constexpr float SpScale = 0.6f;                                         // model má rozpětí ~5 m, ve hře ~3 m
	const float SpYaw[4] = { 38.f, 72.f, 108.f, 145.f }, SpReach[4] = { 255.f, 225.f, 220.f, 240.f };
	UStaticMeshComponent* SpPart(AActor* Owner, USceneComponent* Parent, const TCHAR* Mesh, const FVector& Loc)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Mesh, Mesh)));
		C->SetupAttachment(Parent); C->SetRelativeLocation(Loc);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		C->RegisterComponent();
		return C;
	}
}

FVector AEnemyUnit::Ground(const FVector& P) const
{
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return P; }
	const FVector D = (P - Pl->Center()).GetSafeNormal();
	return Pl->Center() + D * Pl->SurfaceRadius(D);
}

void AEnemyUnit::InitSpider(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(RootComponent);
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Spider_Body.SM_Spider_Body"));
	if (!Body || !M || !InPlanet) { Planet = nullptr; return; } // bez modelu zůstane brouk (a chodí po ploše)
	Body->SetStaticMesh(M); Body->SetRelativeScale3D(FVector(1.0)); Body->SetCastShadow(false);
	BaseScale = SpScale; SetActorScale3D(FVector(BaseScale));
	SpPart(this, Body, TEXT("SM_Spider_Eyes"), FVector::ZeroVector);
	SetActorLocation(Ground(GetActorLocation()));
	const FTransform T = Body->GetComponentTransform();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			FLeg L;
			L.Yaw = (Side == 0 ? -1.f : 1.f) * SpYaw[I];    // Unreal Y = -Blender y: levá strana pavouka je -Y
			L.Reach = SpReach[I];
			L.Group = (I + Side) % 2;                       // střídavé skupiny jako u skutečného pavouka
			const float R = FMath::DegreesToRadians(L.Yaw);
			L.HipLocal = FVector(5.f, 0.f, 100.f) + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * 30.f;
			L.Hip = NewObject<USceneComponent>(this); L.Hip->SetupAttachment(Body); L.Hip->SetRelativeLocation(L.HipLocal); L.Hip->RegisterComponent();
			L.A = SpPart(this, L.Hip, TEXT("SM_Spider_SegA"), FVector::ZeroVector);
			L.B = SpPart(this, L.A, TEXT("SM_Spider_SegB"), FVector(SpLA, 0, 0));
			L.C = SpPart(this, L.B, TEXT("SM_Spider_SegC"), FVector(SpLB, 0, 0));
			L.Foot = Ground(T.TransformPosition(L.HipLocal + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * L.Reach - FVector(0, 0, L.HipLocal.Z)));
			SolveLeg(L, T);
			Legs.Add(L);
		}
	}
}

// 2kloubové IK v rovině nohy: kyčel -> koleno (nahoře) -> kotník; poslední článek míří pod úhlem SpAnkle k noze na zemi.
void AEnemyUnit::SolveLeg(FLeg& L, const FTransform& T)
{
	const FVector F = T.InverseTransformPosition(L.Foot) - L.HipLocal;     // noha v souřadnicích těla (cm modelu)
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X));
	const float R = FVector2D(F.X, F.Y).Size(), Ank = FMath::DegreesToRadians(SpAnkle);
	const float Ar = R - SpLC * FMath::Cos(Ank), Az = F.Z - SpLC * FMath::Sin(Ank);
	const float D = FMath::Clamp(FMath::Sqrt(Ar * Ar + Az * Az), FMath::Abs(SpLA - SpLB) + 1.f, SpLA + SpLB - 1.f);
	const float ThA = FMath::Atan2(Az, Ar) + FMath::Acos(FMath::Clamp((SpLA * SpLA + D * D - SpLB * SpLB) / (2.f * SpLA * D), -1.f, 1.f));
	const float Kr = SpLA * FMath::Cos(ThA), Kz = SpLA * FMath::Sin(ThA);
	const float ThB = FMath::Atan2(Az - Kz, Ar - Kr);
	L.Hip->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	L.A->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(ThA), 0.f, 0.f));
	L.B->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(ThB - ThA), 0.f, 0.f));
	L.C->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(Ank - ThB), 0.f, 0.f));
}

void AEnemyUnit::TickSpider(float Dt)
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector Pos = GetActorLocation(), Up = (Pos - Pl->Center()).GetSafeNormal();
	const FVector Local = Pos - Pl->PoleTop();
	if (LunarBase::Inside(Local.X, Local.Y, 250.0)) // došel k budově základny: kousne a zmizí
	{
		if (Director.IsValid()) { Director->DamageBase(BaseDamage); }
		LunarFx::Burst(GetWorld(), Pos + Up * 80.0, FLinearColor(1.f, 0.75f, 0.2f), 12);
		LunarAudio::PlayAt(this, TEXT("SFX_Hit"), Pos, 0.9f, 3000.f);
		Destroy();
		return;
	}
	const FVector ToGoal = Goal - Pos;
	const FVector Fwd = (ToGoal - Up * FVector::DotProduct(ToGoal, Up)).GetSafeNormal();
	const FVector Next = Ground(Pos + Fwd * Speed * Dt);
	const FVector Up2 = (Next - Pl->Center()).GetSafeNormal();
	const float Bob = 4.f * BaseScale * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f + GetUniqueID());
	SetActorLocationAndRotation(Next + Up2 * Bob, FRotationMatrix::MakeFromXZ(Fwd, Up2).ToQuat());

	// kroky: noha, která zůstala moc daleko za svou klidovou polohou, přeskočí kousek před ni (jen když druhá skupina stojí)
	const FTransform T = RootComponent->GetComponentTransform();
	bool bMoving[2] = { false, false };
	for (const FLeg& L : Legs) { bMoving[L.Group] |= L.StepT >= 0.f; }
	const float StepDist = 70.f * BaseScale, StepTime = FMath::Clamp(StepDist / FMath::Max(Speed, 1.f) * 0.55f, 0.12f, 0.3f);
	for (FLeg& L : Legs)
	{
		const float R = FMath::DegreesToRadians(L.Yaw);
		const FVector Rest = Ground(T.TransformPosition(L.HipLocal + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * L.Reach - FVector(0, 0, L.HipLocal.Z)));
		if (L.StepT < 0.f && !bMoving[1 - L.Group] && FVector::Dist(L.Foot, Rest) > StepDist)
		{
			L.From = L.Foot; L.To = Ground(Rest + Fwd * StepDist * 0.6f); L.StepT = 0.f; bMoving[L.Group] = true;
		}
		if (L.StepT >= 0.f)
		{
			L.StepT = FMath::Min(L.StepT + Dt / StepTime, 1.f);
			const float K = FMath::SmoothStep(0.f, 1.f, L.StepT);
			L.Foot = FMath::Lerp(L.From, L.To, K) + Up2 * (FMath::Sin(PI * L.StepT) * 45.f * BaseScale);
			if (L.StepT >= 1.f) { L.Foot = L.To; L.StepT = -1.f; }
		}
		SolveLeg(L, T);
	}
}

// lunar.spidertest [shot]: tři pavouci 25 m od základny jdou k ní; log vzdálenosti, jeden se zastřelí. S "shot" jeden pavouk
// stojí 6 m před hráčem a pořídí se snímek obrazovky (běh s -RenderOffscreen).
static FAutoConsoleCommandWithWorldAndArgs GSpiderTest(TEXT("lunar.spidertest"), TEXT("Headless test of the planet spider enemy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2;
		static TArray<TWeakObjectPtr<AEnemyUnit>> Sp;
		static int32 N = 0;
		static bool bShot = false;
		bShot = Args.Num() > 0 && Args[0] == TEXT("shot"); N = 0; Sp.Reset();
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			APawn* P = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
			if (!Pl || !DN || !P) { UE_LOG(LogTemp, Display, TEXT("Lunar: spidertest missing planet/director/player")); return; }
			for (int32 K = 0; K < 3; ++K)
			{
				FVector At;
				if (bShot && K == 0) // hráč stojí 34 m před základnou a kouká k ní, pavouk jde k němu (mezi nimi)
				{
					P->SetActorLocation(Pl->PoleTop() + FVector(150, 3400, 120));
					if (AController* Ct = P->GetController()) { Ct->SetControlRotation(FRotator(-6.f, -90.f, 0.f)); }
					At = Pl->PoleTop() + FVector(0, 2650, 0);
				}
				else { const float A = FMath::DegreesToRadians(40.f + 120.f * K), Th = 2500.f / static_cast<float>(Pl->Radius); At = Pl->Center() + FVector(FMath::Sin(Th) * FMath::Cos(A), FMath::Sin(Th) * FMath::Sin(A), FMath::Cos(Th)) * Pl->Radius; }
				if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(At, FRotator::ZeroRotator))
				{
					E->Init(DN, Pl->PoleTop(), 60.f, (bShot && K == 0) ? 90.f : 250.f, 5.0);
					E->InitSpider(Pl);
					Sp.Add(E);
				}
			}
			UE_LOG(LogTemp, Display, TEXT("Lunar: spidertest spawned=%d baseHP=%.0f"), Sp.Num(), DN->GetBaseHealth());
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, DN]()
			{
				FString S;
				for (const TWeakObjectPtr<AEnemyUnit>& E : Sp) { S += E.IsValid() ? FString::Printf(TEXT(" %.0fm"), FVector::Dist(E->GetActorLocation(), Pl->PoleTop()) / 100.f) : FString(TEXT(" gone")); }
				UE_LOG(LogTemp, Display, TEXT("Lunar: spidertest t=%d dist:%s baseHP=%.0f"), N, *S, DN->GetBaseHealth());
				if (N == 2 && Sp.Num() > 1 && Sp[1].IsValid()) { int32 Shots = 0; while (Sp[1].IsValid() && !Sp[1]->TakeHit(20.f)) { ++Shots; } UE_LOG(LogTemp, Display, TEXT("Lunar: spidertest killed one after %d hits"), Shots + 1); }
				if (bShot && (N == 3 || N == 5)) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/spider_%d.png"), N), false, false); }
				if (++N > 14) { FPlatformMisc::RequestExit(false); }
			}), 1.f, true);
		}), 6.f, false);
	}));
