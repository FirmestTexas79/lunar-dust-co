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
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarAmbience.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

namespace
{
	constexpr float StarDist = 60000.f;                      // hvězdy letí po kouli 600 m kolem hráče (daleko za obzorem Měsíce)
	const FLinearColor MeteorGlow(1.f, 0.4f, 0.08f);
	const FLinearColor ShardCol(0.55f, 0.75f, 1.f);         // úlomek meteoritu: modře svítící krystal
	constexpr double ShardReward = 120.0;
	constexpr int32 SpeckCount = 1100, HazeCount = 160;       // prachová bouře: zrnka ve vzduchu a chuchvalce u země
	constexpr float StormRange = 3500.f;                      // prach je kolem hráče do 35 m
	const FLinearColor StormTint(1.f, 0.88f, 0.66f);          // nažloutlý nádech obrazu (jen decentně, viz TickStorm)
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
	Dust = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Dust"));
	Dust->SetupAttachment(RootComponent);
	Dust->NumCustomDataFloats = 1;                           // průhlednost zrnka (M_StormDust)
	Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dust->SetCastShadow(false);
	Dust->bNeverDistanceCull = true;
	Dust->SetBoundsScale(1000.f);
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

void ALunarSkyFx::StartMeteors(int32 Count, float Duration, float BigChance)
{
	if (FMath::FRand() < BigChance) { StartBigMeteor(); }
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	const FVector Side = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
	for (int32 I = 0; I < FMath::Clamp(Count, 1, 40); ++I)
	{
		// místo dopadu 15-60 m od hráče po povrchu
		FVector T, Dir;
		for (int32 Try = 0; Try < 10; ++Try) // nedopadá do budov základny
		{
			T = FQuat(Up, FMath::FRandRange(0.f, 2.f * PI)).RotateVector(Side);
			const float Ang = FMath::FRandRange(1500.f, 6000.f) / FMath::Max(1.f, (Eye - C).Size());
			Dir = FQuat(FVector::CrossProduct(Up, T).GetSafeNormal(), Ang).RotateVector(Up);
			if (!Pl || !Pl->IsInBase(Pl->SurfacePoint(Dir))) { break; }
		}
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
		if (M.Size > 1.2f) // kámen z roje: větší výbuch, otřes, venku zraní
		{
			const FVector Gm = (M.To - Ctr).GetSafeNormal();
			LunarFx::Burst(GetWorld(), M.To + Gm * 150.f, MeteorGlow, 24);
			LunarFx::Burst(GetWorld(), M.To + Gm * 300.f, FLinearColor(0.3f, 0.29f, 0.28f), 22);
			LunarAudio::PlayAt(this, TEXT("SFX_Asteroid_Impact"), M.To, 1.f, 14000.f);
			const float D = FVector::Dist(Eye, M.To);
			ShakeT = FMath::Max(ShakeT, FMath::Clamp(1.f - D / 5000.f, 0.f, 1.f) * 1.3f);
			if (D < 700.f && Exposed(Eye))
			{
				if (AMyProjectCharacter* Ch = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0))) { Ch->Hurt(10.f + 55.f * (1.f - D / 700.f)); }
			}
			if (Shards.Num() >= 40 || FMath::FRand() < 0.4f) { Meteors.RemoveAt(I); continue; }
		}
		FShard S;
		const FVector Gu = (M.To - Ctr).GetSafeNormal();
		if (UStaticMesh* RockM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_MeteorShard.SM_MeteorShard"))) // styl QD: ohořelý kámen (vlastní textura), z něj svítící krystaly
		{
			S.C = NewObject<UStaticMeshComponent>(this); S.C->SetStaticMesh(RockM); S.C->SetupAttachment(RootComponent);
			S.C->SetCollisionEnabled(ECollisionEnabled::NoCollision); S.C->SetCastShadow(true); S.C->RegisterComponent();
			S.C->SetWorldLocationAndRotation(M.To - Gu * 4.f, (FRotationMatrix::MakeFromZ(Gu).ToQuat() * FQuat(FVector::UpVector, FMath::FRand() * 6.28f)).Rotator());
			if (UStaticMesh* CryM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_MeteorShardCrystal.SM_MeteorShardCrystal")))
			{
				UStaticMeshComponent* Cr = NewObject<UStaticMeshComponent>(this); Cr->SetStaticMesh(CryM); Cr->SetupAttachment(S.C);
				Cr->SetCollisionEnabled(ECollisionEnabled::NoCollision); Cr->SetCastShadow(false); Cr->RegisterComponent();
				LunarVisual::Tint(Cr, ShardCol, 6.f);
			}
			S.Spin = 0.f;   // kámen leží, netočí se
		}
		else
		{
			S.C = Part(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.35f, 0.35f, 0.6f), ShardCol, 6.f);
			S.C->SetWorldLocationAndRotation(M.To + Gu * 40.f, FRotationMatrix::MakeFromZ(Gu).Rotator());
			S.Spin = FMath::FRandRange(40.f, 90.f);
		}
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
			TArray<USceneComponent*> Kids; S.C->GetChildrenComponents(false, Kids); for (USceneComponent* K : Kids) { K->DestroyComponent(); }
			S.C->DestroyComponent();
			Shards.RemoveAt(I);
		}
	}
}

// ---------- velký meteorit ----------

FVector ALunarSkyFx::DebugBigAt() const { return BigRock ? BigRock->GetComponentLocation() : FVector::ZeroVector; }

void ALunarSkyFx::StartBigMeteor()
{
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C) || BigRock || Bigs.Num()) { return; } // tajemství je jen jedno
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	FVector T, Dir;
	for (int32 Try = 0; Try < 30; ++Try) // mimo plošinu se základnou a garáží
	{
		T = FQuat(Up, FMath::FRandRange(0.f, 2.f * PI)).RotateVector(FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal());
		const float Ang = (FMath::FRandRange(4000.f, 7000.f) + Try * 300.f) / FMath::Max(1.f, (Eye - C).Size());
		Dir = FQuat(FVector::CrossProduct(Up, T).GetSafeNormal(), Ang).RotateVector(Up);
		if (!Pl || !Pl->IsOnPad(Pl->SurfacePoint(Dir))) { break; }
	}
	FBig B;
	B.To = Pl ? Pl->SurfacePoint(Dir) : Eye + T * 5000.f;
	B.From = B.To + Dir * 26000.f + T * 12000.f;              // přilétá zdaleka a šikmo, je vidět celou cestu
	B.Rock = Part(TEXT("/Game/Art/Meshes/SM_Rock_01.SM_Rock_01"), FVector(5.f), FLinearColor(0.1f, 0.09f, 0.08f), 3.f);
	B.Tail = Part(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(2.2f, 2.2f, 42.f), MeteorGlow, 16.f);
	Bigs.Add(B);
	LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Incoming"), 1.f);
	if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("Na obloze hoří něco velkého... Padá to sem!")), 5.f); }
}

void ALunarSkyFx::TickBig(float Dt, const FVector& Eye, const FVector& Ctr)
{
	for (int32 I = Bigs.Num() - 1; I >= 0; --I)
	{
		FBig& B = Bigs[I];
		B.T += Dt;
		const float K = FMath::Square(FMath::Min(B.T / B.Fall, 1.f));
		const FVector P = FMath::Lerp(B.From, B.To, K);
		const FVector V = (B.To - B.From).GetSafeNormal();
		B.Rock->SetWorldLocationAndRotation(P, FRotator(B.T * 60.f, B.T * 40.f, 0.f));
		B.Tail->SetWorldLocationAndRotation(P - V * 2300.f, FRotationMatrix::MakeFromZ(V).Rotator());
		B.Puff -= Dt;
		if (B.Puff <= 0.f) { B.Puff = 0.12f; LunarFx::Burst(GetWorld(), P - V * 600.f, MeteorGlow, 3); } // jiskry za ním
		if (K < 1.f) { continue; }
		B.Rock->DestroyComponent(); B.Tail->DestroyComponent();
		LandBig(B.To, Ctr);
		Bigs.RemoveAt(I);
	}
	if (BigRock && !bSecretSeen && FVector::Dist(Eye, SecretAt) < 650.f)
	{
		bSecretSeen = true;
		if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("V puklině meteoritu něco je...")), 5.f); }
	}
}

void ALunarSkyFx::LandBig(const FVector& At, const FVector& Ctr)
{
	const FVector Gu = (At - Ctr).GetSafeNormal();
	for (int32 K = 0; K < 3; ++K) { LunarFx::Burst(GetWorld(), At + Gu * (100.f + 150.f * K), K == 1 ? FLinearColor(0.3f, 0.29f, 0.28f) : MeteorGlow, 20); }
	LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Impact"), 1.f);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_MeteorCracked.SM_MeteorCracked"));
	BigRock = NewObject<UStaticMeshComponent>(this);
	BigRock->SetStaticMesh(Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Rock_01.SM_Rock_01")));
	BigRock->SetupAttachment(RootComponent);
	BigRock->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromZX(Gu, FVector::CrossProduct(Gu, FMath::VRand())).Rotator());
	BigRock->SetWorldScale3D(FVector(Mesh ? 1.f : 4.f));
	BigRock->SetCollisionProfileName(TEXT("BlockAll"));
	BigRock->RegisterComponent();
	if (UMaterialInterface* Pal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/M_Palette.M_Palette"))) { if (Mesh) { BigRock->SetMaterial(0, Pal); } }
	auto Inside = [&](const TCHAR* M, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor* Col, float Glow) -> UStaticMeshComponent*
	{
		UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, M);
		if (!SM) { return nullptr; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(SM);
		C->SetupAttachment(BigRock);
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		if (Col) { LunarVisual::Tint(C, *Col, Glow); }
		return C;
	};
	// svítící krystaly v puklině (škvíra vede podél osy Y modelu)
	static const FVector Cry[5] = { { 0, -150, 40 }, { 10, -60, 20 }, { -10, 70, 30 }, { 0, 160, 50 }, { 5, 10, 120 } };
	for (int32 K = 0; K < 5; ++K) { Inside(TEXT("/Engine/BasicShapes/Cone.Cone"), Cry[K], FRotator(K * 11.f - 20.f, 0.f, K * 17.f - 30.f), FVector(0.25f, 0.25f, 0.5f + 0.15f * (K % 3)), &ShardCol, 8.f); }
	// tajemství: zelená houba SM_MeteorSecret, která vyrostla v puklině (bez ní tam jsou jen krystaly)
	if (Shroom) { Shroom->DestroyComponent(); }
	Shroom = Inside(TEXT("/Game/Art/Meshes/SM_MeteorSecret.SM_MeteorSecret"), FVector(0, 0, -10), FRotator(0, 90, 0), FVector(1.3f), nullptr, 0.f); // houba z Tools/make_mushroom_blender.py
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(BigRock);
	L->SetRelativeLocation(FVector(0, 0, 150));
	L->SetLightColor(ShardCol);
	L->SetIntensity(9000.f);
	L->SetAttenuationRadius(900.f);
	L->SetCastShadows(false);
	L->RegisterComponent();
	SecretAt = At + Gu * 80.f;
}

bool ALunarSkyFx::PickShroom(const FVector& PlayerPos)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Shroom || !Eco || FVector::Dist(PlayerPos, Shroom->GetComponentLocation()) > 450.f) { return false; }
	LunarFx::Burst(GetWorld(), Shroom->GetComponentLocation(), FLinearColor(0.3f, 1.6f, 0.4f), 8);
	Shroom->DestroyComponent(); Shroom = nullptr;
	const int32 N = FMath::Min(Eco->GetLevel(FName(TEXT("shrooms"))) + 1, 12);
	Eco->SetLevel(FName(TEXT("shrooms")), N);
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 1.6f);
	Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Sebral jsi houbu z meteoritu. Doma ji najdeš na poličce u NÁSTROJŮ (%d / 12)."), N)), 5.f);
	return true;
}

// ---------- prachová bouře ----------

void ALunarSkyFx::StartDustStorm(float Duration, float Intensity)
{
	StormLeft = FMath::Max(Duration, 1.f);
	StormPower = FMath::Clamp(Intensity, 0.2f, 2.f);
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	WindRef = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
	if (!Dust->GetStaticMesh())
	{
		Dust->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Dust->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_StormDust.M_StormDust")));
	}
	if (Motes.IsEmpty())
	{
		Motes.SetNum(SpeckCount + HazeCount);
		Dust->ClearInstances();
		for (int32 I = 0; I < Motes.Num(); ++I)
		{
			Motes[I].bHaze = I >= SpeckCount;
			PlaceMote(Motes[I], Eye, Up, C, WindRef, false);
			Dust->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
		}
	}
}

void ALunarSkyFx::StopDustStorm() { StormLeft = FMath::Min(StormLeft, 0.01f); }

void ALunarSkyFx::PlaceMote(FMote& M, const FVector& Eye, const FVector& Up, const FVector& Ctr, const FVector& Wind, bool bUpwind)
{
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	const FVector TX = (Wind - Up * FVector::DotProduct(Wind, Up)).GetSafeNormal(), TY = FVector::CrossProduct(Up, TX);
	const float A = FMath::FRandRange(0.f, 2.f * PI), R = StormRange * FMath::Sqrt(FMath::FRand());
	FVector Off = TX * R * FMath::Cos(A) + TY * R * FMath::Sin(A);
	if (bUpwind) { Off = TX * -FMath::FRandRange(StormRange * 0.6f, StormRange) + TY * FMath::FRandRange(-StormRange, StormRange); } // nové zrnko přiletí z návětrné strany
	const FVector Dir = (Eye + Off - Ctr).GetSafeNormal();
	const float Ground = static_cast<float>(Pl ? Pl->SurfaceRadius(Dir) : (Eye - Ctr).Size() - 90.0);
	if (M.bHaze)
	{
		M.Size = FMath::FRandRange(500.f, 1300.f);             // průměr chuchvalce v cm
		M.H = Ground + 400.f * FMath::Pow(FMath::FRand(), 2.f) - 100.f; // drží se u země, často napůl v ní (měkký okraj dělá materiál)
		M.Speed = FMath::FRandRange(0.15f, 0.3f);
		M.Op = FMath::FRandRange(0.5f, 1.f);
	}
	else
	{
		M.Size = FMath::FRandRange(120.f, 380.f);              // délka proužku prachu (protáhne se ve větru)
		M.H = Ground + 10.f + 700.f * FMath::Pow(FMath::FRand(), 2.2f); // nejvíc prachu je nízko u země
		M.Speed = FMath::FRandRange(0.7f, 1.3f);
		M.Op = FMath::FRandRange(0.4f, 1.f);
	}
	M.P = Ctr + Dir * M.H;
}

void ALunarSkyFx::TickStorm(float Dt)
{
	if (Motes.IsEmpty()) { return; }
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C)) { return; }
	StormT += Dt;
	StormLeft -= Dt;
	StormAlpha = FMath::FInterpConstantTo(StormAlpha, StormLeft > 0.f ? 1.f : 0.f, Dt, 1.f / 3.f); // 3 s náběh i doznění
	// vítr v nárazech: síla se vlní, směr se pomalu stáčí
	const float Gust = FMath::Max(0.15f, StormPower * (0.55f + 0.45f * FMath::Sin(StormT * 0.9f + 2.f * FMath::Sin(StormT * 0.31f))));
	const FVector Wind = FQuat(Up, 0.35f * FMath::Sin(StormT * 0.13f)).RotateVector(WindRef);
	// hráč v základně nebo v garáži: bouře venku jen šumí, dovnitř nefouká (zrnka i nažloutlý obraz zmizí)
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	const FVector GaragePos = Pl ? Pl->PoleTop() + LunarBase::Garage : FVector(1e9);
	const bool bInside = Pl && (Pl->IsInBase(Eye) || FVector::DistSquared(Eye, GaragePos) < FMath::Square(1100.f));
	Indoor = FMath::FInterpConstantTo(Indoor, bInside ? 1.f : 0.f, Dt, 2.f);
	for (int32 I = 0; I < Motes.Num(); ++I)
	{
		FMote& M = Motes[I];
		const FVector N = (M.P - C).GetSafeNormal();
		const FVector W = (Wind - N * FVector::DotProduct(Wind, N)).GetSafeNormal();
		M.P = C + (M.P + W * (300.f + 1500.f * Gust) * M.Speed * Dt - C).GetSafeNormal() * M.H;
		if (FVector::DistSquared(M.P, Eye) > FMath::Square(StormRange)) { PlaceMote(M, Eye, Up, C, Wind, true); }
		FTransform X;
		float Op;
		if (M.bHaze)
		{
			X = FTransform(FQuat::Identity, M.P, FVector(M.Size / 100.f));
			Op = M.Op * StormAlpha * (0.45f + 0.55f * FMath::Min(Gust, 1.2f)) * 0.38f;
		}
		else
		{
			const float Th = 2.2f + M.Size * 0.012f;                       // drobná zrnka, ne "párky"
			X = FTransform(FRotationMatrix::MakeFromZ(W).ToQuat(), M.P, FVector(Th / 100.f, Th / 100.f, M.Size * (0.18f + 0.22f * Gust) / 100.f));
			Op = M.Op * StormAlpha * (0.35f + 0.65f * Gust);
		}
		if (Pl && (Pl->IsInBase(M.P) || FVector::DistSquared(M.P, GaragePos) < FMath::Square(1300.f))) { Op = 0.f; } // v budovách se nepráší
		Dust->UpdateInstanceTransform(I, X, true, false, true);
		Dust->SetCustomDataValue(I, 0, Op * (1.f - Indoor), false);
	}
	Dust->MarkRenderStateDirty();
	// nažloutlý obraz: jen decentně (nejvýš asi třetina cesty k pískové barvě)
	if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (UCameraComponent* Cam = P->FindComponentByClass<UCameraComponent>())
		{
			const float K = 0.3f * StormAlpha * (0.7f + 0.3f * FMath::Min(Gust, 1.f)) * (1.f - Indoor);
			Cam->PostProcessSettings.bOverride_SceneColorTint = K > 0.001f;
			Cam->PostProcessSettings.SceneColorTint = FMath::Lerp(FLinearColor::White, StormTint, K);
		}
	}
	if (StormLeft <= 0.f && StormAlpha <= 0.f) { Motes.Reset(); Dust->ClearInstances(); }
}

void ALunarSkyFx::Tick(float Dt)
{
	Super::Tick(Dt);
	TickStars(Dt);
	TickMeteors(Dt);
	TickStorm(Dt);
	TickRoj(Dt);
	FVector Eye, Up, C;
	if (PlayerFrame(Eye, Up, C)) { TickBig(Dt, Eye, C); }
}

// ---------- METEORICKÝ ROJ ----------

bool ALunarSkyFx::Exposed(const FVector& Eye) const
{
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (Pl && (Pl->IsInBase(Eye) || FVector::DistSquared(Eye, Pl->PoleTop() + LunarBase::Garage) < FMath::Square(1100.f))) { return false; }
	return ALunarHideSpot::Occupied(GetWorld()) == nullptr;
}

void ALunarSkyFx::AddRock(const FVector& To, const FVector& Up, float Size)
{
	FMeteor M;
	M.To = To; M.Size = Size;
	M.From = To + Up * 16000.f + RojSide * 7000.f;   // strmě, všechny ze stejné strany oblohy
	M.Fall = FMath::FRandRange(1.5f, 2.1f);
	M.Rock = Part(TEXT("/Game/Art/Meshes/SM_Rock_01.SM_Rock_01"), FVector(Size), FLinearColor(0.12f, 0.11f, 0.1f), 2.f);
	M.Tail = Part(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0.35f * Size, 0.35f * Size, 9.f * Size), MeteorGlow, 14.f);
	M.Rock->SetVisibility(false); M.Tail->SetVisibility(false);
	Meteors.Add(M);
}

void ALunarSkyFx::StartRoj(float Warn)
{
	FVector Eye, Up, C;
	if (!PlayerFrame(Eye, Up, C) || IsRojOn()) { return; }
	RojWarn = FMath::Max(Warn, 0.1f); RojLeft = 0.f; RojSpawn = 0.f; RojBase = 2.f;
	RojSide = FVector::CrossProduct(Up, FMath::VRand()).GetSafeNormal();
	LunarAudio::Play2D(this, TEXT("SFX_Siren"), 0.9f);
	if (ULunarEconomySubsystem* E = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		E->ShowMessage(FText::FromString(FString::Printf(TEXT("SYSTÉM STANICE: METEORICKÝ ROJ ZA %.0f s. Zalez do základny, do garáže nebo do úkrytu [E]."), RojWarn)), 8.f);
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: roj warn %.0f"), RojWarn);
}

void ALunarSkyFx::TickRoj(float Dt)
{
	UWorld* W = GetWorld();
	APlayerController* PC = W->GetFirstPlayerController();
	if (ShakeT > 0.f && PC) // otřes: náhodné cuknutí pohledu, v průměru nikam neujede
	{
		PC->AddPitchInput(FMath::FRandRange(-1.f, 1.f) * ShakeT * 0.5f); PC->AddYawInput(FMath::FRandRange(-1.f, 1.f) * ShakeT * 0.5f);
		ShakeT -= Dt * 1.6f;
	}
	FVector Eye, Up, C;
	ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
	if (!E || !Pl || !PlayerFrame(Eye, Up, C)) { return; }
	auto Say = [&](const TCHAR* T, float Sec) { E->ShowMessage(FText::FromString(T), Sec); };
	if (!IsRojOn()) // jednou za 18-30 minut hry od 2. dne (v noci se ptá režie hororu)
	{
		const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
		if (!DN || E->IsMenuOpen() || ALunarDayOne::IsActive(W) || DN->GetDay() < 2 || (RojIn -= Dt) > 0.f) { return; }
		RojIn = FMath::FRandRange(1100.f, 1800.f);
		if (!DN->IsDark() || ALunarDread::Ask(W, EDread::Major, TEXT("meteoricky roj"))) { StartRoj(); }
		return;
	}
	if (RojWarn > 0.f)
	{
		const float Was = RojWarn; RojWarn -= Dt;
		if (Was > 15.f && RojWarn <= 15.f) { Say(TEXT("SYSTÉM STANICE: ROJ ZA 15 s."), 4.f); LunarAudio::Play2D(this, TEXT("SFX_Siren"), 0.6f, 1.2f); }
		if (RojWarn <= 0.f)
		{
			RojLeft = 70.f;
			Say(TEXT("ROJ! Nevylézej, dokud to neutichne."), 5.f);
			LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Incoming"), 1.f, 0.8f);
		}
		return;
	}
	RojLeft -= Dt; RojHunt -= Dt;
	const bool bOut = Exposed(Eye);
	RojSpawn += (0.5f + 1.3f * FMath::Sin(PI * FMath::Clamp(1.f - RojLeft / 70.f, 0.f, 1.f))) * Dt;   // zesílí a zase utichne
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	while (RojSpawn >= 1.f)
	{
		RojSpawn -= 1.f;
		const bool bHunt = bOut && RojHunt <= 0.f && FMath::FRand() < 0.5f;   // venku občas (nejvýš po 3,5 s) kámen padne skoro na tebe, s předstihem podle běhu
		if (bHunt) { RojHunt = 3.5f; }
		const FVector Ref = bHunt && Me ? Eye + Me->GetVelocity() * 1.6f : Eye;
		const FVector Tan = FQuat(Up, FMath::FRandRange(0.f, 2.f * PI)).RotateVector(FVector::CrossProduct(Up, RojSide).GetSafeNormal());
		const FVector Dir = (Ref + Tan * (bHunt ? FMath::FRandRange(350.f, 1500.f) : FMath::FRandRange(1200.f, 11000.f)) - C).GetSafeNormal();
		const FVector To = Pl->SurfacePoint(Dir);
		if (Pl->IsInBase(To)) { continue; }
		AddRock(To, Dir, bHunt ? FMath::FRandRange(1.8f, 2.6f) : FMath::FRandRange(1.4f, 3.2f));
	}
	if (!bOut && (RojBase -= Dt) <= 0.f) // v úkrytu / základně: tlumené dopady, otřesy, bliká světlo
	{
		RojBase = FMath::FRandRange(2.5f, 5.f);
		LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Impact"), 0.45f, 0.6f);
		ShakeT = FMath::Max(ShakeT, 0.35f);
		if (FMath::FRand() < 0.35f) { if (ALunarAmbience* A = ALunarAmbience::Get(W)) { A->TestFlicker(); } }
	}
	if (RojLeft <= 0.f)
	{
		RojLeft = 0.f;
		Say(TEXT("SYSTÉM STANICE: Roj přešel. Venku leží úlomky meteoritů, jsou cenné."), 7.f);
		UE_LOG(LogTemp, Display, TEXT("Lunar: roj end shards=%d"), Shards.Num());
	}
}

static FAutoConsoleCommandWithWorldAndArgs GRojCmd(TEXT("lunar.roj"), TEXT("lunar.roj [varovani s] - meteoricky roj"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (ALunarSkyFx* F = ALunarSkyFx::Get(W)) { F->StartRoj(A.Num() ? FCString::Atof(*A[0]) : 40.f); }
	}));

// lunar.rojtest: hráč venku na plošině, roj bez varování, snímky a životy; pak v úkrytu
static FAutoConsoleCommandWithWorld GRojTest(TEXT("lunar.rojtest"), TEXT("Meteor swarm test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ALunarSkyFx* F = ALunarSkyFx::Get(W);
			if (!C || !P || !F) { return; }
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/roj_%02d_%s.png"), N, Nm), true, false); };
			if (N == 2) { C->SetActorLocationAndRotation(P->PoleTop() + FVector(0, 3600, 100), FRotator(0, 90, 0)); C->GetCharacterMovement()->Velocity = FVector::ZeroVector; C->PlanetLookDown(-18.f); }
			if (N == 3) { F->StartRoj(2.f); }
			if (N == 8 || N == 11 || N == 14) { Shot(TEXT("sky")); UE_LOG(LogTemp, Display, TEXT("Lunar: rojtest air=%d shards=%d hp=%.0f pend=%.0f"), F->DebugMeteors(), F->DebugShards(), C->HP, C->HPPending); }
			if (N == 16) { if (ALunarHideSpot* Hs = ALunarHideSpot::Nearest(W, C->GetActorLocation(), 1e7f)) { Hs->Enter(C); } }
			if (N == 20) { Shot(TEXT("hidden")); UE_LOG(LogTemp, Display, TEXT("Lunar: rojtest hidden hp=%.0f"), C->HP); }
			if (N == 22) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 3.f);
	}));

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
			ALunarSkyFx* F = ALunarSkyFx::Get(W);
			if (Step == 330) { C->PlanetLookDown(4.f); D->TriggerEvent(ELunarEvent::SolarStorm); }
			if (Step == 400 || Step == 440) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest storm alpha=%.2f"), F->DebugStormAlpha()); Shot(); }
			if (Step == 450) { F->StopDustStorm(); F->StartBigMeteor(); C->PlanetLookDown(-20.f); }
			if (Step == 480) { Shot(); }
			if (Step == 560 && F->DebugBigLanded()) // hráč se postaví 9 m od rozlomeného meteoritu a dívá se na něj
			{
				const FVector At = F->DebugBigAt(), Up = (At - P->Center()).GetSafeNormal();
				const FVector Out = (At - P->PoleTop() - Up * FVector::DotProduct(At - P->PoleTop(), Up)).GetSafeNormal(); // od základny ven
				const FVector Stand = P->SurfacePoint((At + Out * 700.f - P->Center()).GetSafeNormal()) + Up * 100.f;
				const FVector Look = (At - Stand).GetSafeNormal2D();
				C->SetActorLocationAndRotation(Stand, FRotator(0.f, Look.Rotation().Yaw, 0.f));
				C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
				C->PlanetLookDown(3.f);
			}
			if (Step == 580) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest big landed=%d"), F->DebugBigLanded()); Shot(); }
			if (Step == 600) { UE_LOG(LogTemp, Display, TEXT("Lunar: skytest done")); if (!GIsEditor) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } W->GetTimerManager().ClearTimer(H); }
		}), 0.1f, true);
	}));
