#include "Lunar/LunarTower.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarTools.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"

namespace
{
	UStaticMesh* ArtMesh(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), N, N)); }
	UStaticMesh* Shape(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N)); }
	const TCHAR* const BaseMeshName[LunarTowers::Kinds] = { TEXT("SM_TowerAgile_Base"), TEXT("SM_TowerHeavy_Base"), TEXT("SM_Searchlight_Base"), TEXT("SM_AmmoDepot") };
	const TCHAR* const HeadMeshName[LunarTowers::Kinds] = { TEXT("SM_TowerAgile_Head"), TEXT("SM_TowerHeavy_Head"), TEXT("SM_Searchlight_Head"), nullptr };
	const float PivotZ[LunarTowers::Kinds] = { 110.f, 105.f, 235.f, 0.f };
	const FVector MuzzleLocal[LunarTowers::Kinds] = { FVector(108, 0, 20), FVector(190, 0, 34), FVector(46, 0, 38), FVector(0, 0, 200) };
	constexpr float LightHalfAngle = 12.f;
	TWeakObjectPtr<ALunarTower> GGhost;
	float GBuildYaw = 0.f;
	int32 GGhostOk = -1;

	ADayNightDirector* Director(UWorld* W) { return TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr; }
}

ALunarTower::ALunarTower()
{
	PrimaryActorTick.bCanEverTick = true;
	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	RootComponent = BaseMesh;
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(BaseMesh);
	for (UStaticMeshComponent* C : { BaseMesh, Head })
	{
		C->SetCollisionObjectType(ECC_WorldStatic); // roboti i hráč věž obcházejí, výstřely (Visibility) ji trefí
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->SetCastShadow(false);
	}
	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Head);
	Lens = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lens"));
	Lens->SetupAttachment(Head);
	Spot = CreateDefaultSubobject<USpotLightComponent>(TEXT("Spot"));
	Spot->SetupAttachment(Head);
	for (UStaticMeshComponent* C : { Beam, Lens }) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetVisibility(false); }
	Spot->SetVisibility(false);
	Spot->SetCastShadows(false);                // stíny zapíná TickLight jen blízko hráče v základně (jinak svítí skrz stěny); všude = -40 FPS
	Spot->ShadowResolutionScale = 0.5f;
}

USceneComponent* ALunarTower::GetHead() const { return Head; }

ALunarTower* ALunarTower::Spawn(UWorld* W, ETowerKind InKind, ALunarPlanet* Pl, const FVector& At, float InYaw)
{
	if (!W || !Pl) { return nullptr; }
	UClass* Cls = LoadClass<ALunarTower>(nullptr, TEXT("/Game/Blueprints/BP_Tower.BP_Tower_C"));
	if (!Cls) { Cls = ALunarTower::StaticClass(); }
	const FVector Up = (At - Pl->Center()).GetSafeNormal(), Ground = Pl->SurfacePoint(Up);
	FVector Fwd = FVector::ForwardVector - Up * FVector::DotProduct(FVector::ForwardVector, Up);
	if (Fwd.SizeSquared() < 1e-4) { Fwd = FVector::RightVector; }
	Fwd = Fwd.GetSafeNormal().RotateAngleAxis(InYaw, Up);
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALunarTower* T = W->SpawnActor<ALunarTower>(Cls, Ground, FRotationMatrix::MakeFromXZ(Fwd, Up).Rotator(), P);
	if (T) { T->Yaw = InYaw; T->Setup(InKind, Pl); }
	return T;
}

void ALunarTower::Setup(ETowerKind InKind, ALunarPlanet* Pl)
{
	Kind = InKind; Planet = Pl;
	const int32 K = static_cast<int32>(Kind);
	BaseMesh->SetStaticMesh(ArtMesh(BaseMeshName[K]));
	Head->SetStaticMesh(HeadMeshName[K] ? ArtMesh(HeadMeshName[K]) : nullptr);
	Head->SetRelativeLocation(FVector(0, 0, PivotZ[K]));
	Health = GetMaxHealth();
	if (Kind == ETowerKind::Agile) { Ammo = 3.0; }   // nová věž má pár dávek, ať hned něco umí
	if (Kind == ETowerKind::Heavy) { Bricks = 2.0; }
	if (Kind == ETowerKind::Light)
	{
		const float Len = GetRange(), R = Len * FMath::Tan(FMath::DegreesToRadians(LightHalfAngle));
		Beam->SetStaticMesh(Shape(TEXT("Cone")));
		Beam->SetRelativeLocationAndRotation(MuzzleLocal[K] + FVector(Len * 0.5f, 0, 0), FRotator(90.f, 0.f, 0.f)); // špička kuželu (+Z) míří zpět na sklo
		Beam->SetRelativeScale3D(FVector(R / 50.f, R / 50.f, Len / 100.f));
		if (UMaterialInterface* BM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LightBeam.M_LightBeam")))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BM, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.9f, 0.65f));
			M->SetScalarParameterValue(TEXT("Opacity"), 0.045f);
			Beam->SetMaterial(0, M);
		}
		Lens->SetStaticMesh(Shape(TEXT("Cylinder")));
		Lens->SetRelativeLocationAndRotation(MuzzleLocal[K] - FVector(2, 0, 0), FRotator(90.f, 0.f, 0.f));
		Lens->SetRelativeScale3D(FVector(0.82f, 0.82f, 0.02f));
		LunarVisual::Tint(Lens, FLinearColor(1.f, 0.95f, 0.8f), 0.3f);
		Lens->SetVisibility(true);
		Spot->SetRelativeLocation(MuzzleLocal[K]);
		Spot->SetIntensityUnits(ELightUnits::Candelas);
		Spot->SetIntensity(9000.f);
		Spot->SetAttenuationRadius(Len * 1.2f);
		Spot->SetInnerConeAngle(LightHalfAngle * 0.6f);
		Spot->SetOuterConeAngle(LightHalfAngle + 2.f);
		Spot->SetLightColor(FLinearColor(1.f, 0.92f, 0.75f));
	}
}

float ALunarTower::GetMaxHealth() const { return LunarTowers::MaxHP[static_cast<int32>(Kind)] * (1.f + 0.25f * Level); }
float ALunarTower::GetRange() const { return LunarTowers::Range[static_cast<int32>(Kind)] * (1.f + 0.12f * Level); }
float ALunarTower::HeadZ() const { return PivotZ[static_cast<int32>(Kind)]; }
FVector ALunarTower::Up() const { return GetActorUpVector(); }
FVector ALunarTower::MuzzleLocation() const { return Head->GetComponentTransform().TransformPosition(MuzzleLocal[static_cast<int32>(Kind)]); }

float ALunarTower::GetAmmoFraction() const
{
	switch (Kind)
	{
	case ETowerKind::Agile: return static_cast<float>(Ammo / LunarTowers::AgileMag);
	case ETowerKind::Heavy: return static_cast<float>(Bricks / LunarTowers::HeavyMag);
	case ETowerKind::Depot: return static_cast<float>(Ammo / (LunarTowers::DepotDust * (1.0 + 0.5 * Level)));
	default: return 1.f;
	}
}

void ALunarTower::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bGhost) { return; }
	TickShells(Dt);
	if (Kind == ETowerKind::Depot) { return; }
	if (IsDisabled())
	{
		if ((SmokeT -= Dt) <= 0.f) { SmokeT = 0.7f; LunarFx::Burst(GetWorld(), GetActorLocation() + Up() * (HeadZ() + 60.f), FLinearColor(0.08f, 0.08f, 0.09f), 3); }
		return;
	}
	PullAmmo(Dt);
	Cool -= Dt;
	if (Kind == ETowerKind::Light) { TickLight(Dt); return; }
	PickTarget();
	AEnemyUnit* E = Target.Get();
	if (!E) // žádný pavouk: stavby hnízda v dosahu (věže u hnízda ho postupně rozstřílí, jako ve Factoriu)
	{
		NestScan -= Dt;
		if (NestScan <= 0.f)
		{
			NestScan = 1.f; TNest = nullptr; TPart = -1;
			for (ALunarNest* N : TActorRange<ALunarNest>(GetWorld()))
			{
				if (N->bCleared || FVector::Dist(N->Center(), GetActorLocation()) > GetRange() + 2500.f) { continue; }
				const int32 I = N->NearestPart(GetActorLocation(), GetRange());
				if (I >= 0) { TNest = N; TPart = I; break; }
			}
		}
	}
	ALunarNest* TN = E ? nullptr : TNest.Get();
	if (TN && !TN->PartTargetable(TPart)) { TN = nullptr; NestScan = 0.f; }
	if (!E && !TN) // nic v dosahu: hlava se pomalu rozhlíží
	{
		Sweep += Dt;
		HeadYaw += FMath::Sin(Sweep * 0.4f) * 20.f * Dt;
		HeadPitch = FMath::FInterpTo(HeadPitch, 0.f, Dt, 2.f);
		Head->SetRelativeRotation(FRotator(HeadPitch, HeadYaw, 0.f));
		return;
	}
	const bool bAimed = [&]()
	{
		const FTransform T = GetActorTransform();
		const FVector L = T.InverseTransformPosition(E ? E->GetActorLocation() + Up() * 60.0 : TN->PartPos(TPart)) - FVector(0, 0, HeadZ());
		const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(L.Y, L.X));
		const float WantPitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(L.Z, FVector2D(L.X, L.Y).Size())), -25.f, 40.f);
		HeadYaw = FMath::FixedTurn(HeadYaw, WantYaw, (Kind == ETowerKind::Agile ? 420.f : 110.f) * Dt);
		HeadPitch = FMath::FInterpTo(HeadPitch, Kind == ETowerKind::Heavy ? 18.f : WantPitch, Dt, 8.f); // minomet střílí obloukem
		Head->SetRelativeRotation(FRotator(HeadPitch, HeadYaw, 0.f));
		return FMath::Abs(FMath::FindDeltaAngleDegrees(HeadYaw, WantYaw)) < 8.f;
	}();
	if (!bAimed || Cool > 0.f) { return; }
	if (Kind == ETowerKind::Agile && Ammo >= LunarTowers::AgileShotKg) { FireAgile(); }
	else if (Kind == ETowerKind::Heavy && Bricks >= 1.0) { FireHeavy(); }
}

void ALunarTower::PickTarget()
{
	const float R = GetRange();
	AEnemyUnit* Old = Target.Get();
	if (Old && Old->IsTargetable() && FVector::Dist(Old->GetActorLocation(), GetActorLocation()) < R) { return; }
	AEnemyUnit* Best = nullptr;
	double BestD = R;
	for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld()))
	{
		const double D = FVector::Dist(E->GetActorLocation(), GetActorLocation());
		if (D < BestD && E->IsTargetable()) { BestD = D; Best = E; } // skákač na hledí hráče: nestřílet
	}
	Target = Best;
	if (Best && Best != Old) { OnTargetAcquired(Best); }
}

void ALunarTower::FireAgile()
{
	AEnemyUnit* E = Target.Get();
	ALunarNest* N = TNest.Get();
	if (!E && !N) { return; }
	Ammo -= LunarTowers::AgileShotKg;
	Cool = 0.22f / FMath::Max(FireRateScale, 0.05f);
	const FVector Hit = E ? E->GetActorLocation() + Up() * 50.0 : N->PartPos(TPart);
	if (E) { E->TakeHit(7.f * (1.f + 0.4f * Level)); } // může pavouka zabít (zmizí), Hit je spočítaný předem
	else { N->HitPart(TPart, 7.f * (1.f + 0.4f * Level)); }
	OnFired(Kind, Hit);
}

void ALunarTower::FireHeavy()
{
	AEnemyUnit* E = Target.Get();
	ALunarNest* TN = TNest.Get();
	ALunarPlanet* Pl = Planet.Get();
	if (!Pl || (!E && !TN)) { return; }
	Bricks -= 1.0;
	Cool = 2.0f / FMath::Max(FireRateScale, 0.05f);
	FShell S;
	S.From = MuzzleLocation();
	const FVector Lead = E ? E->GetActorLocation() + E->GetMoveVel() * 0.9 : TN->PartPos(TPart); // míří tam, kde pavouk za chvíli bude
	S.To = Pl->SurfacePoint(Lead - Pl->Center());
	S.Fall = 0.9f;
	S.M = NewObject<UStaticMeshComponent>(this);
	S.M->SetStaticMesh(ArtMesh(TEXT("SM_Brick")) ? ArtMesh(TEXT("SM_Brick")) : Shape(TEXT("Cube")));
	S.M->SetupAttachment(RootComponent);
	S.M->SetUsingAbsoluteLocation(true); S.M->SetUsingAbsoluteRotation(true); S.M->SetUsingAbsoluteScale(true);
	S.M->SetCollisionEnabled(ECollisionEnabled::NoCollision); S.M->SetCastShadow(false);
	S.M->RegisterComponent();
	S.M->SetWorldScale3D(FVector(1.4f));
	Shells.Add(S);
	OnFired(Kind, S.To);
}

void ALunarTower::TickShells(float Dt)
{
	for (int32 I = Shells.Num() - 1; I >= 0; --I)
	{
		FShell& S = Shells[I];
		S.T += Dt / S.Fall;
		const float Arc = 300.f + static_cast<float>(FVector::Dist(S.From, S.To)) * 0.25f;
		const FVector P = FMath::Lerp(S.From, S.To, FMath::Min(S.T, 1.f)) + Up() * (FMath::Sin(PI * FMath::Min(S.T, 1.f)) * Arc);
		if (S.M) { S.M->SetWorldLocationAndRotation(P, FRotator(S.T * 540.f, S.T * 300.f, 0.f)); }
		if (S.T < 1.f) { continue; }
		const float Rad = 320.f * (1.f + 0.15f * Level), Dmg = 55.f * (1.f + 0.4f * Level);
		TArray<AEnemyUnit*> Hit;
		for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { if (E->IsTargetable() && FVector::Dist(E->GetActorLocation(), S.To) < Rad) { Hit.Add(E); } }
		for (AEnemyUnit* E : Hit) { E->TakeHit(Dmg * (1.f - 0.5f * static_cast<float>(FVector::Dist(E->GetActorLocation(), S.To)) / Rad)); }
		for (ALunarNest* N : TActorRange<ALunarNest>(GetWorld())) // stavby hnízda v okruhu výbuchu
		{
			if (N->bCleared || FVector::Dist(N->Center(), S.To) > 4000.0) { continue; }
			for (int32 J = 0; J < N->PartNum(); ++J) { const double D = FVector::Dist(N->PartPos(J), S.To); if (N->PartTargetable(J) && D < Rad + 250.0) { N->HitPart(J, Dmg); } }
		}
		LunarFx::Burst(GetWorld(), S.To + Up() * 30.0, FLinearColor(1.f, 0.45f, 0.1f), 12);
		LunarFx::Burst(GetWorld(), S.To + Up() * 20.0, LunarVisual::Dust, 10);
		LunarAudio::PlayAt(this, TEXT("SFX_Asteroid_Impact"), S.To, 0.55f, 4500.f);
		if (S.M) { S.M->DestroyComponent(); }
		Shells.RemoveAt(I);
	}
}

void ALunarTower::TickLight(float Dt)
{
	const ADayNightDirector* DN = Director(GetWorld());
	const bool bDark = DN && DN->IsDark();
	if (LitState != (bDark ? 1 : 0)) // rozsvítit / zhasnout jen při změně (Tint tvoří nový materiál)
	{
		LitState = bDark ? 1 : 0;
		Beam->SetVisibility(bDark); Spot->SetVisibility(bDark);
		LunarVisual::Tint(Lens, FLinearColor(1.f, 0.95f, 0.8f), bDark ? 12.f : 0.3f);
	}
	ShadowT -= Dt;
	if (ShadowT <= 0.f) // ponytail: stín jen u reflektorů do 35 m od hráče, který je uvnitř základny (stínovaný reflektor stojí hodně snímků)
	{
		ShadowT = 0.5f;
		bool bSh = false;
		const APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		if (bDark && Me && Planet.IsValid())
		{
			const FVector L = Me->GetActorLocation() - Planet->PoleTop();
			bSh = LunarBase::Inside(L.X, L.Y, 30.0) && FMath::Abs(L.Z) < 900.0 && FVector::Dist(Me->GetActorLocation(), GetActorLocation()) < 3500.0;
		}
		if (Spot->CastShadows != bSh) { Spot->SetCastShadows(bSh); }
	}
	if (!bDark) { return; }
	PickTarget();
	if (AEnemyUnit* E = Target.Get()) // drží pavouka v kuželu
	{
		const FVector L = GetActorTransform().InverseTransformPosition(E->GetActorLocation()) - FVector(0, 0, HeadZ());
		HeadYaw = FMath::FixedTurn(HeadYaw, FMath::RadiansToDegrees(FMath::Atan2(L.Y, L.X)), (150.f + 40.f * Level) * Dt);
		HeadPitch = FMath::FInterpTo(HeadPitch, FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(L.Z, FVector2D(L.X, L.Y).Size())), -20.f, 10.f), Dt, 4.f);
	}
	else { Sweep += Dt; HeadYaw += 28.f * Dt; HeadPitch = FMath::FInterpTo(HeadPitch, -6.f, Dt, 2.f); } // pátrá dokola
	Head->SetRelativeRotation(FRotator(HeadPitch, HeadYaw, 0.f));
	const FVector O = MuzzleLocation(), Dir = Head->GetForwardVector();
	const float R = GetRange(), Cos = FMath::Cos(FMath::DegreesToRadians(LightHalfAngle + 3.f));
	for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld()))
	{
		const FVector V = E->GetActorLocation() + Up() * 60.0 - O;
		const float D = static_cast<float>(V.Size());
		if (D < R && FVector::DotProduct(V / FMath::Max(D, 1.f), Dir) > Cos) { E->Light(FMath::Clamp(1.f - 0.5f * D / R + 0.15f * Level, 0.f, 1.f)); }
	}
}

// zásobník se dobíjí ze skladu munice v dosahu (svítící čára = přísun)
void ALunarTower::PullAmmo(float Dt)
{
	if ((Refill -= Dt) > 0.f || Kind == ETowerKind::Light) { return; }
	Refill = Kind == ETowerKind::Heavy ? 1.5f : 0.5f;
	const bool bNeed = Kind == ETowerKind::Agile ? Ammo < LunarTowers::AgileMag - 0.45 : Bricks <= LunarTowers::HeavyMag - 1.0;
	if (!bNeed) { return; }
	for (ALunarTower* D : TActorRange<ALunarTower>(GetWorld()))
	{
		if (D->Kind != ETowerKind::Depot || D->bGhost || D->IsDisabled() || FVector::Dist(D->GetActorLocation(), GetActorLocation()) > D->GetRange()) { continue; }
		bool bGot = false;
		if (Kind == ETowerKind::Agile && D->Ammo >= 0.05) { const double Kg = FMath::Min(0.5, D->Ammo); D->Ammo -= Kg; Ammo += Kg; bGot = true; }
		if (Kind == ETowerKind::Heavy && D->Bricks >= 1.0) { D->Bricks -= 1.0; Bricks += 1.0; bGot = true; }
		if (bGot)
		{
			LunarFx::Tracer(GetWorld(), D->GetActorLocation() + D->GetActorUpVector() * 180.0, GetActorLocation() + Up() * (HeadZ() - 10.f), FLinearColor(3.f, 1.1f, 0.15f));
			return;
		}
	}
}

void ALunarTower::OnFired_Implementation(ETowerKind InKind, FVector At)
{
	if (InKind == ETowerKind::Heavy) { MuzzleFx(1.6f); PlayTowerSound(TEXT("SFX_TowerHeavy"), 1.f); }
	else { MuzzleFx(0.6f); ShotFx(At); PlayTowerSound(TEXT("SFX_TowerAgile"), 0.45f); }
}

void ALunarTower::MuzzleFx(float Scale)
{
	const FVector M = MuzzleLocation();
	LunarFx::Burst(GetWorld(), M, FLinearColor(3.f, 1.6f, 0.4f), FMath::Max(2, FMath::RoundToInt(4.f * Scale)));
	if (Scale > 1.f) { LunarFx::Burst(GetWorld(), M, FLinearColor(0.25f, 0.24f, 0.22f), FMath::RoundToInt(5.f * Scale)); } // kouř z minometu
}

void ALunarTower::ShotFx(FVector At)
{
	LunarFx::Tracer(GetWorld(), MuzzleLocation(), At, FLinearColor(3.f, 2.5f, 1.5f));
	LunarFx::Burst(GetWorld(), At, LunarVisual::Dust, 3);
}

void ALunarTower::PlayTowerSound(FName Sound, float Volume)
{
	LunarAudio::PlayAt(this, *Sound.ToString(), MuzzleLocation(), Volume, 4500.f);
}

void ALunarTower::Bite(float Dmg)
{
	if (IsDisabled() || bGhost) { return; }
	Health -= Dmg;
	LunarFx::Burst(GetWorld(), GetActorLocation() + Up() * 80.0, FLinearColor(0.4f, 0.8f, 3.f), 3);
	if (Health > 0.f) { return; }
	Health = 0.f;
	SetDisabledLook(true);
	if (ADayNightDirector* DN = Director(GetWorld())) { DN->NoteTowerLost(); }
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s je zničená! Ráno se opraví (za kredity)."), LunarTowers::Name[static_cast<int32>(Kind)])), 4.f); }
	LunarAudio::PlayAt(this, TEXT("SFX_Static_Burst"), GetActorLocation(), 1.f, 5000.f);
	OnTowerDisabled();
}

void ALunarTower::SetDisabledLook(bool bOff)
{
	LitState = -1;
	if (bOff) { Head->SetRelativeRotation(FRotator(-22.f, HeadYaw, 8.f)); Beam->SetVisibility(false); Spot->SetVisibility(false); if (Kind == ETowerKind::Light) { LunarVisual::Tint(Lens, FLinearColor(0.05f, 0.05f, 0.05f), 0.f); } }
}

double ALunarTower::EatDust(double Kg)
{
	if (Kind == ETowerKind::Heavy || Kind == ETowerKind::Light) { return 0.0; }
	const double Ok = FMath::Clamp(Kg, 0.0, Ammo);
	Ammo -= Ok;
	return Ok;
}

double ALunarTower::DustRoom() const
{
	const double Cap = Kind == ETowerKind::Agile ? LunarTowers::AgileMag : Kind == ETowerKind::Depot ? LunarTowers::DepotDust * (1.0 + 0.5 * Level) : 0.0;
	return FMath::Max(0.0, Cap - Ammo);
}

double ALunarTower::AcceptDust(double Kg)
{
	const double Ok = FMath::Clamp(Kg, 0.0, DustRoom());
	Ammo += Ok;
	return Ok;
}

bool ALunarTower::AcceptItem(double Kg, bool bBrick)
{
	if (bBrick)
	{
		const double Cap = Kind == ETowerKind::Heavy ? LunarTowers::HeavyMag : Kind == ETowerKind::Depot ? LunarTowers::DepotBricks * (1.0 + 0.5 * Level) : 0.0;
		if (Bricks + 1.0 > Cap + 1e-3) { return false; }
		Bricks += 1.0;
		return true;
	}
	if (Kind != ETowerKind::Agile && Kind != ETowerKind::Depot) { return false; }
	const double Cap = Kind == ETowerKind::Agile ? LunarTowers::AgileMag : LunarTowers::DepotDust * (1.0 + 0.5 * Level);
	if (Ammo + Kg > Cap + 1e-3) { return false; }
	Ammo += Kg;
	return true;
}

double ALunarTower::RepairCost() const { return (1.0 - Health / GetMaxHealth()) * LunarTowers::Price[static_cast<int32>(Kind)] * 0.35; }

bool ALunarTower::Upgrade()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || Level >= LunarTowers::MaxLevel) { return false; }
	const int32 Cost = LunarTowers::UpgradeCost(Level);
	if (Eco->Chitin < Cost) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Na vylepšení potřebuješ %d chitinu (máš %d). Chitin padá z pavouků, vysaj ho."), Cost, Eco->Chitin)), 3.f); return false; }
	Eco->Chitin -= Cost;
	const float Frac = Health / GetMaxHealth();
	++Level;
	Health = GetMaxHealth() * Frac;
	if (Kind == ETowerKind::Light) { Setup(Kind, Planet.Get()); Health = GetMaxHealth() * Frac; } // delší kužel
	LunarFx::Burst(GetWorld(), GetActorLocation() + Up() * (HeadZ() + 80.f), FLinearColor(0.6f, 0.3f, 1.2f), 14);
	LunarAudio::PlayAt(this, TEXT("SFX_Upgrade"), GetActorLocation(), 1.f, 3000.f);
	Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("%s: úroveň %d (dostřel, síla a odolnost nahoru)."), LunarTowers::Name[static_cast<int32>(Kind)], Level)), 3.f);
	OnUpgraded(Level);
	return true;
}

FString ALunarTower::Label() const
{
	const int32 K = static_cast<int32>(Kind);
	FString S = LunarTowers::Name[K];
	if (Level > 0) { S += FString::Printf(TEXT("  úr. %d"), Level); }
	switch (Kind)
	{
	case ETowerKind::Agile: S += FString::Printf(TEXT("  |  prach %.1f / %.0f kg"), Ammo, LunarTowers::AgileMag); break;
	case ETowerKind::Heavy: S += FString::Printf(TEXT("  |  cihly %.0f / %.0f"), Bricks, LunarTowers::HeavyMag); break;
	case ETowerKind::Depot: S += FString::Printf(TEXT("  |  prach %.0f / %.0f kg  cihly %.0f / %.0f"), Ammo, LunarTowers::DepotDust * (1.0 + 0.5 * Level), Bricks, LunarTowers::DepotBricks * (1.0 + 0.5 * Level)); break;
	default: break;
	}
	if (IsDisabled()) { S += TEXT("  |  ZNIČENO"); }
	else if (Health < GetMaxHealth() - 0.5f) { S += FString::Printf(TEXT("  |  %.0f %%"), 100.f * Health / GetMaxHealth()); }
	if ((Kind == ETowerKind::Agile && Ammo < LunarTowers::AgileShotKg) || (Kind == ETowerKind::Heavy && Bricks < 1.0)) { S += TEXT("  |  BEZ MUNICE"); }
	return S;
}

void ALunarTower::SetGhostLook(bool bOk)
{
	const FLinearColor C = bOk ? FLinearColor(0.1f, 0.9f, 0.3f) : FLinearColor(0.95f, 0.1f, 0.1f);
	for (UStaticMeshComponent* M : { BaseMesh, Head }) { if (M->GetStaticMesh()) { LunarVisual::Tint(M, C, 0.8f); } }
}

void ALunarTower::HideGhost()
{
	if (GGhost.IsValid()) { GGhost->Destroy(); }
	GGhost = nullptr; GGhostOk = -1;
}

ALunarTower* ALunarTower::Near(UWorld* W, const FVector& P, float MaxDist)
{
	ALunarTower* Best = nullptr;
	double BestD = MaxDist;
	for (ALunarTower* T : TActorRange<ALunarTower>(W)) { const double D = FVector::Dist(T->GetActorLocation(), P); if (!T->bGhost && D < BestD) { BestD = D; Best = T; } }
	return Best;
}

ALunarTower* ALunarTower::SinkAt(UWorld* W, const FVector& P, bool bBrick)
{
	for (ALunarTower* T : TActorRange<ALunarTower>(W))
	{
		const bool bTakes = T->Kind == ETowerKind::Depot || (bBrick ? T->Kind == ETowerKind::Heavy : T->Kind == ETowerKind::Agile);
		if (bTakes && !T->bGhost && FVector::Dist(T->GetActorLocation(), P) < LunarTowers::Footprint[static_cast<int32>(T->Kind)] + 90.f) { return T; }
	}
	return nullptr;
}

void ALunarTower::BuildTick(APlayerController* PC, APawn* Me, ULunarEconomySubsystem* Eco, ALunarPlanet* Pl, ETowerKind InKind, bool bClick, bool bRemove, bool bRotate)
{
	UWorld* W = Me->GetWorld();
	if (bRotate) { GBuildYaw += 45.f; }
	FVector VL; FRotator VR;
	PC->GetPlayerViewPoint(VL, VR);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TowerAim), false, Me);
	if (GGhost.IsValid()) { Q.AddIgnoredActor(GGhost.Get()); }
	if (!Pl || !W->LineTraceSingleByChannel(H, VL, VL + VR.Vector() * 1500.f, ECC_Visibility, Q)) { HideGhost(); Eco->BuildCount = 0; return; }
	if (bRemove) // PMB na věž: zbourá ji (celá cena zpět, prach ze skladu jako kredity)
	{
		ALunarTower* T = Cast<ALunarTower>(H.GetActor());
		if (!T) { T = Near(W, H.ImpactPoint, 200.f); }
		if (T)
		{
			Eco->AddCredits(LunarTowers::Price[static_cast<int32>(T->Kind)] + (T->Kind == ETowerKind::Depot || T->Kind == ETowerKind::Agile ? T->Ammo * LunarTools::KrPerKg : 0.0));
			LunarFx::Burst(W, T->GetActorLocation() + T->Up() * 80.0, FLinearColor(0.3f, 0.6f, 1.f), 10);
			LunarAudio::Play2D(Me, TEXT("SFX_Sell"), 0.7f);
			T->Destroy();
		}
		return;
	}
	const int32 K = static_cast<int32>(InKind);
	const FVector Up = (H.ImpactPoint - Pl->Center()).GetSafeNormal(), At = Pl->SurfacePoint(Up);
	const float Fp = LunarTowers::Footprint[K];
	FString Why;
	const FVector L = At - Pl->PoleTop();
	if (FMath::Abs(L.Z) < 2000.0 && LunarBase::Inside(L.X, L.Y, Fp + 40.0)) { Why = TEXT("V budově základny se nestaví"); }
	for (ALunarTower* T : TActorRange<ALunarTower>(W))
	{
		if (Why.IsEmpty() && !T->bGhost && FVector::Dist(T->GetActorLocation(), At) < Fp + LunarTowers::Footprint[static_cast<int32>(T->Kind)] + 30.f) { Why = TEXT("Moc blízko jiné věže"); }
	}
	if (Why.IsEmpty()) { for (const ALunarBelts* Bl : TActorRange<ALunarBelts>(W)) { if (Bl->NearBelt(At, Fp * 0.8f)) { Why = TEXT("Stojí tu pás"); } break; } }
	if (Why.IsEmpty())
	{
		FCollisionQueryParams OQ(SCENE_QUERY_STAT(TowerFit), false, Me);
		OQ.AddIgnoredActor(Pl);
		if (GGhost.IsValid()) { OQ.AddIgnoredActor(GGhost.Get()); }
		if (W->OverlapBlockingTestByChannel(At + Up * (Fp + 30.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Fp * 0.8f), OQ)) { Why = TEXT("Tady stavět nejde"); }
	}
	const double Price = LunarTowers::Price[K];
	if (Why.IsEmpty() && Eco->GetCredits() < Price) { Why = TEXT("Nemáš dost kreditů"); }
	const bool bOk = Why.IsEmpty();
	Eco->BuildCount = 1; Eco->BuildCost = Price; Eco->bBuildOk = bOk; Eco->BuildNote = Why;
	// duch: zelený / červený model věže
	if (GGhost.IsValid() && GGhost->Kind != InKind) { HideGhost(); }
	if (!GGhost.IsValid())
	{
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALunarTower* G = W->SpawnActor<ALunarTower>(ALunarTower::StaticClass(), At, FRotator::ZeroRotator, P);
		G->bGhost = true;
		G->Setup(InKind, Pl);
		G->SetActorEnableCollision(false);
		G->Lens->SetVisibility(false);
		GGhost = G; GGhostOk = -1;
	}
	FVector Fwd = FVector::ForwardVector - Up * FVector::DotProduct(FVector::ForwardVector, Up);
	Fwd = Fwd.GetSafeNormal().RotateAngleAxis(GBuildYaw, Up);
	GGhost->SetActorLocationAndRotation(At, FRotationMatrix::MakeFromXZ(Fwd, Up).Rotator());
	if (GGhostOk != (bOk ? 1 : 0)) { GGhostOk = bOk ? 1 : 0; GGhost->SetGhostLook(bOk); }
	if (!bClick) { return; }
	if (!bOk) { Eco->ShowMessage(FText::FromString(Why), 2.5f); return; }
	Eco->AddCredits(-Price);
	Spawn(W, InKind, Pl, At, GBuildYaw);
	LunarAudio::Play2D(Me, TEXT("SFX_Buy"), 0.8f);
	static const TCHAR* const Hint[LunarTowers::Kinds] = {
		TEXT("Prachomet postaven. Munice: prach (E vysype z vysavače) nebo pás s tankery; sám si bere ze skladu munice do 15 m."),
		TEXT("Těžká věž postavena. Střílí cihly z lisu: veď k ní pás s cihlami, nebo ji postav do 15 m od skladu munice."),
		TEXT("Reflektor postaven. V noci oslní pavouky v kuželu: zpomalí je a pavouci se mu vyhýbají."),
		TEXT("Sklad munice postaven. Vysyp do něj prach (E) nebo k němu doveď pás; zásobuje věže do 15 m."),
	};
	Eco->ShowMessage(FText::FromString(Hint[K]), 6.f);
}

// ---------- chitin a pytel prachu ----------
ALunarPickup* ALunarPickup::DropChitin(UWorld* W, ALunarPlanet* Pl, const FVector& At, int32 N)
{
	ALunarPickup* D = Drop(W, Pl, At, 0.0);
	if (D && N > 1)
	{
		D->ChitinN = N;
		D->Mesh->SetWorldScale3D(FVector(FMath::Min(1.8f + 0.12f * N, 6.f)));
		LunarVisual::Tint(D->Mesh, FLinearColor(0.5f, 0.25f, 0.8f), 3.f); // jádro hnízda svítí fialově
	}
	return D;
}

ALunarPickup::ALunarPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

ALunarPickup* ALunarPickup::Drop(UWorld* W, ALunarPlanet* Pl, const FVector& At, double InKg)
{
	if (!W || !Pl) { return nullptr; }
	const FVector Up = (At - Pl->Center()).GetSafeNormal();
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALunarPickup* D = W->SpawnActor<ALunarPickup>(At + Up * 80.0, FRotator::ZeroRotator, P);
	if (!D) { return nullptr; }
	D->Planet = Pl; D->Kg = InKg;
	const FVector Side = FVector::CrossProduct(Up, FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f))).GetSafeNormal();
	D->Vel = Up * FMath::FRandRange(260.0, 380.0) + Side * FMath::FRandRange(80.0, 220.0);
	if (InKg > 0.0)
	{
		D->Mesh->SetStaticMesh(ArtMesh(TEXT("SM_DustBag")) ? ArtMesh(TEXT("SM_DustBag")) : Shape(TEXT("Sphere")));
		D->Mesh->SetWorldScale3D(FVector(1.2f));
	}
	else
	{
		D->Mesh->SetStaticMesh(ArtMesh(TEXT("SM_Chitin")) ? ArtMesh(TEXT("SM_Chitin")) : Shape(TEXT("Cube")));
		D->Mesh->SetWorldScale3D(FVector(1.8f));
		LunarVisual::Tint(D->Mesh, FLinearColor(0.32f, 0.18f, 0.48f), 0.9f); // fialový krunýř se slabým svitem, ať jde v noci najít
	}
	return D;
}

void ALunarPickup::Tick(float Dt)
{
	Super::Tick(Dt);
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return; }
	Age += Dt;
	FVector P = GetActorLocation();
	const FVector Up = (P - Pl->Center()).GetSafeNormal();
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const double ToMe = Me ? FVector::Dist(Me->GetActorLocation(), P) : 1e9;
	if (Me && Eco && Age > 0.6f && (ToMe < 140.0 || (Eco->IsVacuuming() && ToMe < 700.0))) // vysavač ho přitáhne
	{
		P += (Me->GetActorLocation() - P).GetSafeNormal() * FMath::Min(ToMe, 1100.0 * Dt);
		SetActorLocation(P);
		if (FVector::Dist(Me->GetActorLocation(), P) > 120.0) { return; }
		if (Kg > 0.0)
		{
			const double Got = Eco->AddDust(Kg);
			Kg -= Got;
			if (Got > 0.01) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Vysál jsi %.1f kg prachu, který pavouk snědl."), Got)), 2.5f); }
			if (Kg > 0.01) { bLanded = false; Vel = Up * 200.0; Age = 0.f; return; } // nevejde se: odskočí
		}
		else
		{
			Eco->Chitin += ChitinN;
			if (ADayNightDirector* DN = Director(GetWorld())) { for (int32 K = 0; K < ChitinN; ++K) { DN->NoteChitin(); } }
			Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("+%d chitin (máš %d). U věže ho utratíš klávesou U."), ChitinN, Eco->Chitin)), 2.5f);
		}
		LunarAudio::Play2D(this, TEXT("SFX_Chitin"), 0.7f);
		Destroy();
		return;
	}
	if (!bLanded)
	{
		Vel -= Up * (300.0 * Dt); // měsíční gravitace (trochu silnější, ať se dlouho nevznáší)
		P += Vel * Dt;
		const FVector G = Pl->SurfacePoint(P - Pl->Center());
		if (FVector::DotProduct(P - G, Up) < 15.0) { P = G + Up * 15.0; bLanded = true; }
		SetActorLocation(P);
	}
	else { SetActorLocation(Pl->SurfacePoint(Up) + Up * (18.0 + 6.0 * FMath::Sin(Age * 2.5f))); }
	SetActorRotation(FRotationMatrix::MakeFromZX(Up, FVector::CrossProduct(Up, FVector::RightVector).RotateAngleAxis(Age * 60.f, Up)).Rotator());
}

// lunar.towertest [shot]: u základny sklad, Prachomet, Těžká věž a Reflektor, sklad dostane prach a cihly, pak noc s pavouky;
// log: munice, zásahy, zabití, chitin, omráčení. S "shot" snímky obrazovky (běh s -RenderOffscreen).
static FAutoConsoleCommandWithWorldAndArgs GTowerTest(TEXT("lunar.towertest"), TEXT("Headless test of night defense towers"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2;
		static int32 N = 0;
		static bool bShot = false, bWeb = false;
		bShot = Args.Contains(TEXT("shot")); bWeb = Args.Contains(TEXT("web")); N = 0; // web: prázdný sklad, pavouci jdou po robotech
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ADayNightDirector* DN = Director(W);
			APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Pl || !DN || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: towertest missing planet/director/player")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto At = [&](double X, double Y) { return Pl->SurfacePoint(Pl->PoleTop() + FVector(X, Y, 0) - Pl->Center()); };
			ALunarTower* Dep = ALunarTower::Spawn(W, ETowerKind::Depot, Pl, At(0, 4300), 0.f);
			ALunarTower* Ag = ALunarTower::Spawn(W, ETowerKind::Agile, Pl, At(-500, 4700), 0.f);
			ALunarTower* Hv = ALunarTower::Spawn(W, ETowerKind::Heavy, Pl, At(500, 4800), 0.f);
			ALunarTower* Li = ALunarTower::Spawn(W, ETowerKind::Light, Pl, At(0, 5300), 90.f);
			const double D1 = bWeb ? 0.0 : Dep->AcceptDust(120.0);
			int32 B = 0; for (int32 K = 0; K < 20; ++K) { B += Dep->AcceptItem(1.0, true) ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("Lunar: towertest built depot dust=%.0f bricks=%d agile=%.1f heavy=%.0f light=%d"), D1, B, Ag->Ammo, Hv->Bricks, Li != nullptr);
			// kamera za věžemi (nad hráčem) se dívá ven, odkud přijdou pavouci
			const FVector CamAt = At(-700, 3300) + (At(-700, 3300) - Pl->Center()).GetSafeNormal() * 520.0;
			if (ACameraActor* Cam = W->SpawnActor<ACameraActor>(CamAt, (At(200, 6200) - CamAt).Rotation()))
			{
				if (APlayerController* PC = W->GetFirstPlayerController()) { PC->SetViewTargetWithBlend(Cam, 0.f); }
			}
			// kontejner s prachem a dva roboti na boku: pavouci po nich jdou, roboty omráčí pavučinou
			for (ALunarBelts* Bl : TActorRange<ALunarBelts>(W))
			{
				const int32 Ct = Bl->AddSeg(At(1900, 6500), FVector(1, 0, 0), 3);
				Bl->ContainerAdd(Ct, 60.0);
				for (ALunarRobots* Rb : TActorRange<ALunarRobots>(W)) { Rb->Add(Bl->ContainerPos(Ct), 0.f); Rb->Add(Bl->ContainerPos(Ct), 12.f); break; }
				break;
			}
			DN->StartTwilight();
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, Dep, Ag, Hv, Li, DN, Eco, Pl]()
			{
				++N;
				if (N == 3) { DN->StartNight(); }
				if (N == 4) // pavouci rovnou proti věžím (doupata jsou daleko a náhodně)
				{
					for (int32 K = 0; K < 5; ++K)
					{
						const FVector P = Pl->SurfacePoint(Pl->PoleTop() + (bWeb ? FVector(1300.0 + 300.0 * K, 7800.0, 0) : FVector(-1200.0 + 600.0 * K, 6800.0, 0)) - Pl->Center());
						if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator)) { E->Init(DN, Pl->PoleTop(), 90.f, 230.f, 5.0); E->InitSpider(Pl); }
					}
				}
				int32 Sp = 0; FString St; for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { ++Sp; St += E->DebugState(); }
				int32 Ch = 0; for (ALunarPickup* C : TActorRange<ALunarPickup>(W)) { ++Ch; }
				UE_LOG(LogTemp, Display, TEXT("Lunar: towertest t=%d phase=%d spiders=%d depot=%.1f/%.0f agile=%.2f heavy=%.0f hp=%.0f/%.0f/%.0f kills=%d eaten=%.1f pickups=%d %s"),
					N, static_cast<int32>(DN->GetPhase()), Sp, Dep->Ammo, Dep->Bricks, Ag->Ammo, Hv->Bricks, Ag->Health, Hv->Health, Li->Health, DN->Night.Kills, DN->Night.Eaten, Ch, *St);
				if (bShot && (N == 2 || N == 8 || N == 12 || N == 16 || N == 22 || N == 30)) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/tower_%d.png"), N), false, false); }
				if (N == 36) { DN->StartDay(); }
				if (N == 37) { const FNightReport& R = DN->GetReport(); UE_LOG(LogTemp, Display, TEXT("Lunar: towertest report kills=%d chitin=%d eaten=%.1f stunned=%d repair=%.0f held=%d"), R.Kills, R.Chitin, R.Eaten, R.Stunned, R.Repair, R.bHeld); }
				if (bWeb && N % 4 == 0) { for (ALunarRobots* Rb : TActorRange<ALunarRobots>(W)) { FString Rs; for (int32 I = 0; I < Rb->Count(); ++I) { Rs += FString::Printf(TEXT(" [%.1fkg%s]"), Rb->BotKg(I), Rb->IsStunned(I) ? TEXT(" OMRÁČEN") : TEXT("")); } UE_LOG(LogTemp, Display, TEXT("Lunar: towertest robots%s"), *Rs); break; } }
				if (bShot && N == 38) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/tower_dawn.png"), false, false); }
				if (N > 39) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
			}), 1.5f, true);
		}), 6.f, false);
	}));
