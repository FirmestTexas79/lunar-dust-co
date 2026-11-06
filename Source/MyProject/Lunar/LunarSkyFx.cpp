#include "Lunar/LunarSkyFx.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Lunar/EventDirector.h"
#include "MyProjectCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr float StarDist = 60000.f;                      // hvězdy letí po kouli 600 m kolem hráče (daleko za obzorem Měsíce)
	const FLinearColor MeteorGlow(1.f, 0.4f, 0.08f);
	const FLinearColor ShardCol(0.55f, 0.75f, 1.f);         // úlomek meteoritu: modře svítící krystal
	constexpr double ShardReward = 120.0;
}

ALunarSkyFx::ALunarSkyFx()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Streaks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Streaks"));
	Streaks->SetupAttachment(RootComponent);
	Streaks->NumCustomDataFloats = 1;                        // jas stopy (materiál M_StarStreak ho čte přes PerInstanceCustomData)
	Streaks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Streaks->SetCastShadow(false);
	Streaks->bNeverDistanceCull = true;
	Streaks->SetBoundsScale(1000.f);                         // hvězdy jsou kolem hráče, ne kolem actoru
}

ALunarSkyFx* ALunarSkyFx::Get(UWorld* World)
{
	if (!World) { return nullptr; }
	for (TActorIterator<ALunarSkyFx> It(World); It; ++It) { return *It; }
	return World->SpawnActor<ALunarSkyFx>();
}

bool ALunarSkyFx::PlayerFrame(FVector& Eye, FVector& Up, FVector& Center) const
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!P) { return false; }
	Eye = P->GetActorLocation();
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	Center = Pl ? Pl->Center() : Eye - FVector(0, 0, 100000);
	Up = (Eye - Center).GetSafeNormal();
	return true;
}

// ---------- hvězdný déšť ----------

void ALunarSkyFx::StartStars(float Duration, int32 Density)
{
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	StarsLeft = FMath::Max(Duration, 1.f);
	Wanted = FMath::Clamp(Density, 10, 600);
	const FVector T = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
	Radiant = (Up * 0.8f + T * 0.6f).GetSafeNormal();          // roj vychází z jednoho místa vysoko na obloze
	if (!Streaks->GetStaticMesh())
	{
		Streaks->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Streaks->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_StarStreak.M_StarStreak")));
	}
	Stars.SetNum(Wanted);
	Streaks->ClearInstances();
	for (int32 I = 0; I < Wanted; ++I) { Streaks->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector)); Stars[I].bLive = false; }
}

void ALunarSkyFx::StopStars() { StarsLeft = FMath::Min(StarsLeft, 0.01f); }

void ALunarSkyFx::TickStars(float Dt)
{
	if (Stars.IsEmpty()) { return; }
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	StarsLeft -= Dt;
	const bool bSpawn = StarsLeft > 0.f;
	SpawnCarry += bSpawn ? Wanted * Dt / 0.8f : 0.f;          // průměrná délka života 0,8 s: tolik nových za sekundu, aby jich letělo Wanted
	bool bAny = false;
	for (int32 I = 0; I < Stars.Num(); ++I)
	{
		FStar& S = Stars[I];
		if (!S.bLive && SpawnCarry >= 1.f)
		{
			SpawnCarry -= 1.f;
			// start kolem radiantu (do 70°), ale nad obzorem; letí od radiantu pryč
			FVector D = FMath::VRandCone(Radiant, FMath::DegreesToRadians(70.f));
			if (FVector::DotProduct(D, Up) < 0.12f) { D = (D + Up * 0.4f).GetSafeNormal(); }
			S.Dir = D;
			S.Axis = FVector::CrossProduct(Radiant, D).GetSafeNormal();      // otáčení kolem téhle osy = pohyb od radiantu
			if (S.Axis.IsNearlyZero()) { S.Axis = FVector::CrossProduct(Up, D).GetSafeNormal(); }
			S.Speed = FMath::DegreesToRadians(FMath::FRandRange(18.f, 42.f));
			S.Life = FMath::FRandRange(0.35f, 1.25f);
			S.Width = FMath::FRand() < 0.06f ? 3.f : FMath::FRandRange(0.7f, 1.4f); // občas jasný bolid
			S.Age = 0.f;
			S.bLive = true;
		}
		float Bright = 0.f;
		FTransform X(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
		if (S.bLive)
		{
			S.Age += Dt;
			if (S.Age >= S.Life) { S.bLive = false; }
			else
			{
				S.Dir = FQuat(S.Axis, S.Speed * Dt).RotateVector(S.Dir);
				const FVector Tan = FVector::CrossProduct(S.Axis, S.Dir).GetSafeNormal();       // směr letu po obloze
				const float Len = StarDist * S.Speed * 0.18f * S.Width;                        // stopa za hvězdou (~0,18 s letu)
				const float Th = 70.f * S.Width;
				const FVector Head = Eye + S.Dir * StarDist;
				X = FTransform(FRotationMatrix::MakeFromZ(Tan).ToQuat(), Head - Tan * Len * 0.5f, FVector(Th / 100.f, Th / 100.f, Len / 100.f));
				const float K = S.Age / S.Life;
				Bright = FMath::Sin(K * PI) * (S.Width > 2.f ? 3.f : 1.f);
				bAny = true;
			}
		}
		Streaks->UpdateInstanceTransform(I, X, true, false, true);
		Streaks->SetCustomDataValue(I, 0, Bright, false);
	}
	Streaks->MarkRenderStateDirty();
	if (!bSpawn && !bAny) { Stars.Reset(); Streaks->ClearInstances(); }
}

// ---------- déšť meteoritů ----------

UStaticMeshComponent* ALunarSkyFx::Part(const TCHAR* Mesh, const FVector& Scale, const FLinearColor& Col, float Glow)
{
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	M->SetupAttachment(RootComponent);
	M->SetWorldScale3D(Scale);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->RegisterComponent();
	LunarVisual::Tint(M, Col, Glow);
	return M;
}

void ALunarSkyFx::StartMeteors(int32 Count, float Duration)
{
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	const FVector Side = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
	for (int32 I = 0; I < FMath::Clamp(Count, 1, 40); ++I)
	{
		// místo dopadu 15-60 m od hráče po povrchu
		const FVector T = FQuat(Up, FMath::FRandRange(0.f, 2.f * PI)).RotateVector(Side);
		const float Ang = FMath::FRandRange(1500.f, 6000.f) / FMath::Max(1.f, (Eye - C).Size());
		const FVector Dir = FQuat(FVector::CrossProduct(Up, T).GetSafeNormal(), Ang).RotateVector(Up);
		FMeteor M;
		M.To = Pl ? Pl->SurfacePoint(Dir) : Eye + T * 3000.f;
		M.From = M.To + Dir * 9000.f + Side * 5000.f;          // všechny přilétají ze stejné strany, šikmo
		M.Delay = FMath::FRandRange(0.f, FMath::Max(Duration - 3.f, 0.5f));
		M.Fall = FMath::FRandRange(1.8f, 2.6f);
		M.Rock = Part(TEXT("/Game/Art/Meshes/SM_Rock_01.SM_Rock_01"), FVector(FMath::FRandRange(0.6f, 1.2f)), FLinearColor(0.12f, 0.11f, 0.1f), 2.f);
		M.Tail = Part(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.35f, 0.35f, 9.f), MeteorGlow, 10.f);
		M.Rock->SetVisibility(false); M.Tail->SetVisibility(false);
		Meteors.Add(M);
	}
	LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Incoming"), 0.6f);
}

void ALunarSkyFx::TickMeteors(float Dt)
{
	FVector Eye, Up, Ctr;
	if (!PlayerFrame(Eye, Up, Ctr)) { return; }
	for (int32 I = Meteors.Num() - 1; I >= 0; --I)
	{
		FMeteor& M = Meteors[I];
		if (M.Delay > 0.f) { M.Delay -= Dt; continue; }
		M.T += Dt;
		const float K = FMath::Square(FMath::Min(M.T / M.Fall, 1.f));       // zrychluje
		const FVector P = FMath::Lerp(M.From, M.To, K);
		const FVector V = (M.To - M.From).GetSafeNormal();
		M.Rock->SetVisibility(true); M.Tail->SetVisibility(true);
		M.Rock->SetWorldLocationAndRotation(P, FRotator(M.T * 200.f, M.T * 130.f, 0.f));
		M.Tail->SetWorldLocationAndRotation(P - V * 450.f, FRotationMatrix::MakeFromZ(V).Rotator());
		if (K < 1.f) { continue; }
		// dopad: záblesk, zvuk, úlomek na zemi
		LunarFx::Burst(GetWorld(), M.To, MeteorGlow, 14);
		LunarFx::Burst(GetWorld(), M.To, FLinearColor(0.3f, 0.29f, 0.28f), 10);
		LunarAudio::PlayAt(this, TEXT("SFX_Asteroid_Impact"), M.To, 0.7f, 6000.f);
		M.Rock->DestroyComponent(); M.Tail->DestroyComponent();
		FShard S;
		S.C = Part(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.35f, 0.35f, 0.6f), ShardCol, 6.f);
		const FVector Gu = (M.To - Ctr).GetSafeNormal();
		S.C->SetWorldLocationAndRotation(M.To + Gu * 40.f, FRotationMatrix::MakeFromZ(Gu).Rotator());
		S.Spin = FMath::FRandRange(40.f, 90.f);
		Shards.Add(S);
		Meteors.RemoveAt(I);
	}
	// úlomky: točí se, hráč je sebere, když k nim dojde (2,5 m)
	for (int32 I = Shards.Num() - 1; I >= 0; --I)
	{
		FShard& S = Shards[I];
		S.C->AddLocalRotation(FRotator(0.f, S.Spin * Dt, 0.f));
		const float Dist = FVector::Dist(Eye, S.C->GetComponentLocation());
		if (Dist < 250.f)
		{
			if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
			{
				E->AddCredits(ShardReward);
				E->ShowMessage(FText::FromString(FString::Printf(TEXT("Úlomek meteoritu: +%.0f kr"), ShardReward)), 2.f);
			}
			LunarAudio::Play2D(this, TEXT("SFX_Buy"), 0.7f);
			LunarFx::Burst(GetWorld(), S.C->GetComponentLocation(), ShardCol, 8);
			S.C->DestroyComponent();
			Shards.RemoveAt(I);
		}
	}
}

void ALunarSkyFx::Tick(float Dt)
{
	Super::Tick(Dt);
	TickStars(Dt);
	TickMeteors(Dt);
}

// lunar.skytest: hráč stojí venku na plošině a dívá se vzhůru; přes EventDirector (tedy přes graf BP_EventDirector) spustí
// hvězdný déšť, vyfotí ho, pak déšť meteoritů a vyfotí dopady. Mimo editor pak hru ukončí.
static FAutoConsoleCommandWithWorld GSkyTest(TEXT("lunar.skytest"), TEXT("Star shower and meteor shower screenshots via BP_EventDirector"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H;
		static int32 Step = 0;
		Step = 0;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			++Step;
			AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0);
			AEventDirector* D = TActorIterator<AEventDirector>(W) ? *TActorIterator<AEventDirector>(W) : nullptr;
			if (!C || !P || !PC || !D) { if (Step > 300) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest nothing to test")); } return; }
			auto Shot = [PC]() { PC->ConsoleCommand(TEXT("HighResShot 1600x900")); };
			if (Step == 60 || Step == 200)
			{
				C->SetActorLocationAndRotation(P->PoleTop() + FVector(0, 3600, 100), FRotator(0, 90, 0));
				C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
				C->PlanetLookDown(Step == 60 ? -38.f : -6.f);
			}
			if (Step == 70) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest class %s"), *D->GetClass()->GetName()); D->TriggerEvent(ELunarEvent::StarShower); }
			if (Step == 110 || Step == 150)
			{
				ALunarSkyFx* F = ALunarSkyFx::Get(W);
				UE_LOG(LogTemp, Display, TEXT("Lunar: skytest stars on=%d"), F && F->IsStarShowerOn());
				Shot();
			}
			if (Step == 210) { D->TriggerEvent(ELunarEvent::MeteorShower); }
			if (Step == 236 || Step == 252 || Step == 290) { Shot(); UE_LOG(LogTemp, Display, TEXT("Lunar: skytest meteors in air=%d shards=%d"), ALunarSkyFx::Get(W)->DebugMeteors(), ALunarSkyFx::Get(W)->DebugShards()); }
			if (Step == 320) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest done")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } W->GetTimerManager().ClearTimer(H); }
		}), 0.1f, true);
	}));
