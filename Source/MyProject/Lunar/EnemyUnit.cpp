#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarNest.h"
#include "MyProjectCharacter.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarHorde.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/CameraActor.h"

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
	Health = InHealth; MaxHealth = InHealth;
	Speed = InSpeed;
	Bounty = InBounty;
	if (!bBeetle) { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), LunarVisual::Enemy); }
}

void AEnemyUnit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashLeft > 0.f && (FlashLeft -= DeltaSeconds) <= 0.f)
	{
		LunarVisual::HitFlash(this, false);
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
	if (bDead) { return true; }
	if (bQueen && QState == EQueen::Rear) { Damage *= 1.5f; } // vzepnutá královna má odkryté břicho
	if (Atk == EAtk::Recover) { Damage *= 1.5f; }               // po výpadu je odkrytý
	if (bGuardMode && !bQueen) { Aggro(true); }                  // rána zdálky = vytažení (a sousedé přiběhnou)
	if (!bGuardMode && Kind == ESpiderKind::Spider && !bHunt) { bHunt = true; HuntLost = 0.f; }
	Health -= Damage;
	if (bQueen && MaxHealth > 0.f && Health > 0.f && Health / MaxHealth < QNextStag && QState != EQueen::Charge) // každých 15 %: vzepne se
	{
		QNextStag -= 0.15f; QState = EQueen::Rear; QT = 0.f;
		LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), GetActorLocation(), 0.9f, 6000.f);
	}
	if (Health > 0.f)
	{
		LunarVisual::HitFlash(this, true); // rudě problikne (Tick ho po chvíli zhasne)
		FlashLeft = 0.12f;
		if (IsAttached()) { return false; } // na hledí se nenafukuje (měřítko drží TickJumper)
		if (bBeetle || Planet.IsValid()) { SetActorScale3D(FVector(BaseScale * 1.15f)); } // hit: a short swell (the palette/texture material has no tint)
		else { LunarVisual::Tint(Cast<UStaticMeshComponent>(RootComponent), FLinearColor(4.f, 4.f, 4.f)); }
		return false;
	}
	LunarFx::Burst(GetWorld(), GetActorLocation(), LunarVisual::Enemy);
	if (Planet.IsValid()) // chitin z krunýře (vysaje se) a prach, který pavouk snědl
	{
		const int32 N = 1 + (FMath::FRand() < 0.35f ? 1 : 0);
		for (int32 K = 0; K < N; ++K) { ALunarPickup::Drop(GetWorld(), Planet.Get(), GetActorLocation(), 0.0); }
		if (Belly > 0.3) { ALunarPickup::Drop(GetWorld(), Planet.Get(), GetActorLocation(), Belly); }
	}
	if (bQueen) { BossMusicOn(false); bBossOn = false; }
	if (bMarch) { if (ALunarHorde* Ho = ALunarHorde::Get(GetWorld())) { Ho->NoteKill(); } }
	if (Director.IsValid()) { Director->NoteKill(); }
	if (GuardNest.IsValid()) { GuardNest->GuardDied(this, bQueen); }
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->AddCredits(Bounty + StolenKr); // skákač vrátí vysáté kredity
		if (StolenKr >= 1.0) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Skákač mrtvý: vrátil %.0f kr, které ti vysál."), StolenKr)), 3.f); }
	}
	LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.6f);
	if (Kind == ESpiderKind::Jumper) // mrtvolka: z hledí odletí, chvíli leží na zádech, pak zmizí
	{
		bDead = true;
		if (Slot >= 0) { Detach(true); } else { JState = EJump::Dead; JT = 0.f; }
		if (UStaticMeshComponent* B = Cast<UStaticMeshComponent>(RootComponent)) { B->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		SetLifeSpan(4.f);
		return true;
	}
	if (Slot >= 0) { Detach(false); }
	Destroy();
	return true;
}
// ---------- pavouk na kulatém Měsíci ----------
namespace
{
	constexpr float SpLA = 130.f, SpLB = 150.f, SpLC = 75.f;              // délky článků (cm, jako v Art/Spider_v2.blend)
	constexpr float SpAnkle = -60.f;                                       // poslední článek míří 60° šikmo dolů
	// druhy pavouků: modely <Mesh>_Body a _SegA/B/C (Tools/make_spider_blender.py, make_brood_blender.py), kyčle na kruhu kolem HipC,
	// úhly a dosahy nohou (cm modelu, jako KINDS v make_brood_blender.py), měřítko ve hře, delší kroky, tlama (dopředu, nahoru)
	struct FSpKind { const TCHAR* Mesh; FVector HipC; float HipR; float Yaw[4]; float Reach[4]; float Scale; float StepMul; FVector Mouth; };
	const FSpKind SpKinds[4] = {
		{ TEXT("SM_Spider"), FVector(5.f, 0.f, 100.f), 30.f, { 38.f, 72.f, 108.f, 145.f }, { 255.f, 225.f, 220.f, 240.f }, 0.6f, 1.f, FVector(150.f, 0.f, 70.f) },  // model ~5 m, ve hře ~3 m
		{ TEXT("SM_Queen"), FVector(15.f, 0.f, 100.f), 55.f, { 38.f, 72.f, 108.f, 145.f }, { 260.f, 235.f, 230.f, 255.f }, 1.7f, 1.f, FVector(150.f, 0.f, 92.f) },  // ve hře ~11 m napříč
		{ TEXT("SM_Jumper"), FVector(30.f, 0.f, 95.f), 50.f, { 32.f, 70.f, 112.f, 150.f }, { 195.f, 180.f, 180.f, 200.f }, 0.11f, 2.2f, FVector(135.f, 0.f, 95.f) }, // ~55 cm
		{ TEXT("SM_Lantern"), FVector(5.f, 0.f, 100.f), 30.f, { 38.f, 72.f, 108.f, 145.f }, { 255.f, 225.f, 220.f, 240.f }, 0.7f, 1.f, FVector(150.f, 0.f, 70.f) },  // světluška (Tools/make_spider_qd_blender.py)
	};
	const FSpKind& SpK(ESpiderKind K) { return SpKinds[static_cast<int32>(K)]; }
	FVector SpMouth(const AActor* A, ESpiderKind K, float S, const FVector& Pos, const FVector& Up) { return Pos + Up * (SpK(K).Mouth.Z * S) + A->GetActorForwardVector() * (SpK(K).Mouth.X * S); }
	// skákač na hledí: místa v prostoru kamery (X dopředu, Y doprava, Z nahoru, cm) a měřítko
	const FVector JumperSlot[3] = { FVector(30.f, -13.f, -8.f), FVector(32.f, 14.f, 7.f), FVector(29.f, 11.f, -11.f) };
	constexpr float JumperFaceScale = 0.05f;
	constexpr double JumperDrainPct = 0.02; // sání skákače: 2 % za sekundu, roste ×1,1 za každou sekundu na hledí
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

void AEnemyUnit::InitSpider(ALunarPlanet* InPlanet, ESpiderKind InKind)
{
	Planet = InPlanet; Kind = InKind;
	UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(RootComponent);
	auto Load = [](const TCHAR* Mesh, const TCHAR* Part) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s_%s.%s_%s"), Mesh, Part, Mesh, Part)); };
	UStaticMesh* M = Load(SpK(Kind).Mesh, TEXT("Body"));
	const FSpKind& K = M ? SpK(Kind) : SpKinds[0];       // chybí model druhu: obyčejný pavouk ve velikosti druhu
	if (!M) { M = Load(K.Mesh, TEXT("Body")); }
	if (!Body || !M || !InPlanet) { Planet = nullptr; return; } // bez modelu zůstane brouk (a chodí po ploše)
	Body->SetStaticMesh(M); Body->SetRelativeScale3D(FVector(1.0)); Body->SetCastShadow(false);
	BaseScale = SpK(Kind).Scale; SetActorScale3D(FVector(BaseScale));
	if (&K == &SpKinds[0]) { SpPart(this, Body, TEXT("SM_Spider_Eyes"), FVector::ZeroVector); }
	if (Kind == ESpiderKind::Lantern) // svítící baňka na stopce: teplá louže světla, kterou je hordu vidět zdaleka
	{
		UPointLightComponent* Lb = NewObject<UPointLightComponent>(this); Bulb = Lb; Lb->SetupAttachment(Body); Lb->SetRelativeLocation(FVector(133.f, 0.f, 162.f));
		Lb->SetIntensityUnits(ELightUnits::Candelas); Lb->SetIntensity(30.f); Lb->SetAttenuationRadius(2200.f); Lb->SetCastShadows(false); Lb->SetLightColor(FLinearColor(1.f, 0.8f, 0.35f)); Lb->RegisterComponent();
	}
	const FString SegA = FString(K.Mesh) + TEXT("_SegA"), SegB = FString(K.Mesh) + TEXT("_SegB"), SegC = FString(K.Mesh) + TEXT("_SegC");
	SetActorLocation(Ground(GetActorLocation()));
	Home = GetActorLocation(); Seed = FMath::FRand() * 10.f;
	const FTransform T = Body->GetComponentTransform();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			FLeg L;
			L.Yaw = (Side == 0 ? -1.f : 1.f) * K.Yaw[I];    // Unreal Y = -Blender y: levá strana pavouka je -Y
			L.Reach = K.Reach[I];
			L.Group = (I + Side) % 2;                       // střídavé skupiny jako u skutečného pavouka
			const float R = FMath::DegreesToRadians(L.Yaw);
			L.HipLocal = K.HipC + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * K.HipR;
			L.Hip = NewObject<USceneComponent>(this); L.Hip->SetupAttachment(Body); L.Hip->SetRelativeLocation(L.HipLocal); L.Hip->RegisterComponent();
			L.A = SpPart(this, L.Hip, *SegA, FVector::ZeroVector);
			L.B = SpPart(this, L.A, *SegB, FVector(SpLA, 0, 0));
			L.C = SpPart(this, L.B, *SegC, FVector(SpLB, 0, 0));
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

ALunarRobots* AEnemyUnit::Robots() const { return TActorIterator<ALunarRobots>(GetWorld()) ? *TActorIterator<ALunarRobots>(GetWorld()) : nullptr; }
ALunarBelts* AEnemyUnit::Belts() const { return TActorIterator<ALunarBelts>(GetWorld()) ? *TActorIterator<ALunarBelts>(GetWorld()) : nullptr; }

void AEnemyUnit::InitGuard(ALunarNest* N, bool bInQueen)
{
	GuardNest = N; bGuardMode = true; bQueen = bInQueen;
	if (bQueen) { BaseDamage = 30.f; } // model a velikost dává druh (InitSpider s ESpiderKind::Queen)
}

// stráž: hráč blízko hnízda = pronásledovat a kousat, jinak se toulat kolem líhní
// ---------- souboj zblízka: žetony útočníků (nejvýš 3), telegrafovaný útok, kroužení ----------
static TArray<TWeakObjectPtr<AEnemyUnit>> GAttackers;
static double GLastWind = -10.0;   // rytmus: další nápřah nejdřív 0,6 s po předchozím (útočí po jednom, ne všichni naráz)

static void PurgeAttackers(const UWorld* W)
{
	GAttackers.RemoveAll([W](const TWeakObjectPtr<AEnemyUnit>& P) { const AEnemyUnit* E = P.Get(); return !E || E->GetWorld() != W || E->IsDead() || E->Health <= 0.f; });
}

bool AEnemyUnit::Claim()
{
	PurgeAttackers(GetWorld());
	const double Now = GetWorld()->GetTimeSeconds();
	GAttackers.RemoveAll([Now](const TWeakObjectPtr<AEnemyUnit>& P) { return Now - P->MeleeSeen > 0.5; }); // přestal bojovat (utekl, ztratil stopu)
	if (bToken && GAttackers.Contains(this)) { return true; }
	bToken = GAttackers.Num() < MaxAttackers;
	if (bToken) { GAttackers.Add(this); AtkCool = FMath::Max(AtkCool, FMath::FRandRange(0.3f, 1.2f)); } // nový útočník chvíli vyčkává
	return bToken;
}

void AEnemyUnit::Release() { GAttackers.Remove(this); bToken = false; }

void AEnemyUnit::Attackers(const UWorld* W, TArray<AEnemyUnit*>& Out)
{
	PurgeAttackers(W);
	const double Now = W->GetTimeSeconds();
	for (const TWeakObjectPtr<AEnemyUnit>& P : GAttackers) { if (Now - P->MeleeSeen < 0.5) { Out.Add(P.Get()); } }
}

FString AEnemyUnit::CombatName() const
{
	switch (Kind)
	{
	case ESpiderKind::Jumper: return TEXT("SKÁKAČ");
	case ESpiderKind::Lantern: return TEXT("SVĚTLUŠKA");
	case ESpiderKind::Queen: return TEXT("KRÁLOVNA SNOVAČŮ");
	default: return MoveKind() == EMove::Slam ? TEXT("SNOVAČ DRTIČ") : bGuardMode ? TEXT("STRÁŽNÝ SNOVAČ") : TEXT("SNOVAČ");
	}
}

void AEnemyUnit::Lure()
{
	if (bQueen || bDead) { return; }
	if (bGuardMode) { Aggro(false); }
	else if (Kind == ESpiderKind::Lantern) { bAggro = true; CallT = FMath::Max(CallT, 2.5f); }
	else if (Kind == ESpiderKind::Spider) { bHunt = true; HuntLost = 0.f; Path.Reset(); LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), GetActorLocation(), 1.f, 3500.f, 1.3f); }
}

bool AEnemyUnit::IsWeakSpot(const FVector& P) const
{
	if (!Planet.IsValid()) { return false; }
	const FVector Pos = GetActorLocation(), Up = (Pos - Planet->Center()).GetSafeNormal();
	return FVector::Dist(P, SpMouth(this, Kind, BaseScale, Pos, Up) + Up * 20.f * BaseScale) < 60.f * FMath::Max(BaseScale, 0.6f);
}

void AEnemyUnit::Stagger(float Secs)
{
	if (bQueen || bDead) { return; }
	StunT = FMath::Max(StunT, Secs); Atk = EAtk::None; AtkT = 0.f; AtkCool = FMath::Max(AtkCool, 0.4f);
}

void AEnemyUnit::Aggro(bool bCall)
{
	const bool bWas = bAggro;
	bAggro = true; AggroLost = 0.f;
	if (!bWas) { LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), GetActorLocation(), 1.f, 3500.f, 1.3f); }
	if (!bCall) { return; }
	for (AEnemyUnit* O : TActorRange<AEnemyUnit>(GetWorld()))
	{
		if (O != this && O->bGuardMode && !O->bAggro && O->GuardNest == GuardNest && FVector::Dist(O->GetActorLocation(), GetActorLocation()) < 700.0) { O->Aggro(false); }
	}
}

AEnemyUnit::EMove AEnemyUnit::MoveKind() const
{
	if (bGuardMode && GuardNest.IsValid() && GuardNest->Tier >= 2) { return EMove::Slam; }
	return bGuardMode ? EMove::Triple : EMove::Lunge;
}

bool AEnemyUnit::TickMelee(float Dt, const FVector& Pos, const FVector& Up, AMyProjectCharacter* Ch, bool& bHold)
{
	if (GetWorld()->GetTimeSeconds() - MeleeSeen > 2.0) { LungeCool = FMath::FRandRange(2.5f, 8.f); AtkCool = FMath::FRandRange(0.2f, 1.5f); } // začátek souboje: každý jindy (ne všichni naráz)
	MeleeSeen = GetWorld()->GetTimeSeconds();
	SpeedMul = 1.f;
	const FVector Me = Ground(Ch->GetActorLocation());
	FVector To = Me - Pos; To -= Up * FVector::DotProduct(To, Up);
	const float D = static_cast<float>(To.Size());
	const float R = FMath::Max(1.f, BaseScale / 0.6f);           // větší pavouk = delší dosah
	AtkCool -= Dt; LungeCool -= Dt;
	TPos = Me;
	if (StunT > 0.f) { StunT -= Dt; Rear = FMath::FInterpTo(Rear, 0.f, Dt, 10.f); bHold = true; return true; }
	if (Atk == EAtk::None && D > 1100.f * R) { Release(); Rear = FMath::FInterpTo(Rear, 0.f, Dt, 6.f); return false; } // ještě běží k hráči
	const bool bTok = Claim();
	const EMove Mv = bLungeOnly ? EMove::Lunge : MoveKind();
	const float WindDur = bLungeOnly ? 1.2f : Mv == EMove::Triple ? 0.6f : Mv == EMove::Slam ? 1.5f : 0.95f;   // delší nápřah: hráč stihne uskočit (playtest 16. 11.)
	const float StrikeDur = Mv == EMove::Triple ? 0.11f : Mv == EMove::Slam ? 0.15f : 0.22f;
	const float RecDur = bLungeOnly ? 0.55f : Mv == EMove::Triple ? 0.6f : Mv == EMove::Slam ? 1.1f : 0.8f;
	const int32 Hits = Mv == EMove::Triple ? 3 : 1;
	const float RearTo = Mv == EMove::Triple ? -0.6f : Mv == EMove::Slam ? 1.4f : 1.f;   // telegraf: snovač se vztyčí, stráž přikrčí hlavu, drtič se vzepne vysoko
	if (Atk != EAtk::None) { TPos = AtkAt; }   // během útoku se dívá a míří na uložené místo, ne na hráče
	auto Aim = [&]() // na uložené místo; když hráč uskočil, kousne do prázdna
	{
		FVector ToA = AtkAt - Pos; ToA -= Up * FVector::DotProduct(ToA, Up);
		const float DA = static_cast<float>(ToA.Size());
		AtkDir = DA > 1.f ? ToA / DA : GetActorForwardVector(); bAtkHit = false;
		StrikeSpd = Mv == EMove::Slam ? 0.f : Mv == EMove::Triple ? FMath::Clamp((DA - 70.f * R) / StrikeDur, 0.f, 1500.f) : FMath::Clamp((DA - 90.f * R) / StrikeDur, 0.f, 3400.f);
	};
	switch (Atk)
	{
	case EAtk::Windup: // nápřah; v poslední třetině bliká: teď uhni
		bHold = true; AtkT += Dt; Rear = RearTo * FMath::Min(1.f, AtkT / (WindDur * 0.6f));
		if (Mv == EMove::Triple) { Rear += 0.12f * FMath::Sin(AtkT * 70.f); }   // stráž cvaká kusadly
		if (AtkT > WindDur * 0.67f) { LunarVisual::HitFlash(this, FMath::Frac(AtkT * 12.f) < 0.5f); FlashLeft = 0.08f; }
		if (AtkT >= WindDur)
		{
			Atk = EAtk::Strike; AtkT = 0.f; AtkN = 0; Aim();
			LunarAudio::PlayAt(this, TEXT("SFX_Hatch"), Pos, 0.8f, 2500.f, Mv == EMove::Slam ? 0.45f : Mv == EMove::Triple ? 1.2f : 0.7f);
		}
		return true;
	case EAtk::Strike:
	{
		AtkT += Dt;
		const float A = FMath::Min(AtkT / StrikeDur, 1.f);
		if (Mv == EMove::Slam) // dupnutí: tělo dopadne, kruh 3,3 m kolem hlavy
		{
			bHold = true; Rear = FMath::Lerp(RearTo, -0.5f, A);
			if (AtkT >= StrikeDur)
			{
				const FVector Hit = Pos + GetActorForwardVector() * 150.f * R;
				LunarFx::Burst(GetWorld(), Hit, FLinearColor(0.6f, 0.58f, 0.55f), 14);
				LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), Hit, 1.f, 4000.f, 0.45f);
				if (FVector::Dist(Ground(Ch->GetActorLocation()), Hit) < 330.f * R && !Ch->IsDodging()) { Ch->Bitten(0.4f, Pos); }
				Atk = EAtk::Recover; AtkT = 0.f;
			}
			return true;
		}
		Rear = RearTo * (1.f - A);
		SpeedMul = StrikeSpd / FMath::Max(Speed, 1.f); TPos = StrikeSpd > 0.f ? Ground(Pos + AtkDir * 1000.f) : Pos;
		const FVector Mouth = SpMouth(this, Kind, BaseScale, Pos, Up);
		if (!bAtkHit && FVector::Dist(Mouth, Ch->GetActorLocation()) < 190.f * R)
		{
			bAtkHit = true;
			if (!Ch->IsDodging()) { Ch->Bitten(Mv == EMove::Triple ? 0.12f : bLungeOnly ? 0.15f : 0.25f, Pos); LunarAudio::PlayAt(this, TEXT("SFX_Bite"), Pos, 1.f, 3000.f, Mv == EMove::Triple ? 1.3f : 1.f); }
		}
		if (AtkT >= StrikeDur) { AtkT = 0.f; Atk = ++AtkN < Hits ? EAtk::Gap : EAtk::Recover; }
		return true;
	}
	case EAtk::Gap: // mezi kousnutími stráže: krátká pauza a znovu zamíří
		bHold = true; AtkT += Dt; Rear = RearTo * 0.7f;
		if (AtkT >= 0.32f) { Atk = EAtk::Strike; AtkT = 0.f; Aim(); LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), Pos, 0.6f, 2000.f, 1.6f); }
		return true;
	case EAtk::Recover: // odkrytý, bere 1,5x (drtič nejdéle)
		bHold = true; AtkT += Dt; Rear = FMath::FInterpTo(Rear, 0.f, Dt, 5.f);
		if (AtkT >= RecDur) { Atk = EAtk::None; AtkT = 0.f; AtkCool = FMath::FRandRange(0.4f, 1.1f); bLungeOnly = false; }
		return true;
	default:
		break;
	}
	Rear = FMath::FInterpTo(Rear, 0.f, Dt, 6.f);
	const bool bMyTurn = GetWorld()->GetTimeSeconds() - GLastWind > 0.6;
	auto StartWind = [&](bool bLunge) { GLastWind = GetWorld()->GetTimeSeconds(); AtkAt = Me; TPos = Me; Atk = EAtk::Windup; AtkT = 0.f; bLungeOnly = bLunge; LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), Pos, 0.9f, 2500.f, bLunge ? 1.4f : Mv == EMove::Slam ? 0.6f : 0.9f); };
	if (bTok) // útočník: dojde k hráči a zaútočí
	{
		const float Start = Mv == EMove::Triple ? 260.f : 330.f;
		if (D < Start * R && AtkCool <= 0.f && bMyTurn) { StartWind(false); bHold = true; }
		else if (D < 200.f * R) { bHold = true; }
		return true;
	}
	// ostatní krouží 5-6 m od hráče, syčí a občas jednorázově vyrazí
	FVector Away = Pos - Me; Away -= Up * FVector::DotProduct(Away, Up);
	const float Rr = 520.f * R + 60.f * FMath::Sin(Seed * 3.f);
	TPos = Ground(Me + Away.GetSafeNormal().RotateAngleAxis(28.f * PatrolSgn, Up) * Rr);
	HissT -= Dt;
	if (HissT <= 0.f) { HissT = FMath::FRandRange(2.5f, 5.f); LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), Pos, 0.5f, 2000.f, 1.7f); }
	if (LungeCool <= 0.f && D < 760.f * R && bMyTurn) { LungeCool = FMath::FRandRange(6.f, 11.f); StartWind(true); bHold = true; }
	return true;
}

bool AEnemyUnit::TickCaller(float Dt, const FVector& Pos, const FVector& Up, bool& bHold)
{
	AMyProjectCharacter* Ch = GetWorld()->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr;
	if (!Ch || Ch->DeathT >= 0.f || Ch->IsDriving()) { bAggro = false; return false; }
	const FVector Me = Ground(Ch->GetActorLocation());
	const float D = static_cast<float>(FVector::Dist(Pos, Me));
	if (!bAggro && (D < 1300.f || (Ch->bFlash && D < 2200.f))) { bAggro = true; CallT = 2.5f; LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), Pos, 1.f, 3500.f, 1.8f); }
	if (bAggro && D > 3500.f) { bAggro = false; Release(); }
	if (!bAggro) { if (Bulb) { Bulb->SetIntensity(30.f); } return false; }
	MeleeSeen = GetWorld()->GetTimeSeconds(); Claim();   // lišta: světluška zabírá místo útočníka, zabij ji a uvolníš ho
	CallT -= Dt;
	const float Warn = FMath::Clamp(1.f - CallT, 0.f, 1.f);   // poslední sekundu před voláním: baňka pulzuje a vztyčí se
	Rear = FMath::FInterpTo(Rear, Warn > 0.f ? 1.f : 0.f, Dt, 8.f);
	if (Bulb) { Bulb->SetIntensity(30.f + Warn * 260.f * (0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 30.f))); }
	if (CallT <= 0.f) // volání: pavouci do 30 m loví hráče
	{
		CallT = 7.f;
		LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), Pos, 1.f, 6000.f, 1.7f);
		LunarFx::Burst(GetWorld(), Pos + Up * 160.f, FLinearColor(3.f, 2.2f, 0.8f), 10);
		for (AEnemyUnit* O : TActorRange<AEnemyUnit>(GetWorld()))
		{
			if (O == this || O->bDead || FVector::Dist(O->GetActorLocation(), Pos) > 3000.0) { continue; }
			if (O->bGuardMode) { O->Aggro(false); } else if (O->Kind == ESpiderKind::Spider) { O->bHunt = true; O->HuntLost = 0.f; }
		}
		if (!bCallTip) { bCallTip = true; if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("Světluška svolává pavouky z okolí! Dokud žije, budou chodit další.")), 4.f); } }
	}
	FVector Away = Pos - Me; Away -= Up * FVector::DotProduct(Away, Up);
	if (D < 800.f) { TPos = Ground(Pos + Away.GetSafeNormal() * 700.f); }   // drží si odstup
	else if (D > 1500.f) { TPos = Me; }
	else { TPos = Me; bHold = true; }
	return true;
}

bool AEnemyUnit::TickGuard(float Dt, const FVector& Pos, const FVector& Up)
{
	ALunarNest* N = GuardNest.Get();
	if (!N || N->bCleared) { bGuardMode = false; Retreat(); return false; }
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	BiteCool -= Dt;
	TKind = ETarget::None;
	AMyProjectCharacter* MeCh = Cast<AMyProjectCharacter>(Me);
	if (MeCh && !bQueen) // každá stráž si hráče všimne sama (hráč může vytáhnout jednu), zblízka svolá sousedy
	{
		const double DMe = FVector::Dist(Pos, Me->GetActorLocation());
		const double See = (MeCh->bFlash ? 1500.0 : 1000.0) * (MeCh->bSprint ? 1.5 : 1.0) * LunarSuit::HearMul(GetWorld());
		if (!bAggro && DMe < See && MeCh->DeathT < 0.f) { Aggro(true); }
		const bool bFar = DMe > 4000.0 || FVector::Dist(Me->GetActorLocation(), N->Center()) > N->AggroRadius() + 3000.0 || MeCh->DeathT >= 0.f;
		AggroLost = bAggro && bFar ? AggroLost + Dt : 0.f;
		if (AggroLost > 3.f) { bAggro = false; Release(); Atk = EAtk::None; Rear = 0.f; TPos = FVector::ZeroVector; }
	}
	if (Me && (bQueen ? FVector::Dist(Me->GetActorLocation(), N->Center()) < N->AggroRadius() + 1500.0 : bAggro))
	{
		TPos = Ground(Me->GetActorLocation());
		bool bQHold = false;
		if (bQueen && TickQueen(Dt, Pos, Up, Me, bQHold)) { return bQHold; }
		const float D = static_cast<float>(FVector::Dist(Pos, TPos));
		if (false && bQueen && WebCool <= 0.f && WebT < 0.f && D > 500.f && D < 2200.f) // (dřív plivání, teď pavučinové koule v TickQueen)
		{
			const FVector Mouth = SpMouth(this, Kind, BaseScale, Pos, Up);
			const float Tf = FMath::Max(D / 1700.f, 0.1f);
			WebPos = Mouth; WebVel = (Me->GetActorLocation() + Me->GetVelocity() * Tf - Mouth) / Tf; WebT = 0.f; WebBot = -2; WebCool = QPhase >= 3 ? 2.5f : 4.f;
			LunarAudio::PlayAt(this, TEXT("SFX_Web"), Pos, 1.f, 4000.f);
		}
		if (!bQueen && Kind != ESpiderKind::Jumper && MeCh) { TickMelee(Dt, Pos, Up, MeCh, bQHold); return bQHold; }
		if (D < (bQueen ? 560.f : 250.f) && Kind != ESpiderKind::Jumper) // skákač nekouše (jen skáče na hledí): kousnutí hráče nadhazuje
		{
			if (BiteCool <= 0.f)
			{
				BiteCool = bQueen ? 1.f : 1.5f;
				if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me)) { Ch->Bitten(bQueen ? 0.5f : 0.25f, Pos); }
				LunarFx::Burst(GetWorld(), Me->GetActorLocation(), FLinearColor(1.5f, 0.1f, 0.1f), 6);
				LunarAudio::PlayAt(this, TEXT("SFX_Bite"), Pos, 1.f, 3000.f);
			}
			return true;
		}
		return false;
	}
	if (bBossOn) { bBossOn = false; BossMusicOn(false); QState = EQueen::Chase; SpeedMul = 1.f; for (FQBall& B : QBalls) { B.T = -1.f; } for (UStaticMeshComponent* M : QBallMesh) { M->SetVisibility(false); } } // hráč utekl od trůnu
	Release();
	// hlídka: chodí po kružnici kolem hnízda (každá stráž jiný poloměr a směr, takže se občas potkají), na zastávkách postojí
	if (PatrolR <= 0.f)
	{
		PatrolR = FMath::FRandRange(0.4f, 0.85f) * LunarNests::WebRadius[N->Tier] + 250.f; PatrolA = FMath::FRandRange(0.f, 2.f * PI);
		PatrolSgn = FMath::RandBool() ? 1.f : -1.f; WanderT = 0.f;
	}
	const FVector Tx = FVector::CrossProduct(N->Dir, FVector::ForwardVector).GetSafeNormal(), Ty = FVector::CrossProduct(N->Dir, Tx);
	if (WanderT > 0.f) { WanderT -= Dt; return true; } // stojí na zastávce
	if (TPos.IsZero() || FVector::Dist(Pos, TPos) < 230.0)
	{
		PatrolA += PatrolSgn * 0.55f;
		if (FMath::FRand() < 0.25f) { WanderT = FMath::FRandRange(1.f, 3.f); }
		TPos = Ground(N->Center() + (Tx * FMath::Cos(PatrolA) + Ty * FMath::Sin(PatrolA)) * PatrolR);
	}
	return false;
}

bool AEnemyUnit::TickQueen(float Dt, const FVector& Pos, const FVector& Up, APawn* Me, bool& bHold)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!bBossOn) // hráč přišel k trůnu: královna se probudí
	{
		bBossOn = true; QT = 0.f; QState = EQueen::Rear;
		LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), Pos, 1.f, 8000.f);
		BossMusicOn(true);
		if (Eco) { Eco->ShowMessage(FText::FromString(TEXT("KRÁLOVNA SNOVAČŮ se probudila.")), 4.f); }
	}
	QT += Dt;
	TickQBalls(Dt, Me);
	const float Frac = BossHealthFrac();
	const int32 Phase = Frac > 0.66f ? 1 : Frac > 0.33f ? 2 : 3;
	if (Phase > QPhase) // nová fáze: zařve, vzepne se a vyvrhne snůšku skákačů
	{
		QPhase = Phase; QState = EQueen::Rear; QT = 0.f; QSummon = 0.5f;
		LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), Pos, 1.f, 8000.f);
		if (Eco) { Eco->ShowMessage(FText::FromString(QPhase == 2 ? TEXT("Královna povolává snůšku!") : TEXT("Královna zuří!")), 3.f); }
	}
	SpeedMul = QPhase >= 3 ? 1.4f : 1.f;
	const FVector ToMe = Ground(Me->GetActorLocation()) - Pos;
	const float D = static_cast<float>(ToMe.Size());
	auto Pulse = [&](float Hz) { LunarVisual::HitFlash(this, FMath::Frac(QT * Hz) < 0.5f); FlashLeft = 0.1f; }; // rudé pulzování = varování
	if (QPhase >= 2) // snůška: z břicha vylezou skákači
	{
		QSummon -= Dt;
		if (QSummon <= 0.f && GuardNest.IsValid())
		{
			QSummon = QPhase >= 3 ? 10.f : 14.f;
			int32 Alive = 0; // nejvýš 4 skákači naráz, jinak by hráče vysáli dřív, než se k ní dostane
			for (const AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { Alive += E->Kind == ESpiderKind::Jumper && !E->bDead && FVector::Dist(E->GetActorLocation(), Pos) < 5000.0 ? 1 : 0; }
			if (Alive < 4) { GuardNest->SpawnBrood(Pos - GetActorForwardVector() * 300.f * BaseScale + Up * 60.f, FMath::Min(2, 4 - Alive)); }
		}
	}
	switch (QState)
	{
	case EQueen::Rear: // vzepnutí: stojí a řve (okno pro útok, bere 1,5x)
		bHold = true; Pulse(3.f); TPos = Ground(Me->GetActorLocation());
		if (QT > 1.8f) { QState = EQueen::Chase; QT = 0.f; }
		return true;
	case EQueen::Windup: // nápřah před rozběhem: přikrčí se a míří
		bHold = true; Pulse(8.f); TPos = Ground(Me->GetActorLocation());
		if (QT > 1.f)
		{
			QState = EQueen::Charge; QT = 0.f;
			QChargeDir = (ToMe - Up * FVector::DotProduct(ToMe, Up)).GetSafeNormal();
			LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), Pos, 0.8f, 6000.f);
		}
		return true;
	case EQueen::Charge: // rozběh rovně přes hráče, kdo stojí v cestě, toho pořádně kousne
		bHold = false; SpeedMul = 3.2f;
		TPos = Ground(Pos + QChargeDir * 1500.f);
		if (D < 520.f * BaseScale && BiteCool <= 0.f)
		{
			BiteCool = 1.5f;
			if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me)) { Ch->Bitten(0.7f, Pos); }
			LunarAudio::PlayAt(this, TEXT("SFX_Bite"), Pos, 1.f, 3000.f);
			QState = EQueen::Chase; QT = 0.f;
		}
		if (QT > 2.2f) { QState = EQueen::Chase; QT = 0.f; }
		return true;
	default:
		break;
	}
	QChargeCool -= Dt; QBallCool -= Dt;
	if (QChargeCool <= 0.f && D > 800.f && D < 2600.f) { QState = EQueen::Windup; QT = 0.f; QChargeCool = QPhase >= 3 ? 6.f : QPhase == 2 ? 9.f : 13.f; return true; }
	if (QBallCool <= 0.f && D > 500.f && D < 3800.f) // hod pavučinou: střídá velkou kouli a salvu
	{
		QueenThrow(SpMouth(this, Kind, BaseScale, Pos, Up), Me);
		QBallCool = QPhase >= 3 ? 3.f : QPhase == 2 ? 4.f : 5.5f;
		bHold = true; QState = EQueen::Rear; QT = 1.3f; // krátce se zastaví a máchne (bez okna 1,5x: vzepnutí po hodu je kratší)
		return true;
	}
	return false;
}

bool AEnemyUnit::TickHunt(float Dt, const FVector& Pos, bool& bHold)
{
	const ALunarPlanet* Pl = Planet.Get();
	AMyProjectCharacter* Ch = GetWorld()->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr;
	if (!Pl || !Ch || Ch->IsDriving() || Ch->DeathT >= 0.f) { bHunt = false; return false; }
	if (ALunarHideSpot* Hs = Ch->HideSpot.Get()) // hráč v úkrytu: kdo ho viděl zalézt nebo slyšel dýchat, úkryt rozerve
	{
		if (!bHunt) { return false; }
		if (Hs->bSeenEnter)
		{
			TPos = Ground(Hs->Mouth());
			if (FVector::Dist(Pos, Hs->Mouth()) < 260.0) { bHold = true; if (Hs->Rip(this, Dt)) { BiteCool = 1.6f; } }
			return true;
		}
		HuntLost += Dt; TPos = Ground(Hs->Mouth() + Hs->Front() * 300.0); // čenichá kolem, pak odejde
		if (HuntLost > 8.f) { bHunt = false; Think = 0.f; return false; }
		return true;
	}
	const FVector Me = Ch->GetActorLocation();
	const double D = FVector::Dist(Pos, Me);
	const bool bInside = Pl->IsInBase(Me), bOpen = ALunarStation::BaseDoorOpen(GetWorld());
	const bool bSafe = bInside && !bOpen;
	const bool bLit = Ch->bFlash || (Pl->IsOnPad(Me) && !bInside);                       // baterka / osvětlená plošina: vidí tě zdaleka
	bool bLure = false;   // světluška hordy osvětlí hráče: vidí ho celá horda
	if (bMarch) { for (const AEnemyUnit* O : TActorRange<AEnemyUnit>(GetWorld())) { if (O->Kind == ESpiderKind::Lantern && !O->bDead && FVector::Dist(O->GetActorLocation(), Me) < 2000.0) { bLure = true; break; } } }
	const double Sight = bSafe ? 0.0 : (bLit || bLure ? 2600.0 : bInside ? 1300.0 : 850.0) * (Ch->bSprint ? 1.6 : 1.0) * LunarSuit::HearMul(GetWorld());   // tlumiče skafandru
	if (!bHunt && D < Sight)
	{
		bHunt = true; HuntLost = 0.f; Path.Reset();
		for (AEnemyUnit* O : TActorRange<AEnemyUnit>(GetWorld())) // sousedé do 7 m se přidají (kdo jde sám, dá se vytáhnout sám)
		{
			if (O != this && O->Kind == ESpiderKind::Spider && !O->bHunt && !O->bGuardMode && FVector::Dist(O->GetActorLocation(), Pos) < 700.0) { O->bHunt = true; O->HuntLost = 0.f; }
		}
		LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), Pos, 1.f, 3500.f);
		static double LastMsg = -100.0;
		if (GetWorld()->GetTimeSeconds() - LastMsg > 20.0) { LastMsg = GetWorld()->GetTimeSeconds(); if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("Něco tě ve tmě ucítilo. Zhasni, schovej se, nebo bojuj.")), 4.f); } }
	}
	if (!bHunt) { return false; }
	HuntLost = (bSafe || D > FMath::Max(Sight * 1.7, 3200.0)) ? HuntLost + Dt : 0.f;
	if (HuntLost > (bSafe ? 10.f : 4.f)) { bHunt = false; Think = 0.f; return false; }    // ztratil stopu
	FVector Out;
	const FVector Door = ALunarStation::BaseDoorFor(GetWorld(), Pos, Out);   // přední, nebo zadní vchod (otevřený / bližší)
	if (bInside && !Pl->IsInBase(Pos)) // hráč je uvnitř: přes dveře
	{
		TPos = Ground(bOpen && FVector::Dist(Pos, Out) < 220.0 ? Me : Out);
		if (!bOpen && FVector::Dist(Pos, Out) < 320.0) // zavřeno: škrábe na dveře
		{
			bHold = true; ScratchT -= Dt;
			if (ScratchT <= 0.f) { ScratchT = FMath::FRandRange(0.6f, 1.6f); LunarAudio::PlayAt(this, FMath::FRand() < 0.5f ? TEXT("SFX_Chitin") : TEXT("SFX_Clunk"), Door + FVector(0, 0, 120), 0.9f, 2500.f); }
		}
		return true;
	}
	TPos = Ground(Me);
	TickMelee(Dt, Pos, (Pos - Pl->Center()).GetSafeNormal(), Ch, bHold);
	return true;
}

void AEnemyUnit::QueenThrow(const FVector& Mouth, APawn* Me)
{
	const FVector Aim = Me->GetActorLocation() + FVector(0, 0, 40);
	const bool bBig = bQBigNext; bQBigNext = !bQBigNext;
	const int32 N = bBig ? 1 : (QPhase >= 3 ? 5 : QPhase == 2 ? 4 : 3);
	const float Spd = bBig ? 1300.f : 1800.f;
	const float Tf = FMath::Max(static_cast<float>(FVector::Dist(Mouth, Aim)) / Spd, 0.2f);
	const FVector Lead = Aim + Me->GetVelocity() * Tf * (bBig ? 0.6f : 0.9f);
	const FVector Side = FVector::CrossProduct((Lead - Mouth).GetSafeNormal(), (Mouth - GetActorLocation()).GetSafeNormal() + FVector(0, 0, 1)).GetSafeNormal();
	int32 Put = 0;
	for (FQBall& B : QBalls)
	{
		if (Put >= N) { break; }
		if (B.T >= 0.f) { continue; }
		const float Off = N == 1 ? 0.f : (Put - (N - 1) * 0.5f) * 260.f;     // salva: vějíř přes cestu hráče
		B.P = Mouth; B.V = (Lead + Side * Off - Mouth) / Tf; B.T = 0.f; B.bBig = bBig; ++Put;
	}
	LunarAudio::PlayAt(this, TEXT("SFX_Web"), Mouth, 1.f, 5000.f);
	LunarAudio::PlayAt(this, TEXT("SFX_NestRoar"), Mouth, 0.5f, 5000.f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: queen throw %s x%d phase=%d"), bBig ? TEXT("big") : TEXT("salvo"), Put, QPhase);
}

void AEnemyUnit::TickQBalls(float Dt, APawn* Me)
{
	if (QBallMesh.Num() == 0)
	{
		for (int32 I = 0; I < 6; ++I)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			M->SetupAttachment(RootComponent); M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetVisibility(false); M->RegisterComponent();
			LunarVisual::Tint(M, FLinearColor(0.9f, 0.93f, 1.f), 1.6f);
			QBallMesh.Add(M);
		}
	}
	AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me);
	for (int32 I = 0; I < 6; ++I)
	{
		FQBall& B = QBalls[I];
		UStaticMeshComponent* M = QBallMesh[I];
		if (B.T < 0.f) { M->SetVisibility(false); continue; }
		B.T += Dt; B.P += B.V * Dt;
		M->SetVisibility(true);
		M->SetWorldLocationAndRotation(B.P, FRotator(B.T * 400.f, B.T * 230.f, 0.f));
		M->SetWorldScale3D(FVector(B.bBig ? 1.3f : 0.55f) * (1.f + 0.08f * FMath::Sin(B.T * 20.f)));
		if (Ch && FVector::Dist(Ch->GetActorLocation(), B.P) < (B.bBig ? 230.f : 140.f)) // zásah: dílek života pod pavučinou
		{
			Ch->WebHit(B.bBig ? 25.f : 8.f, B.bBig ? 8.f : 4.f, B.bBig ? 2.5f : 0.8f);
			LunarFx::Burst(GetWorld(), B.P, FLinearColor(0.9f, 0.9f, 0.95f), B.bBig ? 14 : 6);
			B.T = -1.f;
		}
		else if (B.T > 3.f) { LunarFx::Burst(GetWorld(), B.P, FLinearColor(0.9f, 0.9f, 0.95f), 4); B.T = -1.f; }
	}
}

void AEnemyUnit::BossMusicOn(bool bOn)
{
	ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (DN) { DN->DuckMusic(bOn); }
	if (bOn && !BossMusic)
	{
		if (USoundBase* S = LunarAudio::Load(TEXT("music_boss")))
		{
			BossMusic = UGameplayStatics::CreateSound2D(this, S, 1.f, 1.f, 0.f, nullptr, true, false);
			if (BossMusic) { BossMusic->bIsUISound = true; LunarAudio::Track(BossMusic, 0.7f, 0); BossMusic->FadeIn(1.5f, 1.f); }
		}
	}
	else if (!bOn && BossMusic) { BossMusic->FadeOut(3.f, 0.f); BossMusic = nullptr; }
}

void AEnemyUnit::Retreat()
{
	if (bRetreat || !Planet.IsValid()) { return; }
	if (JState == EJump::Attached) { Detach(false); } // ráno skákač pustí hledí a uteče
	bRetreat = true; bChasePlayer = false; bHunt = false; TKind = ETarget::None; RetreatT = 0.f;
	PlanPath(Home);
}

// cíl: skóre = (prach + základ) / (vzdálenost v 10 m + 1)^1.3, s trochou náhody, ať se pavouci rozdělí
void AEnemyUnit::ChooseTarget()
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector Pos = GetActorLocation();
	const ETarget OldK = TKind;
	const int32 OldI = TIndex;
	float Best = -1.f;
	auto Consider = [&](ETarget K, int32 I, ALunarTower* T, const FVector& P, double Value)
	{
		const float D = static_cast<float>(FVector::Dist(Pos, P)) / 1000.f;
		const float Sc = static_cast<float>(Value + 4.0) / FMath::Pow(D + 1.f, 1.3f) * FMath::FRandRange(0.85f, 1.15f) * (K == OldK && I == OldI ? 1.25f : 1.f);
		if (Sc > Best) { Best = Sc; TKind = K; TIndex = I; TTower = T; TPos = P; }
	};
	Consider(ETarget::Base, -1, nullptr, Pl->PoleTop(), 25.0);
	if (const ALunarBelts* Bl = Belts())
	{
		TArray<int32> Ids;
		Bl->ContainerIds(Ids);
		for (int32 I : Ids) { if (Bl->ContainerStore(I) > 0.5) { Consider(ETarget::Container, I, nullptr, Bl->ContainerPos(I), Bl->ContainerStore(I)); } }
	}
	for (ALunarTower* T : TActorRange<ALunarTower>(GetWorld()))
	{
		if (T->IsGhost() || (T->IsDisabled() && T->DustValue() < 0.5)) { continue; }
		Consider(ETarget::Tower, T->GetUniqueID(), T, T->GetActorLocation(), T->DustValue() + (T->Kind == ETowerKind::Light ? 6.0 : 3.0));
	}
	if (const ALunarRobots* R = Robots())
	{
		for (int32 I = 0; I < R->Count(); ++I)
		{
			if (R->IsStunned(I) && R->BotKg(I) < 0.3) { continue; }
			Consider(ETarget::Robot, I, nullptr, R->BotPos(I), R->BotKg(I) + 35.0); // stroje pavouky lákají (omráčí je a vyžerou)
		}
	}
	if (TKind != OldK || TIndex != OldI) { Bites = 0; PlanPath(TPos); }
}

// A* po mřížce 2 m v tečné rovině (gnómonická projekce jako u robotů). Budovy a věže jsou překážky, dostřel věží a hlavně kužel
// reflektoru zdražují políčka: pavouk je obchází, pokud to jde. ponytail: max 7000 rozvinutých políček, jinak k nejbližšímu dosaženému
bool AEnemyUnit::PlanPath(const FVector& To)
{
	Path.Reset(); PathI = 0; Repath = 2.5f + FMath::FRand();
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return false; }
	const FVector From = GetActorLocation(), C = Pl->Center();
	const double R = Pl->Radius, Cell = 200.0, Margin = 1600.0;
	const FVector Hm = ((From - C).GetSafeNormal() + (To - C).GetSafeNormal()).GetSafeNormal();
	FVector T1 = FVector::CrossProduct(Hm, FVector::ForwardVector);
	if (T1.SizeSquared() < 1e-4) { T1 = FVector::CrossProduct(Hm, FVector::RightVector); }
	T1.Normalize();
	const FVector T2 = FVector::CrossProduct(Hm, T1);
	auto ToXY = [&](const FVector& P) { const FVector V = (P - C).GetSafeNormal(); const double D = FMath::Max(FVector::DotProduct(V, Hm), 0.2); return FVector2D(R * FVector::DotProduct(V, T1) / D, R * FVector::DotProduct(V, T2) / D); };
	auto World = [&](const FVector2D& Q) { return Pl->SurfacePoint(Hm * R + T1 * Q.X + T2 * Q.Y); };
	const FVector2D A = ToXY(From), B = ToXY(To);
	const FVector2D Lo(FMath::Min(A.X, B.X) - Margin, FMath::Min(A.Y, B.Y) - Margin);
	const int32 W = FMath::Clamp(FMath::CeilToInt((FMath::Abs(A.X - B.X) + 2.0 * Margin) / Cell), 4, 110), H = FMath::Clamp(FMath::CeilToInt((FMath::Abs(A.Y - B.Y) + 2.0 * Margin) / Cell), 4, 110);
	struct FCirc { FVector2D P; double R; float W; };
	TArray<FCirc> Obs, Danger;
	for (ALunarTower* T : TActorRange<ALunarTower>(GetWorld()))
	{
		if (T->IsGhost()) { continue; }
		const FVector2D P = ToXY(T->GetActorLocation());
		if (T != TTower.Get()) { Obs.Add({ P, LunarTowers::Footprint[static_cast<int32>(T->Kind)] + 80.0, 0.f }); }
		if (!T->IsDisabled() && T->Kind != ETowerKind::Depot) { Danger.Add({ P, T->GetRange(), T->Kind == ETowerKind::Light ? 0.6f : 0.25f }); } // dostřel věží je jen přirážka: pavouk zkusí obejít, ale k cíli dojde
	}
	if (const ALunarBelts* Bl = Belts())
	{
		TArray<int32> Ids;
		Bl->ContainerIds(Ids);
		for (int32 I : Ids) { if (!(TKind == ETarget::Container && I == TIndex)) { Obs.Add({ ToXY(Bl->ContainerPos(I)), 150.0, 0.f }); } }
	}
	const bool bBaseOpen = TKind == ETarget::Base && !bRetreat; // k základně smí, jinak ji obchází
	const FVector2D BaseXY = ToXY(Pl->PoleTop());
	TArray<float> CC; CC.Init(-1.f, W * H);
	auto CostAt = [&](int32 I) -> float
	{
		if (CC[I] >= 0.f) { return CC[I]; }
		const FVector2D Q(Lo.X + (I % W) * Cell, Lo.Y + (I / W) * Cell);
		float Cst = 1.f;
		for (const FCirc& O : Obs) { if (FVector2D::Distance(Q, O.P) < O.R) { Cst = 1e6f; break; } }
		if (Cst < 1e5f && !bBaseOpen && FVector2D::Distance(Q, BaseXY) < 3600.0)
		{
			const FVector L = World(Q) - Pl->PoleTop();
			if (LunarBase::Inside(L.X, L.Y, 160.0)) { Cst = 1e6f; }
		}
		float Dg = 0.f;
		for (const FCirc& D : Danger) { const double Dd = FVector2D::Distance(Q, D.P); if (Dd < D.R) { Dg += D.W * static_cast<float>(1.0 - Dd / D.R); } }
		Cst += FMath::Min(Dg, 1.2f);
		CC[I] = Cst;
		return Cst;
	};
	auto Idx = [&](const FVector2D& P) { return FMath::Clamp(FMath::RoundToInt((P.X - Lo.X) / Cell), 0, W - 1) + FMath::Clamp(FMath::RoundToInt((P.Y - Lo.Y) / Cell), 0, H - 1) * W; };
	const int32 SI = Idx(A), GI = Idx(B);
	TArray<float> G; G.Init(1e30f, W * H);
	TArray<int32> Par; Par.Init(-1, W * H);
	struct FNode { int32 I; float F; };
	TArray<FNode> Open;
	auto Less = [](const FNode& X, const FNode& Y) { return X.F < Y.F; };
	auto Hd = [&](int32 I) { return static_cast<float>(FVector2D(I % W - GI % W, I / W - GI / W).Size()); };
	G[SI] = 0.f;
	Open.HeapPush({ SI, Hd(SI) }, Less);
	int32 BestI = SI, Steps = 0;
	float BestH = Hd(SI);
	while (Open.Num() > 0 && Steps++ < 7000)
	{
		FNode N; Open.HeapPop(N, Less);
		if (N.I == GI) { BestI = GI; break; }
		const int32 X = N.I % W, Y = N.I / W;
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 DX = -1; DX <= 1; ++DX)
			{
				if ((DX == 0 && DY == 0) || X + DX < 0 || Y + DY < 0 || X + DX >= W || Y + DY >= H) { continue; }
				const int32 NI = N.I + DX + DY * W;
				const float Cn = NI == GI ? 1.f : CostAt(NI);
				if (Cn > 1e5f) { continue; }
				const float Ng = G[N.I] + (DX && DY ? 1.414f : 1.f) * 0.5f * (Cn + (N.I == SI ? 1.f : FMath::Min(CostAt(N.I), 50.f)));
				if (Ng < G[NI]) { G[NI] = Ng; Par[NI] = N.I; Open.HeapPush({ NI, Ng + Hd(NI) }, Less); if (Hd(NI) < BestH) { BestH = Hd(NI); BestI = NI; } }
			}
		}
	}
	TArray<int32> Rev;
	for (int32 I = BestI; I >= 0 && Rev.Num() < W * H; I = Par[I]) { Rev.Add(I); }
	for (int32 K = Rev.Num() - 2; K >= 0; K -= 2) { Path.Add(World(FVector2D(Lo.X + (Rev[K] % W) * Cell, Lo.Y + (Rev[K] / W) * Cell))); }
	if (BestI == GI) { Path.Add(To); }
	return BestI == GI;
}

void AEnemyUnit::TickWeb(float Dt, const FVector& Mouth)
{
	if (WebT < 0.f) { if (WebBall) { WebBall->SetVisibility(false); Thread->SetVisibility(false); } return; }
	if (!WebBall)
	{
		auto Make = [&](const TCHAR* Shape)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
			M->SetupAttachment(RootComponent);
			M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
			M->RegisterComponent();
			LunarVisual::Tint(M, FLinearColor(0.92f, 0.94f, 1.f), 1.2f);
			return M;
		};
		WebBall = Make(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		Thread = Make(TEXT("/Engine/BasicShapes/Cube.Cube"));
		WebBall->SetWorldScale3D(FVector(0.3f));
	}
	WebT += Dt;
	WebPos += WebVel * Dt;
	ALunarRobots* R = Robots();
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	if (WebBot == -2 && Me && FVector::Dist(Me->GetActorLocation(), WebPos) < 170.0) // královna trefila hráče
	{
		if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(Me)) { Ch->Webbed(3.f); }
		LunarFx::Burst(GetWorld(), WebPos, FLinearColor(0.9f, 0.9f, 0.95f), 8);
		WebT = -1.f;
	}
	else if (WebBot >= 0 && R && WebBot < R->Count() && FVector::Dist(R->BotPos(WebBot), WebPos) < 160.0)
	{
		R->Stun(WebBot, 12.f);
		if (Director.IsValid()) { Director->NoteStun(); }
		LunarFx::Burst(GetWorld(), WebPos, FLinearColor(0.9f, 0.9f, 0.95f), 8);
		WebT = -1.f;
	}
	else if (WebT > 1.3f) { LunarFx::Burst(GetWorld(), WebPos, FLinearColor(0.9f, 0.9f, 0.95f), 4); WebT = -1.f; }
	const bool bOn = WebT >= 0.f;
	WebBall->SetVisibility(bOn); Thread->SetVisibility(bOn);
	if (!bOn) { return; }
	WebBall->SetWorldLocation(WebPos);
	const FVector D = WebPos - Mouth;
	Thread->SetWorldLocationAndRotation((WebPos + Mouth) * 0.5, D.Rotation());
	Thread->SetWorldScale3D(FVector(D.Size() / 100.f, 0.012f, 0.012f));
}

bool AEnemyUnit::Act(float Dt, const FVector& Pos, const FVector& Up)
{
	const ALunarPlanet* Pl = Planet.Get();
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const int32 Day = Eco ? Eco->GetDay() : 1;
	const double BellyCap = 12.0 + 2.0 * Day;
	const FVector Mouth = SpMouth(this, Kind, BaseScale, Pos, Up);
	ActT -= Dt;
	auto Eat = [&](double Got)
	{
		if (Got <= 0.0) { return; }
		Belly += Got;
		if (Director.IsValid()) { Director->NoteEaten(Got); }
		if (ActT <= 0.f) { ActT = 0.45f; LunarFx::Burst(GetWorld(), Mouth, LunarVisual::Dust, 4); }
		if (Belly >= BellyCap) { Retreat(); }
	};
	switch (TKind)
	{
	case ETarget::Base:
	{
		const FVector L = Pos - Pl->PoleTop();
		if (!LunarBase::Inside(L.X, L.Y, 280.0)) { return false; }
		if (ActT <= 0.f) // kousne do základny; po čtyřech kousnutích odejde
		{
			ActT = 1.4f;
			if (Director.IsValid()) { Director->DamageBase(BaseDamage * 0.5f); }
			LunarFx::Burst(GetWorld(), Mouth, FLinearColor(1.f, 0.75f, 0.2f), 8);
			LunarAudio::PlayAt(this, TEXT("SFX_Hit"), Pos, 0.8f, 3000.f);
			if (++Bites >= 4) { Retreat(); }
		}
		return true;
	}
	case ETarget::Container:
	{
		ALunarBelts* Bl = Belts();
		if (!Bl || FVector::Dist(Pos, TPos) > 330.0) { return false; }
		const double Got = Bl->ContainerTake(TIndex, 2.5 * Dt);
		if (Got <= 0.0) { Think = 0.f; return false; }
		Eat(Got);
		return true;
	}
	case ETarget::Tower:
	{
		ALunarTower* T = TTower.Get();
		if (!T) { Think = 0.f; return false; }
		TPos = T->GetActorLocation();
		if (FVector::Dist(Pos, TPos) > LunarTowers::Footprint[static_cast<int32>(T->Kind)] + 200.0) { return false; }
		if (T->Kind != ETowerKind::Heavy && T->DustValue() > 0.05) { Eat(T->EatDust(2.5 * Dt)); }
		else if (!T->IsDisabled()) { if (ActT <= 0.f) { ActT = 1.f; T->Bite(7.f + Day); LunarFx::Burst(GetWorld(), Mouth, FLinearColor(1.f, 0.6f, 0.2f), 5); } }
		else { Think = 0.f; return false; }
		return true;
	}
	case ETarget::Robot:
	{
		ALunarRobots* R = Robots();
		if (!R || TIndex >= R->Count()) { Think = 0.f; return false; }
		const FVector BP = R->BotPos(TIndex);
		const FVector BV = FVector::Dist(BP, BotLast) < 400.0 ? (BP - BotLast) / FMath::Max(Dt, 0.001f) : FVector::ZeroVector;
		BotLast = BP; TPos = BP;
		const float D = static_cast<float>(FVector::Dist(Pos, BP));
		if (!R->IsStunned(TIndex))
		{
			if (D < 1100.f && WebCool <= 0.f && WebT < 0.f) // stroje jsou rychlé: pavouk na ně plivne pavučinu s předstihem
			{
				const float Tf = FMath::Max(static_cast<float>(FVector::Dist(Mouth, BP)) / 1700.f, 0.1f);
				const FVector Aim = BP + BV * Tf + Up * 40.0;
				WebPos = Mouth; WebVel = (Aim - Mouth) / Tf; WebT = 0.f; WebBot = TIndex; WebCool = 3.5f;
				LunarAudio::PlayAt(this, TEXT("SFX_Web"), Pos, 0.9f, 2500.f);
			}
			return false;
		}
		if (D > 280.f) { return false; }
		Eat(R->EatBot(TIndex, 2.0 * Dt));
		if (R->BotKg(TIndex) < 0.05) { Think = 0.f; }
		return true;
	}
	default: return false;
	}
}

void AEnemyUnit::TickSpider(float Dt)
{
	const ALunarPlanet* Pl = Planet.Get();
	const FVector Pos = GetActorLocation(), Up = (Pos - Pl->Center()).GetSafeNormal();
	LitT -= Dt; if (LitT <= 0.f) { Lit = 0.f; }
	WebCool -= Dt;
	TickWeb(Dt, SpMouth(this, Kind, BaseScale, Pos, Up));
	if (Speed <= 0.f) { return; } // stojící pavouk z testu
	if (MaxHealth <= 0.f) { MaxHealth = Health; }
	if (Kind == ESpiderKind::Jumper && TickJumper(Dt, Pos, Up)) { return; }
	const bool bJumper = Kind == ESpiderKind::Jumper;
	bool bHold = false;
	if (bRetreat)
	{
		RetreatT += Dt;
		if (FVector::Dist(Pos, Home) < 450.0 || RetreatT > 30.f) { Destroy(); return; } // zalezl do doupěte (se snědeným prachem)
	}
	else if (bChasePlayer) {} // skákač běží rovnou na hráče (cíl nastavil TickJumper)
	else if (bGuardMode)
	{
		bHold = TickGuard(Dt, Pos, Up);
	}
	else if (Kind == ESpiderKind::Spider && TickHunt(Dt, Pos, bHold)) {} // noční lov hráče
	else if (Kind == ESpiderKind::Lantern && TickCaller(Dt, Pos, Up, bHold)) {} // světluška hráče uviděla: svolává
	else if (bMarch) // horda: jde dál, u cíle zmizí za obzorem
	{
		TPos = MarchTo;
		if (FVector::Dist(Pos, MarchTo) < 900.0) { Destroy(); return; }
	}
	else
	{
		Think -= Dt;
		if (Think <= 0.f || TKind == ETarget::None) { Think = 1.5f + FMath::FRand(); ChooseTarget(); }
		bHold = Act(Dt, Pos, Up);
		if (!IsValid(this) || IsActorBeingDestroyed()) { return; }
	}
	const FVector GoalP = bRetreat ? Home : TPos;
	Repath -= Dt;
	// ponytail: A* (až 7000 kroků) nejvýš jednou za 0,5 s na pavouka. Dřív se při nedosažitelném cíli (zavřená základna) plánovalo KAŽDÝ snímek
	const bool bStale = Path.Num() == 0 || FVector::Dist(Path.Last(), GoalP) > 500.0;
	const bool bDirect = bChasePlayer || bHunt || bMarch || bAggro;   // za hráčem rovnou (A* jen k budovám a na hlídce)
	if (!bDirect && (Repath <= 0.f || (bStale && Repath < 2.f))) { PlanPath(GoalP); }
	while (PathI < Path.Num() - 1 && FVector::Dist(Pos, Path[PathI]) < 230.0) { ++PathI; }
	const FVector Way = !bDirect && Path.IsValidIndex(PathI) ? Path[PathI] : GoalP;
	FVector Dir = Way - Pos; Dir -= Up * FVector::DotProduct(Dir, Up); Dir = Dir.GetSafeNormal();
	const FVector Side = FVector::CrossProduct(Up, Dir);
	if (Atk != EAtk::Strike) { Dir += Side * (FMath::Sin(GetWorld()->GetTimeSeconds() * (bJumper ? 4.3f : 1.7f) + Seed) * 0.45f); } // kroucení: pavouk nejde jako po pravítku (výpad jde rovně)
	const double Gap = 320.0 * FMath::Max(BaseScale / 0.6f, 0.35f);
	for (const AEnemyUnit* O : TActorRange<AEnemyUnit>(GetWorld())) // rozestup od ostatních
	{
		const FVector V = Pos - O->GetActorLocation();
		const double D = V.Size();
		if (O != this && !O->IsAttached() && D > 1.0 && D < Gap) { Dir += V / D * (1.0 - D / Gap) * 0.9; }
	}
	Dir -= Up * FVector::DotProduct(Dir, Up); Dir = Dir.GetSafeNormal();
	const float Sp = bHold || (bJumper && !bBurst) ? 0.f : Speed * SpeedMul * (1.f - 0.55f * Lit) * (bRetreat ? 0.85f : 1.f);
	FVector Face = bHold ? (GoalP - Pos) : Dir; Face -= Up * FVector::DotProduct(Face, Up);
	if (bJumper && !bBurst) { Face = Face.RotateAngleAxis(Twitch, Up); } // skákač: mezi dávkami cukne hlavou do strany
	const FVector Fwd = FMath::Lerp(GetActorForwardVector(), Face.GetSafeNormal(), FMath::Min(1.f, Dt * (bJumper ? 18.f : 6.f))).GetSafeNormal();
	FVector Next = Ground(Pos + Dir * Sp * Dt);
	const bool bDoorway = bHunt && ALunarStation::NearOpenDoor(GetWorld(), Next, 190.0); // otevřenými dveřmi projde
	if (Pl->IsInBase(Next) && !Pl->IsInBase(Pos) && !bDoorway) // zeď základny: zkusit obejít do strany, jinak stát (kousat jde i zvenku)
	{
		bool bOk = false;
		for (const float Turn : { 60.f, -60.f, 110.f, -110.f })
		{
			const FVector Alt = Ground(Pos + Dir.RotateAngleAxis(Turn, Up) * Sp * Dt);
			if (!Pl->IsInBase(Alt)) { Next = Alt; bOk = true; break; }
		}
		if (!bOk) { Next = Pos; }
	}
	MoveVel = (Next - Pos) / FMath::Max(Dt, 0.001f);
	const FVector Up2 = (Next - Pl->Center()).GetSafeNormal();
	const float Bob = bJumper ? 1.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 38.f + GetUniqueID()) : 4.f * BaseScale * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f + GetUniqueID());
	const FVector Shake = bJumper ? FVector(FMath::FRandRange(-0.7f, 0.7f), FMath::FRandRange(-0.7f, 0.7f), 0.f) : FVector::ZeroVector; // skákač se třese
	if (bQueen && bBossOn) { Rear = FMath::FInterpTo(Rear, QState == EQueen::Rear ? 0.8f : QState == EQueen::Windup ? -0.6f : 0.f, Dt, 6.f); } // královna: vzepnutí / přikrčení před rozběhem
	FQuat Q = FRotationMatrix::MakeFromXZ(Fwd - Up2 * FVector::DotProduct(Fwd, Up2), Up2).ToQuat();
	if (Rear > 0.01f) { Q = Q * FRotator(30.f * Rear, 0.f, 0.f).Quaternion(); } // nápřah: vztyčí se na předních nohách
	SetActorLocationAndRotation(Next + Up2 * (Bob + Rear * 40.f * BaseScale) + Shake, Q);

	// kroky: noha, která zůstala moc daleko za svou klidovou polohou, přeskočí kousek před ni (jen když druhá skupina stojí)
	const FTransform T = RootComponent->GetComponentTransform();
	bool bMoving[2] = { false, false };
	for (const FLeg& L : Legs) { bMoving[L.Group] |= L.StepT >= 0.f; }
	const float StepDist = 70.f * BaseScale * SpK(Kind).StepMul, StepTime = FMath::Clamp(StepDist / FMath::Max(Speed, 1.f) * 0.55f, bJumper ? 0.035f : 0.12f, 0.3f);
	for (FLeg& L : Legs)
	{
		const float R = FMath::DegreesToRadians(L.Yaw);
		const FVector Rest = Ground(T.TransformPosition(L.HipLocal + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * L.Reach - FVector(0, 0, L.HipLocal.Z)));
		if (L.StepT < 0.f && (!bMoving[1 - L.Group] || FVector::Dist(L.Foot, Rest) > StepDist * 3.f) && FVector::Dist(L.Foot, Rest) > StepDist)
		{
			L.From = L.Foot; L.To = Ground(Rest + Dir * StepDist * 0.6f * (Sp > 0.f ? 1.f : 0.f)); L.StepT = 0.f; bMoving[L.Group] = true;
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

// ---------- skákač: cupitá v trhaných dávkách, přikrčí se a skočí hráči na hledí, přisátý vysává prach (pak kredity) ----------
// nohy podle těla (bez došlapů): Spread = jak daleko od kyčle (1 = klidová poloha), Lift = výška chodidel (0 = rovina pod tělem,
// 1 = výška kyčle), Wiggle = škubání. Ve vzduchu míří přední pár dopředu.
void AEnemyUnit::PoseLegs(const FTransform& T, float Spread, float Lift, float Wiggle)
{
	for (int32 J = 0; J < Legs.Num(); ++J)
	{
		FLeg& L = Legs[J];
		float Yaw = L.Yaw + Wiggle * 9.f * FMath::Sin(JT * 23.f + J * 1.7f);
		if (Lift > 0.3f && J % 4 == 0) { Yaw *= 0.5f; }
		const float R = FMath::DegreesToRadians(Yaw);
		L.Foot = T.TransformPosition(FVector(L.HipLocal.X, L.HipLocal.Y, L.HipLocal.Z * Lift) + FVector(FMath::Cos(R), FMath::Sin(R), 0.f) * L.Reach * Spread);
		L.StepT = -1.f;
		SolveLeg(L, T);
	}
}

void AEnemyUnit::Leap(const FVector& To, float Dur, bool bThrow)
{
	JFrom = GetActorLocation(); JTo = To; JT = 0.f; JDur = Dur; bThrown = bThrow; JState = EJump::Air;
	LunarAudio::PlayAt(this, TEXT("SFX_Hatch"), JFrom, 0.45f, 1800.f);
}

void AEnemyUnit::Detach(bool bThrow)
{
	AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(GetAttachParentActor());
	if (!Ch) { Ch = GetWorld()->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr; }
	if (Ch) { Ch->DetachJumper(this); }
	Slot = -1;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorHiddenInGame(false);
	SetActorScale3D(FVector(BaseScale));
	if (UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(RootComponent)) { Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly); }
	if (!Ch || !Planet.IsValid()) { JState = EJump::Ground; return; }
	// odhodí ho před hráče (strhnutí dál, samo seskočí blíž), chvíli leží omráčený na zádech
	const UCameraComponent* Cam = Ch->GetFirstPersonCameraComponent();
	const FVector Up = (Ch->GetActorLocation() - Planet->Center()).GetSafeNormal();
	FVector Fwd = Cam->GetForwardVector(); Fwd = (Fwd - Up * FVector::DotProduct(Fwd, Up)).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Up, Fwd);
	SetActorLocation(Cam->GetComponentLocation() + Cam->GetForwardVector() * 40.f);
	Leap(Ground(Ch->GetActorLocation() + Fwd * (bThrow ? 380.f : 220.f) + Right * FMath::FRandRange(-150.f, 150.f)), bThrow ? 0.55f : 0.4f, true);
	StunFor = bThrow ? 1.8f : 0.3f;
	JumpCool = bThrow ? 4.f : 2.f; // po strhnutí má hráč chvíli na výstřel, než skočí znovu
}

void AEnemyUnit::TearOff()
{
	if (JState != EJump::Attached) { return; }
	Detach(true);
	LunarAudio::Play2D(this, TEXT("SFX_Bite"), 0.6f);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(TEXT("Strhnutý skákač leží omráčený. Zastřel ho!")), 3.f); }
}

bool AEnemyUnit::TickJumper(float Dt, const FVector& Pos, const FVector& Up)
{
	JumpCool -= Dt;
	JT += Dt;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AMyProjectCharacter* Ch = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
	UCameraComponent* Cam = Ch ? Ch->GetFirstPersonCameraComponent() : nullptr;
	switch (JState)
	{
	case EJump::Attached:
	{
		if (!Ch || !Cam) { Detach(false); return true; }
		// místo na hledí: hlava míří ke středu obrazu a trochu k nám (jsou vidět oči a břicho), jemné chvění a dýchání
		const FVector S = JumperSlot[FMath::Clamp(Slot, 0, 2)];
		const FVector ToC = FVector(0.f, -S.Y, -S.Z).GetSafeNormal();
		const FVector F = (ToC * 0.75f - FVector::ForwardVector * 0.65f).GetSafeNormal();
		const FVector U = (FVector::ForwardVector - F * FVector::DotProduct(FVector::ForwardVector, F)).GetSafeNormal();
		const FQuat Q = FQuat(U, FMath::DegreesToRadians(5.f * FMath::Sin(JT * 3.1f + Slot))) * FRotationMatrix::MakeFromXZ(F, U).ToQuat();
		const FVector Jit(0.f, 0.35f * FMath::Sin(JT * 17.f + Slot * 2.f), 0.35f * FMath::Sin(JT * 13.f + Slot));
		SetActorRelativeLocation(S + Jit);
		SetActorRelativeRotation(Q);
		SetActorRelativeScale3D(FVector(JumperFaceScale * (1.f + 0.035f * FMath::Sin(JT * 7.f))));
		SetActorHiddenInGame(Ch->GetMapView() != 0);
		PoseLegs(RootComponent->GetComponentTransform(), 0.92f, 0.05f, 1.f);
		// vysávání v procentech: 2 % za sekundu a každou sekundou na hledí ×1,1 (2 % + 2,2 % + 2,42 % …), každý skákač zvlášť,
		// takže tři skákači berou od začátku 6 %/s. Nejdřív prach z nádrže, když je prázdná, tak kredity. Nikdy sám neodejde,
		// dokud je co sát: jediná obrana je strhnout ho (F) nebo zastřelit
		DrainT -= Dt;
		if (DrainT <= 0.f)
		{
			DrainT = 0.5f;
			ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
			if (!Eco) { return true; }
			const double Pct = FMath::Min(0.5 * JumperDrainPct * FMath::Pow(1.1, static_cast<double>(JT)), 1.0); // podíl za tento půlsekundový krok
			if (Eco->GetInventory() > 0.02)
			{
				const double Kg = Eco->TakeDust(FMath::Max(Eco->GetInventory() * Pct, 0.01));
				Belly += Kg; if (Director.IsValid()) { Director->NoteEaten(Kg); }
			}
			else if (Eco->GetCredits() >= 0.5)
			{
				const double Kr = FMath::Min(Eco->GetCredits(), FMath::Max(Eco->GetCredits() * Pct, 1.0));
				Eco->AddCredits(-Kr); StolenKr += Kr;
			}
			else { Retreat(); return true; } // není co sát: seskočí a uteče do hnízda
			Ch->Drained();
		}
		return true;
	}
	case EJump::Crouch:
	{
		// přikrčí se (tělo klesne, nohy stojí, kolena se ohnou) a natočí se na hráče
		if (!Ch) { JState = EJump::Ground; return false; }
		const float K = FMath::Min(JT / 0.45f, 1.f);
		LunarVisual::HitFlash(this, FMath::Frac(JT * 14.f) < 0.5f); FlashLeft = 0.08f;   // telegraf: přikrčí se a blikají mu oči (0,45 s na úhyb)
		const FVector G = Ground(Pos), Aim = Ch->GetActorLocation() - G;
		const FVector Fw = (Aim - Up * FVector::DotProduct(Aim, Up)).GetSafeNormal();
		SetActorLocationAndRotation(G - Up * (Legs.Num() ? Legs[0].HipLocal.Z * 0.45f * BaseScale * K : 0.f), FRotationMatrix::MakeFromXZ(Fw, Up).ToQuat());
		const FTransform T = RootComponent->GetComponentTransform();
		for (FLeg& L : Legs) { SolveLeg(L, T); }
		if (JT >= 0.45f)
		{
			// skok na hledí s částečným předstihem: kdo uhne do strany, toho mine
			const FVector Head = Cam ? Cam->GetComponentLocation() : Ch->GetActorLocation();
			const float D = static_cast<float>(FVector::Dist(G, Head));
			const float Dur = FMath::Clamp(D / 1000.f, 0.35f, 0.75f);
			SetActorLocation(G);
			Leap(Head + Ch->GetVelocity() * Dur * 0.5f, Dur, false);
		}
		return true;
	}
	case EJump::Air:
	{
		const float K = FMath::Min(JT / JDur, 1.f);
		const FVector U0 = (FMath::Lerp(JFrom, JTo, 0.5f) - Planet->Center()).GetSafeNormal();
		const float Arc = 60.f + 0.18f * static_cast<float>(FVector::Dist(JFrom, JTo));
		auto At = [&](float X) { return FMath::Lerp(JFrom, JTo, X) + U0 * (Arc * 4.f * X * (1.f - X)); };
		const FVector P = At(K), V = (At(FMath::Min(K + 0.05f, 1.f)) - At(FMath::Max(K - 0.05f, 0.f))).GetSafeNormal();
		const FVector Fw = bThrown ? (V - U0 * FVector::DotProduct(V, U0)).GetSafeNormal() : V;
		const FVector Ru = (U0 - Fw * FVector::DotProduct(U0, Fw)).GetSafeNormal();
		// odhozený se ve vzduchu převrací, skákající letí hlavou napřed s nataženýma předníma nohama
		const FQuat Q = bThrown ? FQuat(Fw, K * 2.f * PI) * FRotationMatrix::MakeFromXZ(Fw, Ru).ToQuat() : FRotationMatrix::MakeFromXZ(Fw, Ru).ToQuat();
		SetActorLocationAndRotation(P, Q);
		PoseLegs(RootComponent->GetComponentTransform(), bThrown ? 0.55f : 1.05f, bThrown ? 0.6f : 0.65f, bThrown ? 2.f : 0.3f);
		if (!bThrown && Cam && FVector::Dist(P, Cam->GetComponentLocation()) < 110.f) // trefil hledí
		{
			const int32 S = Ch->AttachJumper(this);
			if (S >= 0)
			{
				Slot = S; JState = EJump::Attached; JT = 0.f; DrainT = 0.6f; bChasePlayer = false;
				if (UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(RootComponent)) { Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
				AttachToComponent(Cam, FAttachmentTransformRules::KeepWorldTransform);
				LunarAudio::Play2D(this, TEXT("SFX_Bite"), 0.9f);
				return true;
			}
		}
		if (K >= 1.f)
		{
			if (!bThrown) { const FVector Sd = FVector::CrossProduct(U0, V).GetSafeNormal() * (FMath::RandBool() ? 220.f : -220.f); Leap(Ground(P + Sd), 0.3f, true); StunFor = 0.15f; return true; } // minul: spadne vedle hráče
			SetActorLocationAndRotation(Ground(JTo), FRotationMatrix::MakeFromXZ(Fw, (JTo - Planet->Center()).GetSafeNormal()).ToQuat());
			JState = bDead ? EJump::Dead : EJump::Stunned; JT = 0.f; JumpCool = FMath::Max(JumpCool, 1.f + FMath::FRand());
		}
		return true;
	}
	case EJump::Stunned:
	{
		// leží, nohy stažené a škubou sebou; pak se postaví a pokračuje
		PoseLegs(RootComponent->GetComponentTransform(), StunFor > 1.f ? 0.45f : 0.9f, StunFor > 1.f ? 0.7f : 0.f, StunFor > 1.f ? 2.5f : 0.f);
		if (JT >= StunFor) { JState = EJump::Ground; PoseLegs(RootComponent->GetComponentTransform(), 1.f, 0.f, 0.f); }
		return true;
	}
	case EJump::Dead: // nohy stažené k tělu, už se nehýbe; poslední dvě vteřiny se propadá do prachu
	{
		PoseLegs(RootComponent->GetComponentTransform(), 0.35f, 0.95f, JT < 0.6f ? 1.5f * (0.6f - JT) : 0.f);
		if (JT > 2.f) { SetActorLocation(GetActorLocation() - Up * Dt * 6.f); }
		return true;
	}
	default: break;
	}
	// na zemi: hráče blízko pronásleduje rovnou (bez A*), jinak se chová jako obyčejný pavouk (stráž / noční cíle)
	bChasePlayer = false;
	if (Ch && !bRetreat && Ch->JumperFree())
	{
		const FVector Me = Ch->GetActorLocation();
		const double D = FVector::Dist(Pos, Me);
		const double Range = bGuardMode && GuardNest.IsValid() ? GuardNest->AggroRadius() + 1500.0 : 4500.0;
		if (D < Range)
		{
			bChasePlayer = true; TKind = ETarget::None; TPos = Ground(Me); Path.Reset();
			if (D < 750.0 && JumpCool <= 0.f) { JState = EJump::Crouch; JT = 0.f; return true; }
		}
	}
	BurstT -= Dt;
	if (BurstT <= 0.f) // cupitání: krátké dávky, mezi nimi zastaví a cukne sebou
	{
		bBurst = !bBurst;
		BurstT = bBurst ? FMath::FRandRange(0.25f, 0.7f) : FMath::FRandRange(0.08f, 0.3f);
		Twitch = bBurst ? 0.f : FMath::FRandRange(-40.f, 40.f);
	}
	return false;
}

// lunar.spiderlook: obyčejný pavouk, královna a skákač stojí před hráčem na plošině (den a noc), snímky spl_*.png, pak konec
static FAutoConsoleCommandWithWorld GSpiderLook(TEXT("lunar.spiderlook"), TEXT("Spider model shots"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		static TWeakObjectPtr<AEnemyUnit> Cur;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!Pl || !DN || !Me) { return; }
			static const ESpiderKind Kinds[3] = { ESpiderKind::Spider, ESpiderKind::Queen, ESpiderKind::Jumper };
			static const float Dist[3] = { 650.f, 1900.f, 160.f };
			static const TCHAR* Nm[3] = { TEXT("pavouk"), TEXT("kralovna"), TEXT("skakac") };
			if (N == 2) { Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, 3600, 120), FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics); Me->GetCharacterMovement()->StopMovementImmediately(); }
			const int32 Phase = (N - 3) / 4, Step = (N - 3) % 4;   // 0-2 den, 3-5 noc
			if (N < 3) { return; }
			if (Phase >= 6) { GEngine->Exec(W, TEXT("quit")); W->GetTimerManager().ClearTimer(H1); return; }
			const int32 K = Phase % 3;
			if (Step == 0)
			{
				if (Phase == 3) { GEngine->Exec(W, TEXT("lunar.night")); Me->bFlash = true; }
				if (Cur.IsValid()) { Cur->Destroy(); }
				Me->SetActorLocationAndRotation(Pl->PoleTop() + FVector(0, 3600, 120), FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics);
				Me->PlanetLookDown(K == 2 ? 22.f : K == 1 ? -6.f : 6.f);
				const FVector At = Pl->PoleTop() + FVector(0, 3600 + Dist[K], 0);
				if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(At, FRotator(0, -90, 0)))
				{
					E->Init(DN, Pl->PoleTop(), 60.f, 0.f, 5.0); E->InitSpider(Pl, Kinds[K]); E->SetActorRotation(FRotator(0, -60, 0)); Cur = E;
				}
			}
			if (Step == 3) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/spl_%s_%s.png"), Phase < 3 ? TEXT("den") : TEXT("noc"), Nm[K]), true, false); }
		}), 1.f, true);
	}));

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
				if (bShot && K == 0) { At = P->GetActorLocation() + P->GetActorForwardVector() * 600.f; } // stojí (rychlost 0) před hráčem v hale
				else { const float A = FMath::DegreesToRadians(40.f + 120.f * K), Th = 2500.f / static_cast<float>(Pl->Radius); At = Pl->Center() + FVector(FMath::Sin(Th) * FMath::Cos(A), FMath::Sin(Th) * FMath::Sin(A), FMath::Cos(Th)) * Pl->Radius; }
				if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(At, FRotator::ZeroRotator))
				{
					E->Init(DN, Pl->PoleTop(), 60.f, (bShot && K == 0) ? 0.f : 250.f, 5.0);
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
				if (++N > 14) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 1.f, true);
		}), 6.f, false);
	}));

// lunar.broodtest [shot]: královna a skákač stojí na pláni (snímky zblízka), pak tři skákači honí hráče, skočí mu na hledí,
// vysávají prach a kredity; jeden se strhne (F) a zastřelí, log kreditů a pytlů prachu.
static FAutoConsoleCommandWithWorldAndArgs GBroodTest(TEXT("lunar.broodtest"), TEXT("Headless test of the spider queen and jumpers"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2, Hs;
		static int32 N = 0, Shot = 0, MaxOn = 0;
		static bool bShot = false;
		static TWeakObjectPtr<ACameraActor> Cam;
		static TWeakObjectPtr<AEnemyUnit> Q, J;
		bShot = Args.Contains(TEXT("shot")); N = 0; Shot = 0; MaxOn = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !DN || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest missing planet/director/player")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Dir = [Pl](double Meters, double Az) { const double Th = Meters * 100.0 / Pl->Radius; return FVector(FMath::Sin(Th) * FMath::Cos(Az), FMath::Sin(Th) * FMath::Sin(Az), FMath::Cos(Th)); };
			const FVector QP = Pl->SurfacePoint(Dir(40.0, 2.2)), JP = QP + FVector::CrossProduct((QP - Pl->Center()).GetSafeNormal(), FVector::ForwardVector).GetSafeNormal() * 900.0;
			if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(QP, FRotator::ZeroRotator)) { E->Init(DN, Pl->PoleTop(), 2600.f, 0.f, 0.0); E->InitSpider(Pl, ESpiderKind::Queen); Q = E; }
			if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Pl->SurfacePoint((JP - Pl->Center()).GetSafeNormal()), FRotator::ZeroRotator)) { E->Init(DN, Pl->PoleTop(), 20.f, 0.f, 0.0); E->InitSpider(Pl, ESpiderKind::Jumper); J = E; }
			Cam = W->SpawnActor<ACameraActor>(QP, FRotator::ZeroRotator);
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Pl, DN, Me, Eco, Dir]()
			{
				++N;
				auto Look = [&](const FVector& Target, const FVector& Eye)
				{
					if (!Cam.IsValid()) { return; }
					Cam->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Target - Eye, (Eye - Pl->Center()).GetSafeNormal()).Rotator());
					W->GetFirstPlayerController()->SetViewTargetWithBlend(Cam.Get(), 0.f);
				};
				auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/brood_%02d_%s.png"), ++Shot, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, false, false); }), 1.1f, false); } };
				if (N <= 5 && Q.IsValid() && J.IsValid()) // snímky modelů (královna stojí, skákač stojí)
				{
					const FVector QP = Q->GetActorLocation(), Up = (QP - Pl->Center()).GetSafeNormal(), F = Q->GetActorForwardVector(), R = Q->GetActorRightVector();
					const FVector JP = J->GetActorLocation(), JU = (JP - Pl->Center()).GetSafeNormal(), JF = J->GetActorForwardVector(), JR = J->GetActorRightVector();
					Me->SetActorLocation(Pl->SurfacePoint(Dir(90.0, -0.8)) + Dir(90.0, -0.8) * 150.0); // hráč stranou
					if (N == 1) { Look(QP + Up * 200.0, QP + F * 1500.0 + R * 900.0 + Up * 450.0); Snap(TEXT("queen_front")); }
					if (N == 2) { Look(QP + Up * 250.0 - F * 150.0, QP + R * 1800.0 + Up * 500.0 - F * 150.0); Snap(TEXT("queen_side")); }
					if (N == 3) { Look(QP + Up * 200.0 + F * 180.0, QP + F * 650.0 + R * 160.0 + Up * 230.0); Snap(TEXT("queen_face")); }
					if (N == 4) { Look(JP + JU * 12.0, JP + JF * 110.0 + JR * 55.0 + JU * 45.0); Snap(TEXT("jumper_front")); }
					if (N == 5) { Look(JP + JU * 12.0, JP - JF * 60.0 + JR * 110.0 + JU * 80.0); Snap(TEXT("jumper_back")); }
					UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest view %d queenHP=%.0f"), N, Q->Health);
				}
				if (N == 6) // hon: hráč na pláni s plnou nádrží, tři skákači 12 m kolem
				{
					W->GetFirstPlayerController()->SetViewTargetWithBlend(Me, 0.f);
					const FVector D = Dir(32.0, 0.9), Up = D.GetSafeNormal(); // hnízda jsou až od ~90 m
					const FVector Fw = FVector::CrossProduct(Up, FVector::RightVector).GetSafeNormal();
					Me->SetActorLocationAndRotation(Pl->SurfacePoint(D) + Up * 120.0, FRotationMatrix::MakeFromZX(Up, Fw).ToQuat());
					Eco->AddDust(Eco->GetInventoryCapacity());
					for (int32 K = 0; K < 3; ++K)
					{
						const FVector P = Pl->SurfacePoint(Up * Pl->Radius + Fw.RotateAngleAxis(-50.f + 50.f * K, Up) * 1200.0);
						if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator)) { E->Init(DN, Pl->PoleTop(), 20.f, 480.f, 2.0); E->InitSpider(Pl, ESpiderKind::Jumper); }
					}
					UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest chase start inventory=%.2f/%.2f credits=%.0f"), Eco->GetInventory(), Eco->GetInventoryCapacity(), Eco->GetCredits());
				}
				if (N >= 7)
				{
					int32 On = Me->JumperCount(), Js = 0; FString St;
					for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (E->GetKind() == ESpiderKind::Jumper && E != J.Get()) { ++Js; St += FString::Printf(TEXT(" [%s %.1fm]"), E->IsAttached() ? TEXT("ON") : TEXT("ground"), FVector::Dist(E->GetActorLocation(), Me->GetActorLocation()) / 100.0); } }
					UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest t=%d attached=%d jumpers=%d%s inventory=%.2f credits=%.0f"), N, On, Js, *St, Eco->GetInventory(), Eco->GetCredits());
					if (On > MaxOn) { MaxOn = On; Snap(*FString::Printf(TEXT("face_%d"), On)); }
					if (N == 9) { const double Kr = Eco->GetCredits(); const bool bT = Me->TearJumper(); UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest tear=%d attachedNow=%d credits=%.0f"), bT, Me->JumperCount(), Kr); Snap(TEXT("tear")); }
					if (N == 11)
					{
						for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W))
						{
							if (E->GetKind() != ESpiderKind::Jumper || E->IsAttached() || E == J.Get()) { continue; }
							const double Before = Eco->GetCredits(); int32 Hits = 0;
							while (IsValid(E) && !E->IsActorBeingDestroyed() && !E->TakeHit(20.f)) { ++Hits; }
							int32 Bags = 0; for (ALunarPickup* P : TActorRange<ALunarPickup>(W)) { ++Bags; }
							UE_LOG(LogTemp, Display, TEXT("Lunar: broodtest shot torn jumper after %d hits, credits %.0f -> %.0f, pickups=%d"), Hits + 1, Before, Eco->GetCredits(), Bags);
							break;
						}
					}
					if (N > 20) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
				}
			}), 1.5f, true);
		}), 7.f, false);
	}));

// lunar.queentest [shot]: hráč u Královnina trůnu, královna se probudí; zásahy ji provedou fázemi (vzepnutí, snůška, zuřivost) až k smrti.
static FAutoConsoleCommandWithWorldAndArgs GQueenTest(TEXT("lunar.queentest"), TEXT("Headless test of the spider queen boss fight"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H, Hs;
		static int32 N = 0;
		static bool bShot = false;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			ALunarNest* Throne = nullptr;
			for (ALunarNest* Ne : TActorRange<ALunarNest>(W)) { if (Ne->Tier >= 4 && !Ne->bCleared) { Throne = Ne; } }
			if (!Pl || !Me || !Eco || !Throne) { UE_LOG(LogTemp, Display, TEXT("Lunar: queentest missing (throne=%d)"), Throne != nullptr); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			AEnemyUnit* Q = nullptr;
			int32 Jumpers = 0;
			for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (E->IsQueen()) { Q = E; } else if (E->GetKind() == ESpiderKind::Jumper && !E->IsDead()) { ++Jumpers; } }
			auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/queen_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.4f, false); } };
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: queentest t=%d %s queen=%s engaged=%d jumpers=%d slain=%d credits=%.0f"), N, What, Q ? *Q->BossState() : TEXT("none"), Q ? Q->IsBossEngaged() : 0, Jumpers, Eco->bQueenSlain, Eco->GetCredits()); };
			auto Face = [&]() // hráč stojí 14 m od královny a kouká na ni
			{
				if (!Q) { return; }
				const FVector Up = (Q->GetActorLocation() - Pl->Center()).GetSafeNormal();
				FVector Away = Me->GetActorLocation() - Q->GetActorLocation(); Away -= Up * FVector::DotProduct(Away, Up); Away = Away.GetSafeNormal();
				if (Away.IsNearlyZero()) { Away = FVector::CrossProduct(Up, FVector::ForwardVector).GetSafeNormal(); }
				const FVector P = Pl->SurfacePoint((Q->GetActorLocation() + Away * 1400.0 - Pl->Center()).GetSafeNormal());
				const FVector U2 = (P - Pl->Center()).GetSafeNormal();
				Me->SetActorLocationAndRotation(P + U2 * 120.0, FRotationMatrix::MakeFromXZ(-Away, U2).ToQuat());
				Me->PlanetLookDown(-6.f);
			};
			auto HitTo = [&](float Fr) { const float Max = Q->Health / FMath::Max(Q->BossHealthFrac(), 0.01f); Q->TakeHit(FMath::Max(1.f, Q->Health - Fr * Max)); };
			if (N == 1)
			{
				Eco->bQueenSlain = false;
				const FVector P = Pl->SurfacePoint((Throne->Center() - Pl->Center()).GetSafeNormal());
				Me->SetActorLocation(P + (P - Pl->Center()).GetSafeNormal() * 150.0);
				Log(TEXT("at throne"));
			}
			if (N == 4) { Face(); }
			if (N == 6) { Face(); Log(TEXT("woke up")); Snap(TEXT("engaged")); }
			if (N == 7 && Q) { HitTo(0.8f); }
			if (N == 8) { Log(TEXT("hit to 80% (expect rear)")); Face(); Snap(TEXT("rear")); }
			if (N == 10 && Q) { HitTo(0.6f); }
			if (N == 13) { Log(TEXT("hit to 60% (expect phase 2 + brood)")); Face(); Snap(TEXT("phase2")); }
			if (N == 15 && Q) { HitTo(0.3f); }
			if (N == 18) { Log(TEXT("hit to 30% (expect phase 3)")); Face(); Snap(TEXT("phase3")); }
			if (N == 22) { Log(TEXT("phase 3 behaviour")); }
			if (N == 23 && Q) { Q->TakeHit(1e6f); }
			if (N == 25) { Log(TEXT("killed")); }
			if (N == 32) { Log(TEXT("after bell")); }
			if (N == 33 && FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true);
	}));

// lunar.hunttest: noc. Pavouk 14 m od hráče ve tmě (nevidí), baterka (vidí, loví), hráč v hale se zavřenými dveřmi (škrábe, ztratí stopu).
static FAutoConsoleCommandWithWorld GHuntTest(TEXT("lunar.hunttest"), TEXT("Headless test of night hunting and the base door"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static TWeakObjectPtr<AEnemyUnit> Sp; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ALunarStation* House = nullptr; for (ALunarStation* St : TActorRange<ALunarStation>(W)) { if (St->Kind == 3) { House = St; } }
			if (!Pl || !Me || !House) { UE_LOG(LogTemp, Display, TEXT("Lunar: hunttest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			const FVector Out = Pl->SurfacePoint((Pl->PoleTop() + FVector(2500.0, 6500.0, 0.0) - Pl->Center()).GetSafeNormal()) + FVector(0, 0, 110);
			auto Log = [&](const TCHAR* What) { AEnemyUnit* S = Sp.Get(); UE_LOG(LogTemp, Display, TEXT("Lunar: hunttest t=%d %s hunt=%d dist=%.0f door=%d hp=%.0f"), N, What, S ? S->IsHunting() : -1, S ? FVector::Dist(S->GetActorLocation(), Me->GetActorLocation()) : -1.f, ALunarStation::BaseDoorOpen(W), Me->HP); };
			if (N == 1) { House->bDoorShut = false; Me->SetActorLocation(Out); Me->bFlash = false; if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Out + FVector(1400, 0, 0), FRotator::ZeroRotator)) { E->Init(DN, Pl->PoleTop(), 60.f, 250.f, 5.0); E->InitSpider(Pl); Sp = E; } Log(TEXT("dark, 14 m")); }
			if (N == 4) { Log(TEXT("still dark (expect hunt=0)")); Me->bFlash = true; }
			if (N == 6) { Log(TEXT("flashlight (expect hunt=1)")); }
			if (N == 8) { Me->bFlash = false; Me->SetActorLocation(Pl->PoleTop() + FVector(0, 0, 120)); House->bDoorShut = true; Log(TEXT("inside, door shut")); }
			if (N == 12) { Log(TEXT("scratching")); }
			if (N == 22) { Log(TEXT("gave up (expect hunt=0)")); }
			if (N == 23) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true, 4.f);
	}));

// lunar.combattest [shot]: souboj zblízka ve třech kolech, každé jiný moveset:
//   1) pláň: 4 noční snovači (dlouhý výpad) + světluška (svolává), 2) u zámotku: 3 stráže (tři kousnutí), 3) u doupěte: 2 drtiči (dupnutí).
// Ověří: nejvýš 3 útočníci, telegrafy, výpad hráče, švihy; snímky combat_*.png.
static FAutoConsoleCommandWithWorldAndArgs GCombatTest(TEXT("lunar.combattest"), TEXT("Melee combat test: tokens, movesets, telegraphs, lunge, swings"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, Hs;
		static int32 N = 0, MaxAtt = 0, Shots = 0;
		static bool bShot = false;
		static FVector LungeFrom = FVector::ZeroVector;
		static TSet<FString> Seen;
		bShot = Args.Contains(TEXT("shot")); N = 0; MaxAtt = 0; Shots = 0; Seen.Reset();
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !DN || !Me || !Eco) { if (N > 20) { GEngine->Exec(W, TEXT("quit")); } return; }
			auto Snap = [&](const FString& Name) { if (bShot && Shots < 10) { ++Shots; const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/combat_%02d_%s.png"), N, *Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.05f, false); } };
			auto Clear = [&]() { for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (FVector::Dist(E->GetActorLocation(), Me->GetActorLocation()) < 4000.0) { E->Destroy(); } } };
			auto Place = [&](const FVector& At) { const FVector U = (At - Pl->Center()).GetSafeNormal(); Me->SetActorLocation(Pl->SurfacePoint(U) + U * 150.0, false, nullptr, ETeleportType::TeleportPhysics); Me->HP = 100.f; Me->Stamina = 100.f; Eco->AddDust(20.0); };
			auto Spawn = [&](ESpiderKind K, ALunarNest* Nest, float Ang, float Dist)
			{
				const FVector P0 = Me->GetActorLocation(), U = (P0 - Pl->Center()).GetSafeNormal();
				const FVector T = FVector::CrossProduct(U, FVector::ForwardVector).GetSafeNormal().RotateAngleAxis(Ang, U);
				AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Pl->SurfacePoint((P0 + T * Dist - Pl->Center()).GetSafeNormal()), FRotator::ZeroRotator);
				if (!E) { return; }
				E->Init(DN, Pl->PoleTop(), 400.f, 230.f, 3.0); E->InitSpider(Pl, K);
				if (Nest) { E->InitGuard(Nest, false); }
				if (K == ESpiderKind::Spider) { E->TakeHit(0.01f); }   // vyruší ho: loví (stráž: vytažení)
			};
			auto NestAt = [&](int32 MinTier, int32 MaxTier) -> ALunarNest*
			{
				ALunarNest* Best = nullptr; double BD = 1e12;
				for (ALunarNest* Ns : TActorRange<ALunarNest>(W)) { const double D = FVector::Dist(Ns->Center(), Pl->PoleTop()); if (Ns->Tier >= MinTier && Ns->Tier <= MaxTier && !Ns->bCleared && D < BD) { BD = D; Best = Ns; } }
				return Best;
			};
			static TWeakObjectPtr<ALunarNest> NestA, NestB;
			if (N == 2) // kolo 1: pláň, lovci + světluška
			{
				Eco->bPlanetTools = true; Me->TestHand(1);
				auto Dir = [Pl](double Meters, double Az) { const double Th = Meters * 100.0 / Pl->Radius; return FVector(FMath::Sin(Th) * FMath::Cos(Az), FMath::Sin(Th) * FMath::Sin(Az), FMath::Cos(Th)); };
				Place(Pl->SurfacePoint(Dir(65.0, 1.0)));
				for (int32 K = 0; K < 4; ++K) { Spawn(ESpiderKind::Spider, nullptr, K * 90.f + 10.f, 700.f); }
				Spawn(ESpiderKind::Lantern, nullptr, 135.f, 1100.f);
			}
			if (N == 7) { LungeFrom = Me->GetActorLocation(); Me->TestLunge(1); }
			if (N == 8) { UE_LOG(LogTemp, Display, TEXT("Lunar: combattest lunge moved=%.0f cm"), FVector::Dist(LungeFrom, Me->GetActorLocation())); Me->TestSwing(true); }
			if (N == 9) { Me->TestMelee(0.18f); Snap(TEXT("wind")); }
			if (N == 10) { Me->TestMelee(-1.f); Clear(); NestA = NestAt(1, 1); if (NestA.IsValid()) { Place(NestA->Center() + (NestA->Center() - Pl->Center()).GetSafeNormal() * 10.0 + FVector::CrossProduct((NestA->Center() - Pl->Center()).GetSafeNormal(), FVector::RightVector).GetSafeNormal() * 1200.0); for (int32 K = 0; K < 3; ++K) { Spawn(ESpiderKind::Spider, NestA.Get(), K * 120.f, 650.f); } } }
			if (N == 18) { Clear(); NestB = NestAt(2, 3); if (NestB.IsValid()) { Place(NestB->Center() + FVector::CrossProduct((NestB->Center() - Pl->Center()).GetSafeNormal(), FVector::RightVector).GetSafeNormal() * 1400.0); for (int32 K = 0; K < 2; ++K) { Spawn(ESpiderKind::Spider, NestB.Get(), K * 180.f, 650.f); } } }
			if (N >= 3 && N != 10 && N != 18 && N <= 26)
			{
				TArray<AEnemyUnit*> Att; AEnemyUnit::Attackers(W, Att);
				MaxAtt = FMath::Max(MaxAtt, Att.Num());
				FString St; int32 Agg = 0;
				for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (E->IsAggro() && FVector::Dist(E->GetActorLocation(), Me->GetActorLocation()) < 4000.0) { ++Agg; St += E->CombatName().Left(6) + TEXT(":") + E->MeleeState() + TEXT(" "); Seen.Add(E->CombatName() + TEXT("/") + E->MeleeState().Left(6)); } }
				UE_LOG(LogTemp, Display, TEXT("Lunar: combattest t=%d attackers=%d aggro=%d hp=%.0f dust=%.1f swing=%s [%s]"), N, Att.Num(), Agg, Me->HP, Eco->GetInventory(), *Me->SwingState(), *St);
				if (Att.Num() > 0)
				{
					AEnemyUnit* Tgt = Att[0];
					for (AEnemyUnit* E : Att) { if (E->IsWindingUp()) { Tgt = E; } }
					const FVector Up = (Me->GetActorLocation() - Pl->Center()).GetSafeNormal();
					FVector L = Tgt->GetActorLocation() - Me->GetActorLocation(); L -= Up * FVector::DotProduct(L, Up);
					if (L.Normalize()) { Me->SetActorRotation(FRotationMatrix::MakeFromXZ(L, Up).Rotator()); Me->PlanetLookDown(8.f); }
					static FString Shot1;
					if (Tgt->IsWindingUp() && !Shot1.Contains(Tgt->CombatName())) { Shot1 += Tgt->CombatName(); Snap(FString(TEXT("tele_")) + (Tgt->CombatName().Contains(TEXT("DRTI")) ? TEXT("slam") : Tgt->CombatName().Contains(TEXT("STRÁŽ")) ? TEXT("triple") : TEXT("lunge"))); }
					if (N == 3) { Shot1.Reset(); }
				}
			}
			if (N == 27)
			{
				FString All; for (const FString& X : Seen) { All += X + TEXT(" "); }
				UE_LOG(LogTemp, Display, TEXT("Lunar: combattest done maxAttackers=%d limitOk=%d nests=%d/%d seen=[%s]"), MaxAtt, MaxAtt <= AEnemyUnit::MaxAttackers ? 1 : 0, NestA.IsValid() ? 1 : 0, NestB.IsValid() ? 1 : 0, *All);
				GEngine->Exec(W, TEXT("quit"));
			}
		}), 1.f, true);
	}));

// lunar.astrolook: nový model astronauta (tělo hráče) zepředu, z boku a zezadu, ve dne na pláni (snímky astro_*.png).
static FAutoConsoleCommandWithWorld GAstroLook(TEXT("lunar.astrolook"), TEXT("Screenshots of the player astronaut model"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static TWeakObjectPtr<ACameraActor> Cam; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			if (!Pl || !Me) { return; }
			if (N == 2)
			{
				const double Th = 5500.0 / Pl->Radius;
				const FVector U(FMath::Sin(Th), 0.0, FMath::Cos(Th));
				Me->SetActorLocation(Pl->SurfacePoint(U) + U * 100.0, false, nullptr, ETeleportType::TeleportPhysics);
				Me->SetCine(true, true);
				Cam = W->SpawnActor<ACameraActor>(Me->GetActorLocation(), FRotator::ZeroRotator);
			}
			const int32 K = (N - 3) / 2;
			if (N >= 3 && N <= 8 && Cam.IsValid() && (N - 3) % 2 == 0)
			{
				const FVector P = Me->GetActorLocation(), Up = (P - Pl->Center()).GetSafeNormal(), F = Me->GetActorForwardVector(), R = Me->GetActorRightVector();
				const FVector Dir = K == 0 ? F : K == 1 ? (R * 0.8f + F * 0.6f).GetSafeNormal() : (-F * 0.8f + R * 0.6f).GetSafeNormal();
				const FVector Eye = P + Dir * 330.0 + Up * 40.0, Tgt = P + Up * 10.0;
				Cam->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Tgt - Eye, Up).Rotator());
				W->GetFirstPlayerController()->SetViewTargetWithBlend(Cam.Get(), 0.f);
				static const TCHAR* Nm[3] = { TEXT("front"), TEXT("side"), TEXT("back") };
				const FString F2 = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/astro_%s.png"), Nm[K]);
				FTimerHandle Hs; W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F2]() { FScreenshotRequest::RequestScreenshot(F2, false, false); }), 0.6f, false);
			}
			if (N == 10) { GEngine->Exec(W, TEXT("quit")); }
		}), 1.f, true);
	}));

// lunar.scraptest: dva pavouci 4 m od sebe, 15 m od hráče (nevidí ho). Šrot dopadne vedle prvního: musí jít jen on.
static FAutoConsoleCommandWithWorld GScrapTest(TEXT("lunar.scraptest"), TEXT("Magnet scrap pull test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; static TWeakObjectPtr<AEnemyUnit> A, B; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			if (!Pl || !DN || !Me) { return; }
			const double Th = 6500.0 / Pl->Radius; const FVector U(FMath::Sin(Th), 0.0, FMath::Cos(Th));
			const FVector P0 = Pl->SurfacePoint(U), T = FVector::CrossProduct(U, FVector::ForwardVector).GetSafeNormal(), T2 = FVector::CrossProduct(U, T);
			if (N == 2)
			{
				Me->SetActorLocation(P0 + U * 150.0, false, nullptr, ETeleportType::TeleportPhysics);
				for (int32 K = 0; K < 2; ++K)
				{
					if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Pl->SurfacePoint((P0 + T * 1500.0 + T2 * (K * 400.0) - Pl->Center()).GetSafeNormal()), FRotator::ZeroRotator))
					{ E->Init(DN, Pl->PoleTop(), 100.f, 0.f, 1.0); E->InitSpider(Pl, ESpiderKind::Spider); (K ? B : A) = E; }
				}
			}
			if (N == 4 && A.IsValid()) { Me->TestThrowScrap(A->GetActorLocation() - T2 * 150.0); }
			if (N == 6 && A.IsValid() && B.IsValid()) { UE_LOG(LogTemp, Display, TEXT("Lunar: scraptest A=%d B=%d (expect 1 0)"), A->IsAggro() ? 1 : 0, B->IsAggro() ? 1 : 0); GEngine->Exec(W, TEXT("quit")); }
		}), 1.f, true);
	}));
