#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DayNightDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "MyProjectCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	constexpr float MyMod = 400.f, MyLen = 40 * MyMod, MyMid = MyLen * 0.5f, MyShift = 4 * MyMod, MyHalfW = 160.f, MyH = 290.f;
	constexpr float MyGoal = 20000.f;   // cm chůze do konce (plus čas: stání na místě skončí za 10 minut)
	const FName MyShrooms(TEXT("shrooms"));
	float MySmooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
}

ALunarMycelium::ALunarMycelium()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarMycelium* ALunarMycelium::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarMycelium>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarMycelium>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarMycelium::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	if (InPlanet) { Base = InPlanet->PoleTop() + FVector(0.0, 0.0, 60000.0); SetActorLocation(Base); } // 600 m nad pólem: odsud není vidět nic
}

float ALunarMycelium::WalkMul(const UWorld* W)
{
	const ALunarMycelium* M = Get(W);
	return M && M->Stage == 2 ? 0.45f : 1.f;
}

float ALunarMycelium::Progress() const { return FMath::Clamp(Walked / MyGoal + Time / 600.f, 0.f, 1.f); }

FVector ALunarMycelium::ShelfAt() const
{
	for (const ALunarStation* St : TActorRange<ALunarStation>(GetWorld())) { if (St->Kind == 3) { return St->ShelfAt(); } }
	return FVector::ZeroVector;
}

bool ALunarMycelium::Ready() const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	return Stage == 0 && Eco && DN && DN->IsNight() && Eco->GetLevel(MyShrooms) >= 5;
}

bool ALunarMycelium::TryTaste(const FVector& PlayerPos)
{
	if (!Ready() || FVector::Dist(PlayerPos, ShelfAt()) > 300.f) { return false; }
	Begin();
	return true;
}

void ALunarMycelium::Begin()
{
	Stage = 1; StageT = 0.f;
	LunarAudio::Play2D(this, TEXT("SFX_Amb_Whisper"), 1.f, 0.8f);
	LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.5f, 0.6f);
}

UStaticMeshComponent* ALunarMycelium::Box(const FVector& Loc, const FVector& Size, UMaterialInstanceDynamic* M)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Loc); C->SetRelativeScale3D(Size / 100.f);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCastShadow(true);                       // uzavřená krabice: slunce ani obloha dovnitř nesmí
	C->RegisterComponent();
	if (M) { C->SetMaterial(0, M); }
	return C;
}

void ALunarMycelium::BuildCorridor()
{
	if (Walls.Num()) { return; }
	auto Mat = [&](const FLinearColor& Col, float Glow) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(LunarVisual::Solid(), this); M->SetVectorParameterValue(TEXT("Color"), Col); M->SetScalarParameterValue(TEXT("Glow"), Glow); return M; };
	WallMat = Mat(FLinearColor(0.62f, 0.55f, 0.3f), 0.f);
	FloorMat = Mat(FLinearColor(0.33f, 0.28f, 0.16f), 0.f);
	PanelMat = Mat(FLinearColor(1.f, 0.95f, 0.8f), 3.f);
	UMaterialInstanceDynamic* DoorMat = Mat(FLinearColor(0.2f, 0.14f, 0.08f), 0.f);
	UMaterialInstanceDynamic* PaperMat = Mat(FLinearColor(0.75f, 0.72f, 0.6f), 0.f);
	Walls.Add(Box(FVector(MyMid, 0, -10), FVector(MyLen, 2 * MyHalfW + 40, 20), FloorMat));
	Walls.Add(Box(FVector(MyMid, 0, MyH + 10), FVector(MyLen, 2 * MyHalfW + 40, 20), WallMat));
	Walls.Add(Box(FVector(MyMid, -MyHalfW - 10, MyH * 0.5f), FVector(MyLen, 20, MyH + 40), WallMat));
	Walls.Add(Box(FVector(MyMid, MyHalfW + 10, MyH * 0.5f), FVector(MyLen, 20, MyH + 40), WallMat));
	UMaterialInstanceDynamic* BandMat = Mat(FLinearColor(0.22f, 0.17f, 0.09f), 0.f);
	for (const float Y : { -MyHalfW + 1.f, MyHalfW - 1.f }) { Box(FVector(MyMid, Y, 45), FVector(MyLen, 4, 90), BandMat)->SetCollisionEnabled(ECollisionEnabled::NoCollision); Box(FVector(MyMid, Y, 92), FVector(MyLen, 6, 5), DoorMat)->SetCollisionEnabled(ECollisionEnabled::NoCollision); } // tmavý obklad a lišta
	for (const float X : { -10.f, MyLen + 10.f }) { Box(FVector(X, 0, MyH * 0.5f), FVector(20, 2 * MyHalfW + 40, MyH + 40), WallMat); } // konce (ve tmě, sem nikdo nedojde)
	UStaticMesh* Shroom = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_MeteorSecret.SM_MeteorSecret"));
	const float ShH = Shroom ? FMath::Max(1.f, static_cast<float>(Shroom->GetBounds().BoxExtent.Z) * 2.f) : 1.f;
	// moduly 4 m: vzor se opakuje po 4 modulech (posun chodby o MyShift je neviditelný)
	for (int32 K = 0; K < 40; ++K)
	{
		const float X = MyMod * (K + 0.5f);
		UStaticMeshComponent* P = Box(FVector(X, 0, MyH - 2), FVector(120, 60, 4), PanelMat); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); P->SetCastShadow(false);
		if (K % 4 == 0 || K % 4 == 2) { const float Y = K % 4 == 0 ? -MyHalfW + 2 : MyHalfW - 2; Box(FVector(X + 60, Y, 105), FVector(100, 8, 210), DoorMat)->SetCollisionEnabled(ECollisionEnabled::NoCollision); } // zavřené dveře, žádné nejdou otevřít
		if (K % 4 == 1) { Box(FVector(X, -MyHalfW + 2, 160), FVector(60, 4, 84), PaperMat)->SetCollisionEnabled(ECollisionEnabled::NoCollision); } // prázdný plakát
		if (K % 4 == 3 && Shroom) // houby prorůstají zdí a stropem (zapínají se postupně)
		{
			const FVector At[3] = { FVector(X - 80, -MyHalfW + 8, 0), FVector(X + 40, MyHalfW - 8, 0), FVector(X + 120, -MyHalfW + 10, MyH - 30) };
			const float Hs[3] = { 45.f, 70.f, 30.f };
			for (int32 J = 0; J < 3; ++J)
			{
				UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
				M->SetStaticMesh(Shroom); M->SetupAttachment(RootComponent);
				M->SetRelativeLocationAndRotation(At[J], FRotator(J == 2 ? 180.f : 0.f, 37.f * K + 90.f * J, 0.f));
				M->SetRelativeScale3D(FVector(Hs[J] / ShH)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
				M->SetVisibility(false); M->RegisterComponent();
				Growths.Add(M);
			}
		}
		if (K >= 12 && K < 28 && K % 2 == 0) // světla jen kolem středu, konce chodby tonou ve tmě
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent); L->SetRelativeLocation(FVector(X, 0, MyH - 40));
			L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(10.f); L->SetAttenuationRadius(520.f); L->SetCastShadows(false);
			L->SetLightColor(FLinearColor(1.f, 0.93f, 0.75f)); L->RegisterComponent();
			Lights.Add(L);
		}
	}
	Bell = NewObject<UStaticMeshComponent>(this);
	Bell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Bell_Stand.SM_Bell_Stand")));
	Bell->SetupAttachment(RootComponent); Bell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (const UStaticMesh* BM = Bell->GetStaticMesh()) { Bell->SetRelativeScale3D(FVector(270.f / FMath::Max(1.f, static_cast<float>(BM->GetBounds().BoxExtent.Z) * 2.f))); }
	Bell->SetVisibility(false); Bell->RegisterComponent();
	BellLight = NewObject<UPointLightComponent>(this); // slabé rudé světlo před ním, ať je vidět jeho obrys
	BellLight->SetupAttachment(RootComponent); BellLight->SetIntensityUnits(ELightUnits::Candelas); BellLight->SetIntensity(0.f); BellLight->SetAttenuationRadius(600.f);
	BellLight->SetLightColor(FLinearColor(1.f, 0.1f, 0.05f)); BellLight->SetCastShadows(false); BellLight->RegisterComponent();
	Buzz = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Amb_Fluoro_Loop"), 0.8f, 0.f);
	Void = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Void_Loop"), 0.7f, 0.f);
}

void ALunarMycelium::Tick(float Dt)
{
	Super::Tick(Dt);
	StageT += Dt;
	if (Stage == 0) // nápověda: vitrína v noci šeptá
	{
		WhisperT -= Dt;
		const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
		if (WhisperT <= 0.f && Me && Ready() && FVector::Dist(Me->GetActorLocation(), ShelfAt()) < 1800.f) { LunarAudio::PlayAt(this, TEXT("SFX_Amb_Whisper"), ShelfAt(), 0.7f, 1800.f); WhisperT = FMath::FRandRange(9.f, 16.f); }
		return;
	}
	if (Stage == 1 && StageT > 3.f) // probuzení v chodbě
	{
		BuildCorridor();
		if (ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			if (AMyProjectCharacter* Mc = Cast<AMyProjectCharacter>(Me); Mc && Mc->IsDriving()) { Mc->LeaveVehicle(GetWorld()->GetSubsystem<ULunarEconomySubsystem>()); }   // houby ve vozidle: auto zůstane venku, do chodby jen hráč
			Me->SetActorLocationAndRotation(Base + FVector(MyMid - 600.f, 0, 100), FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
			Me->GetCharacterMovement()->Velocity = FVector::ZeroVector;
			if (AController* C = Me->GetController()) { C->SetControlRotation(FRotator::ZeroRotator); }
		}
		LastX = MyMid - 600.f; Walked = 0.f; Time = 0.f;
		Stage = 2; StageT = 0.f; WhisperT = 10.f;
		LunarAudio::SetOn(Buzz, true);
	}
	if (Stage == 2) { TickCorridor(Dt); }
	if (Stage == 3 && StageT > 2.5f)
	{
		Stage = 4; EndStart = FPlatformTime::Seconds();
		ALunarHUD::Achieve(4);
		LunarAudio::SetOn(Buzz, false);
		if (!bTestNoEnd) { UGameplayStatics::SetGamePaused(GetWorld(), true); }
	}
}

void ALunarMycelium::TickCorridor(float Dt)
{
	Time += Dt;
	ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Me) { return; }
	// nekonečno: hráč zůstává kolem středu chodby, chodba se pod ním neviditelně přesune o 4 moduly
	FVector Rel = Me->GetActorLocation() - Base;
	Walked += FMath::Abs(Rel.X - LastX);
	if (Rel.X > MyMid + MyShift * 0.5f || Rel.X < MyMid - MyShift * 0.5f || Rel.Z < -300.f)
	{
		const float D = Rel.Z < -300.f ? MyMid - Rel.X : (Rel.X > MyMid ? -MyShift : MyShift);
		Rel.X += D; if (Rel.Z < -300.f) { Rel = FVector(MyMid, 0, 100); }
		Me->SetActorLocation(Base + Rel, false, nullptr, ETeleportType::TeleportPhysics);
	}
	LastX = Rel.X;
	const float P = Progress();
	// blikání, rudnutí, umírání světel
	if (Flick > 0.f) { Flick -= Dt; }
	else if (P > 0.15f && FMath::FRand() < (0.01f + 0.08f * P) * Dt * 60.f) { Flick = FMath::FRandRange(0.06f, 0.1f + 0.4f * P); LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.15f, 2.2f); }
	const float Live = (Flick > 0.f ? 0.12f : 1.f) * (1.f - MySmooth(0.85f, 1.f, P));
	const FLinearColor Lc = FMath::Lerp(FLinearColor(1.f, 0.93f, 0.75f), FLinearColor(1.f, 0.08f, 0.04f), MySmooth(0.6f, 0.75f, P));
	for (UPointLightComponent* L : Lights) { L->SetIntensity(10.f * Live); L->SetLightColor(Lc); }
	PanelMat->SetVectorParameterValue(TEXT("Color"), Lc); PanelMat->SetScalarParameterValue(TEXT("Glow"), 3.f * Live);
	const FLinearColor Wc = P < 0.5f ? FMath::Lerp(FLinearColor(0.62f, 0.55f, 0.3f), FLinearColor(0.38f, 0.44f, 0.24f), P * 2.f) : FMath::Lerp(FLinearColor(0.38f, 0.44f, 0.24f), FLinearColor(0.1f, 0.09f, 0.07f), (P - 0.5f) * 2.f);
	WallMat->SetVectorParameterValue(TEXT("Color"), Wc);
	FloorMat->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.33f, 0.28f, 0.16f), FLinearColor(0.5f, 0.46f, 0.38f), MySmooth(0.8f, 0.95f, P))); // koberec zapadá prachem
	// dýchající stěny
	const float Br = P > 0.4f ? (P - 0.4f) * 25.f * (0.5f + 0.5f * FMath::Sin(Time * 1.3f)) : 0.f;
	Walls[2]->SetRelativeLocation(FVector(MyMid, -MyHalfW - 10 + Br, MyH * 0.5f));
	Walls[3]->SetRelativeLocation(FVector(MyMid, MyHalfW + 10 - Br, MyH * 0.5f));
	for (int32 I = 0; I < Growths.Num(); ++I) { Growths[I]->SetVisibility(P > 0.3f + 0.05f * (I % 3) + 0.04f * (I / 3 % 4)); }
	// Bellwether stojí vždy před tebou a pomalu se přibližuje
	if (Bell)
	{
		Bell->SetVisibility(P > 0.7f && Flick <= 0.f);
		Bell->SetRelativeLocationAndRotation(FVector(Rel.X + FMath::Lerp(2600.f, 900.f, MySmooth(0.7f, 1.f, P)), 0, 0), FRotator(0.f, 180.f, 0.f));
		BellLight->SetRelativeLocation(Bell->GetRelativeLocation() + FVector(-220.f, 0, 220.f));
		BellLight->SetIntensity(Bell->IsVisible() ? 3.f : 0.f);
	}
	if (Buzz) { Buzz->AdjustVolume(0.1f, FMath::Max(Live, 0.001f)); }
	if (P > 0.7f && Void) { if (!Void->IsPlaying()) { Void->FadeIn(3.f); } Void->AdjustVolume(0.2f, FMath::Max((P - 0.7f) / 0.3f, 0.001f)); }
	WhisperT -= Dt;
	if (P > 0.45f && WhisperT <= 0.f) // šepot za zády
	{
		LunarAudio::PlayAt(this, TEXT("SFX_Amb_Whisper"), Me->GetActorLocation() - FVector(FMath::FRandRange(300.f, 800.f), FMath::FRandRange(-120.f, 120.f), 0), 1.f, 3000.f);
		WhisperT = FMath::FRandRange(5.f, 12.f) * (1.3f - P);
	}
	if (P >= 1.f) { Stage = 3; StageT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_BellNear"), 1.f, 0.8f); if (Void) { Void->Stop(); } }
}

bool ALunarMycelium::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || Stage == 0) { return false; }
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	if (Stage == 1) // houba zabírá: zelená mlha, roztřesený šum, nakonec tma
	{
		const float A = FMath::Clamp(StageT / 3.f, 0.f, 1.f);
		H->DrawRect(FLinearColor(0.1f, 0.45f, 0.15f, 0.55f * A), 0, 0, SX, SY);
		for (int32 I = 0; I < static_cast<int32>(300 * A); ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(0.2f * G, G, 0.3f * G, 0.15f), FMath::FRand() * SX, FMath::FRand() * SY, (2 + 12 * FMath::FRand()) * S, 2.f * S); }
		if (StageT > 2.4f) { H->DrawRect(FLinearColor(0, 0, 0, FMath::Clamp((StageT - 2.4f) / 0.6f, 0.f, 1.f)), 0, 0, SX, SY); }
		return false;
	}
	if (Stage == 2)
	{
		const float P = Progress();
		H->DrawRect(FLinearColor(0.15f, 0.4f, 0.1f, 0.05f + 0.1f * P), 0, 0, SX, SY);
		for (int32 K = 0; K < 6; ++K) { const float E = (0.04f + 0.02f * K) * SX; const FLinearColor V(0, 0, 0, 0.12f); H->DrawRect(V, 0, 0, E, SY); H->DrawRect(V, SX - E, 0, E, SY); } // vinětace
		if (P > 0.85f) { H->DrawRect(FLinearColor(0, 0, 0, (P - 0.85f) / 0.15f * 0.7f), 0, 0, SX, SY); }
		if (StageT < 2.f) { H->DrawRect(FLinearColor(0, 0, 0, 1.f - StageT / 2.f), 0, 0, SX, SY); }
		return true; // v chodbě žádné rozhraní: jen ty a chodba
	}
	H->DrawRect(FLinearColor(0.f, 0.012f, 0.006f), 0, 0, SX, SY);
	if (Stage == 3) { return true; }
	const float Tm = static_cast<float>(FPlatformTime::Seconds() - EndStart);
	for (int32 I = 0; I < 220; ++I) // výtrusy stoupají
	{
		const float Fx = FMath::Frac(FMath::Sin(I * 12.9898f) * 43758.5453f), Sp = 0.02f + 0.04f * FMath::Frac(FMath::Sin(I * 78.233f) * 12345.678f);
		const float Y = SY * (1.f - FMath::Frac(Fx * 7.f + Tm * Sp)), X = SX * Fx + 14.f * S * FMath::Sin(Tm * 0.7f + I);
		const float Sz = (1.f + 2.f * Sp * 25.f) * S;
		H->DrawRect(FLinearColor(0.35f, 0.9f, 0.45f, 0.25f + 6.f * Sp), X, Y, Sz, Sz);
	}
	for (int32 K = 0; K < 26; ++K) // podhoubí roste zespodu
	{
		float X = SX * (K + 0.5f) / 26.f, Y = SY;
		const int32 Seg = FMath::Min(6, static_cast<int32>(Tm * 1.2f));
		for (int32 J = 0; J < Seg; ++J)
		{
			const float Nx = X + 18.f * S * FMath::Sin(K * 3.1f + J * 1.7f), Ny = Y - 22.f * S;
			H->DrawLine(X, Y, Nx, Ny, FLinearColor(0.25f, 0.6f, 0.3f, 0.5f - J * 0.03f), 1.5f * S);
			X = Nx; Y = Ny;
		}
	}
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ALunarBellwether::FDossier D{ TEXT("ZÁZNAM Č. 03  /  MYCELIUM"), TEXT("STAV: ROZPUŠTĚN"), TEXT("ROZPUŠTĚN"), TEXT("Ochutnal jsi, co rostlo mezi hvězdami."),
		TEXT("Chodba nikam nevede."), TEXT("Ty už taky ne."), FString::Printf(TEXT("UŠLO %d M    HUB %d / 12    PODHOUBÍ ROSTE DÁL"), static_cast<int32>(Walked / 100.f), Eco ? Eco->GetLevel(MyShrooms) : 0) };
	if (ALunarBellwether::DrawDossier(H, SX, SY, Tm, D) && !bTestNoEnd)
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true))); // bez uložení
	}
	return true;
}

// lunar.myceltest [shot]: 5 hub ve vitríně (podmínka), ochutnání, probuzení v chodbě, chůze (nekonečný posun),
// snímky na začátku / s houbami / rudá světla a Bellwether / umírání, pak konec ROZPUŠTĚN (bez pauzy).
static FAutoConsoleCommandWithWorldAndArgs GMycelTest(TEXT("lunar.myceltest"), TEXT("Headless test of the MYCELIUM ending"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, H2, Hs;
		static int32 N = 0;
		static bool bShot = false;
		static TWeakObjectPtr<ACameraActor> Cam;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			ALunarMycelium* My = ALunarMycelium::Get(W);
			APlayerController* PC = W->GetFirstPlayerController();
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!My || !Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: myceltest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, My, PC, Me, Eco]()
			{
				++N;
				auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/mycel_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.5f, false); } };
				auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: myceltest t=%d %s stage=%d ready=%d walked=%.0f p=%.2f relx=%.0f relz=%.0f"), N, What, My->GetStage(), My->Ready(), My->Walked, My->Progress(), Me->GetActorLocation().X - My->GetActorLocation().X, Me->GetActorLocation().Z - My->GetActorLocation().Z); };
				auto View = [&]() { if (!Cam.IsValid()) { Cam = W->SpawnActor<ACameraActor>(Me->GetActorLocation(), FRotator::ZeroRotator); } Cam->SetActorLocationAndRotation(Me->GetActorLocation() + FVector(0, 0, 60), FRotator(-7.f, 5.f, 0.f)); PC->SetViewTargetWithBlend(Cam.Get(), 0.f); Me->SetActorHiddenInGame(true); }; // ruce a nástroj by zakryly kameru
				if (N == 1) { Eco->SetLevel(FName(TEXT("shrooms")), 5); My->bTestNoEnd = true; Log(TEXT("shrooms5")); }
				if (N == 2) { My->Begin(); Log(TEXT("taste")); }
				if (N == 3) { Snap(TEXT("fade")); Log(TEXT("fade")); }
				if (N == 6) { View(); Log(TEXT("woke")); Snap(TEXT("start")); }
				if (N >= 7 && N <= 10) { Me->SetActorLocation(Me->GetActorLocation() + FVector(700, 0, 0)); Log(TEXT("walk")); } // posun: relx musí zůstat kolem středu
				if (N == 11) { My->Walked = 7500.f; View(); Log(TEXT("growths")); Snap(TEXT("growths")); }
				if (N == 13) { My->Walked = 12000.f; View(); Log(TEXT("breath")); Snap(TEXT("breath")); }
				if (N == 15) { My->Walked = 16500.f; View(); Log(TEXT("red")); Snap(TEXT("red")); }
				if (N == 17) { My->Walked = 18500.f; View(); Log(TEXT("dying")); Snap(TEXT("dying")); }
				if (N == 19) { My->Walked = 20000.f; Log(TEXT("end")); }
				if (N == 23) { Log(TEXT("ending")); }
				if (N == 34) { Log(TEXT("dossier")); Snap(TEXT("dossier")); }
				if (N == 36) { if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H2); } }
			}), 1.f, true);
		}), 4.f, false);
	}));
