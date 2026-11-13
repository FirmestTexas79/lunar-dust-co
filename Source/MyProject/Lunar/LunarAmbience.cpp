#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarAudio.h"
#include "MyProjectCharacter.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DayNightDirector.h"
#include "Components/AudioComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Lunar/LunarSettings.h"
#include "MyProjectCharacter.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Lunar/LunarVisual.h"
#include "Misc/App.h"
#include "TimerManager.h"

ALunarAmbience::ALunarAmbience()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarAmbience* ALunarAmbience::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarAmbience>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarAmbience>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarAmbience::Init(ALunarPlanet* InPlanet)
{
	if (InPlanet) // značky kolem kráteru ticha: kruh tmavých balvanů a tři sloupky s mrtvými rudými lampami
	{
		const FVector Dc = SilenceDir(), T1 = FVector::CrossProduct(Dc, FVector::UpVector).GetSafeNormal(), T2 = FVector::CrossProduct(Dc, T1);
		const double Ang = 1600.0 / InPlanet->Radius;
		for (int32 K = 0; K < 16; ++K)
		{
			const double A = K * 2.0 * PI / 16.0;
			const FVector Dir = (Dc * FMath::Cos(Ang) + (T1 * FMath::Cos(A) + T2 * FMath::Sin(A)) * FMath::Sin(Ang)).GetSafeNormal();
			UStaticMeshComponent* R = NewObject<UStaticMeshComponent>(this);
			R->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, K % 5 == 0 ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			R->SetupAttachment(RootComponent); R->RegisterComponent();
			const FVector At = InPlanet->SurfacePoint(Dir);
			if (K % 5 == 0) { R->SetWorldLocationAndRotation(At + Dir * 150.0, FRotationMatrix::MakeFromZ(Dir).Rotator()); R->SetWorldScale3D(FVector(0.12f, 0.12f, 3.f)); LunarVisual::Tint(R, FLinearColor(0.1f, 0.1f, 0.11f), 0.f); }
			else { R->SetWorldLocation(At); R->SetWorldScale3D(FVector(1.4f + 0.5f * (K % 3), 1.1f, 0.8f + 0.3f * (K % 2))); LunarVisual::Tint(R, FLinearColor(0.05f, 0.05f, 0.055f), 0.f); }
			R->SetCollisionProfileName(TEXT("BlockAll")); R->SetCastShadow(false);
			if (K % 5 == 0)
			{
				UStaticMeshComponent* Lp = NewObject<UStaticMeshComponent>(this);
				Lp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))); Lp->SetupAttachment(RootComponent); Lp->RegisterComponent();
				Lp->SetWorldLocation(At + Dir * 305.0); Lp->SetWorldScale3D(FVector(0.2f)); Lp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				LunarVisual::Tint(Lp, FLinearColor(0.35f, 0.02f, 0.02f), 0.3f);
			}
		}
	}
	Planet = InPlanet;
	if (!InPlanet) { return; }
	SetActorLocation(InPlanet->PoleTop());
	BaseTone = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Amb_Base_Loop"), 0.55f, 0.f);  // 2D: hučení prázdné budovy
	Suit = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Amb_Suit_Loop"), 0.35f, 0.f);     // 2D: dech ve skafandru venku
	using namespace LunarBase;
	for (const FVector& At : { FVector(-400, 0, 620), FVector(400, 0, 620), FVector(-HexX, 0, 670), FVector(HexX, 0, 670) }) // zářivky na stropě
	{
		USceneComponent* S = NewObject<USceneComponent>(this);
		S->SetupAttachment(RootComponent); S->SetRelativeLocation(At); S->RegisterComponent();
		if (UAudioComponent* A = LunarAudio::MakeLoop(S, TEXT("SFX_Amb_Fluoro_Loop"), 0.14f, 1200.f)) { Fluoro.Add(A); }
	}
	for (UAudioComponent* A : { BaseTone, Suit }) { if (A && A->GetSound()) { A->Play(); A->AdjustVolume(0.f, 0.01f); } }
	for (UAudioComponent* A : Fluoro) { if (A->GetSound()) { A->Play(FMath::FRandRange(0.f, 5.f)); } }
	Grade = NewObject<UPostProcessComponent>(this);
	Grade->SetupAttachment(RootComponent); Grade->bUnbound = true; Grade->Priority = -1.f; Grade->RegisterComponent();
	FPostProcessSettings& S = Grade->Settings;
	S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.3f;
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.5f;
	S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.35f;
	S.bOverride_ColorSaturation = true; S.bOverride_ColorGain = true; S.bOverride_ColorContrast = true;
	S.bOverride_AutoExposureBias = true; S.AutoExposureBias = 0.f;
}

void ALunarAmbience::StartEclipse()
{
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->SetLevel(TEXT("eclipse"), 1);
		Eco->ShowMessage(FText::FromString(TEXT("ZATMĚNÍ SLUNCE. Země se posunula před Slunce. Měsíc rudne a pavouci se probouzejí i ve dne.")), 7.f, TEXT("blip_ghost"));
	}
	LunarAudio::Play2D(this, TEXT("SFX_Event"), 0.8f, 0.6f);
	EclipseT = 180.f;
}

static FAutoConsoleCommandWithWorld GEclipse(TEXT("lunar.eclipse"), TEXT("Start the solar eclipse now"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (ALunarAmbience* A = ALunarAmbience::Get(W)) { A->StartEclipse(); UE_LOG(LogTemp, Display, TEXT("Lunar: eclipse started")); } }));

FVector ALunarAmbience::CraterCenter(const UWorld* W)
{
	const ALunarPlanet* Pl = W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr;
	return Pl ? Pl->Center() + SilenceDir() * Pl->Radius : FVector::ZeroVector;
}

bool ALunarAmbience::InSilence(const UWorld* W, const FVector& P)
{
	const ALunarPlanet* Pl = W && TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarPlanet>(const_cast<UWorld*>(W)) : nullptr;
	return Pl && FVector::DotProduct((P - Pl->Center()).GetSafeNormal(), SilenceDir()) > FMath::Cos(1600.0 / Pl->Radius);
}

void ALunarAmbience::Tick(float Dt)
{
	Super::Tick(Dt);
	ALunarPlanet* Pl = Planet.Get();
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	ACharacter* Me = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Pl || !Eco || !Me) { return; }
	{ // KRÁTER TICHA: všechen zvuk pomalu zmizí, při odchodu se vrátí
		const bool bIn = InSilence(GetWorld(), Me->GetActorLocation());
		Silence = FMath::FInterpConstantTo(Silence, bIn ? 1.f : 0.f, Dt, bIn ? 0.35f : 1.5f);
		if (FAudioDeviceHandle Dev = GEngine ? GEngine->GetMainAudioDevice() : FAudioDeviceHandle(); Dev) { Dev->SetTransientPrimaryVolume(1.f - 0.985f * Silence); }
		if (bIn && !bSilentIn) { Eco->ShowMessage(FText::FromString(TEXT("KRÁTER TICHA. Prach je tu za trojnásobek. Neslyšíš nic. Za chvíli ani sebe.")), 6.f); }
		bSilentIn = bIn;
	}
	const bool bMenu = Eco->IsMenuOpen();
	const bool bInside = Pl->IsInBase(Me->GetActorLocation()) || FVector::Dist(Me->GetActorLocation(), Pl->PoleTop() + LunarBase::Garage) < 1100.0;
	In = FMath::FInterpTo(In, bInside ? 1.f : 0.f, Dt, 1.5f);
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const bool bNight = DN && DN->IsDark();
	const ALunarBellwether* Bw = ALunarBellwether::Get(GetWorld());
	const bool bCatch = Bw && (Bw->IsCatching() || Bw->State == ALunarBellwether::EBell::Ending);
	const float Mute = (bMenu || bCatch) ? 0.f : 1.f;
	if (BaseTone) { BaseTone->AdjustVolume(0.2f, FMath::Max(0.001f, In * Mute)); }
	if (Suit) // dech postavy: v klidu jemný všude, při sprintu a únavě silnější a rychlejší
	{
		static float Exert = 0.f;
		const AMyProjectCharacter* Br = Cast<AMyProjectCharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr);
		const ALunarDread* Dr = ALunarDread::Get(GetWorld());
		const float Want = Br ? FMath::Max(FMath::Max3(Br->bSprint ? 1.f : 0.f, 1.f - Br->Stamina / 100.f, Br->O2 < 25.f ? 1.f - Br->O2 / 25.f : 0.f), Dr ? FMath::Clamp((Dr->Tension - 0.3f) / 0.6f, 0.f, 0.85f) : 0.f) : 0.f;   // strach zrychlí dech
		Exert = FMath::FInterpTo(Exert, Want, 0.2f, Want > Exert ? 3.f : 0.6f);
		Suit->SetPitchMultiplier(1.f + 0.35f * Exert);
		Suit->AdjustVolume(0.2f, FMath::Max(0.001f, (0.25f + 0.75f * Exert) * FMath::Lerp(0.6f, 1.f, 1.f - In) * Mute * (Eco->bDriving ? 0.4f : 1.f)));
	}
	for (UAudioComponent* A : Fluoro) { A->AdjustVolume(0.3f, FMath::Max(0.001f, Mute * (Eco->bEmergency ? 0.f : 1.f))); } // nouzové napájení: zářivky zhasnou
	// barvy obrazu: v základně zelenavé zářivky, venku studeno a bez barev, v noci ještě tmavší a odbarvenější
	if (Grade)
	{
		FPostProcessSettings& S = Grade->Settings;
		const float N = bNight ? 1.f : 0.f;
		S.ColorGain = FVector4(FMath::Lerp(0.94f, 0.98f, In), FMath::Lerp(0.97f, 1.03f, In), FMath::Lerp(1.06f, 0.94f, In), 1.f);
		S.ColorSaturation = FVector4(1.f, 1.f, 1.f, FMath::Lerp(0.78f, 0.9f, In) - 0.12f * N);
		S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.06f + 0.06f * N);
		S.FilmGrainIntensity = 0.25f + 0.15f * N;
		S.VignetteIntensity = 0.45f + 0.2f * N;
		S.AutoExposureBias = FMath::FInterpTo(S.AutoExposureBias, -1.7f * N * (1.f - In), Dt, 1.5f); // v noci je venku mimo světla tma (baterka L)
	}
	{ // ZATMĚNÍ SLUNCE: Země zakryje Slunce, Měsíc zčervená do mědi, chová se to jako noc, v základně vypadne proud
		const ADayNightDirector* DNe = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
		if (DNe && EclipseT <= 0.f && Eco->GetLevel(TEXT("eclipse")) == 0 && DNe->GetDay() >= 10 && !DNe->IsDark() && !bMenu && FMath::FRand() < Dt / 90.f) { StartEclipse(); }
		if (EclipseT > 0.f)
		{
			const float Was = EclipseT; EclipseT -= Dt;
			const float E = FMath::Clamp(FMath::Min((180.f - EclipseT) / 15.f, EclipseT / 15.f), 0.f, 1.f);
			ADayNightDirector::bEclipse = E > 0.3f;
			if (Grade)
			{
				FPostProcessSettings& S = Grade->Settings;
				S.ColorGain = FMath::Lerp(S.ColorGain, FVector4(1.35f, 0.55f, 0.32f, 1.f), E);
				S.AutoExposureBias = FMath::Min(S.AutoExposureBias, -2.4f * E);
				S.VignetteIntensity = FMath::Max(S.VignetteIntensity, 0.8f * E);
			}
			if (E > 0.5f && !Eco->bEmergency && !bEclEm) { Eco->bEmergency = true; bEclEm = true; }
			if (Was > 150.f && EclipseT <= 150.f) { LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.5f, 0.6f); Eco->ShowMessage(FText::FromString(TEXT("Rádio, šeptem: „...tohle jsme zažili taky. Nedívej se ven. A nehýbej se.“")), 6.f, TEXT("blip_ghost")); }
			if (EclipseT <= 0.f) { ADayNightDirector::bEclipse = false; if (bEclEm) { Eco->bEmergency = false; bEclEm = false; } Eco->ShowMessage(FText::FromString(TEXT("Slunce se vrací. Zatmění skončilo.")), 4.f); }
		}
	}
	if (bMenu || bCatch) { return; }
	TickSteps(Me, bInside, Dt);
	PhantomT -= Dt * (bNight ? 1.8f : 1.f);
	if (PhantomT <= 0.f) { Phantom(false); }
	if (!Eco->bEmergency && !(Bw && Bw->State != ALunarBellwether::EBell::Idle)) { TickFlicker(Dt); } // Bellwether si světla řídí sám
}

FString ALunarAmbience::Phantom(bool bForce)
{
	PhantomT = FMath::FRandRange(45.f, 110.f);
	ALunarPlanet* Pl = Planet.Get();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pl || !Me) { return TEXT("none"); }
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	const bool bNight = DN && DN->IsDark();
	const FVector P = Me->GetActorLocation();
	using namespace LunarBase;
	if (In < 0.5f) // venku: jen v noci, kov základny zasténá v dálce
	{
		if (!bNight && !bForce) { return TEXT("none"); }
		LunarAudio::PlayAt(this, TEXT("SFX_Amb_Creak"), Pl->PoleTop() + FVector(0, 0, 300), 1.f, 9000.f);
		return TEXT("SFX_Amb_Creak outside");
	}
	// uvnitř: zvuk z jiné místnosti (aspoň 9 m od hráče), jako by tam někdo byl
	static const FVector Rooms[] = { { -600, -300, 120 }, { 600, 300, 120 }, { -HexX, 600, 120 }, { -HexX, -600, 120 }, { HexX, 600, 120 }, { HexX, -600, 120 },
		{ HexX + 700, 0, 120 }, { -HexX - 700, 0, 120 }, { LiftX, -HallY - 120, 120 }, { 2000, 1900, 150 } };
	TArray<FVector> Far;
	for (const FVector& R : Rooms) { const FVector W = Pl->PoleTop() + R; if (FVector::Dist(W, P) > 900.0) { Far.Add(W); } }
	if (Far.Num() == 0) { return TEXT("none"); }
	const FVector At = Far[FMath::RandRange(0, Far.Num() - 1)];
	static const TCHAR* Day[] = { TEXT("SFX_Amb_Steps"), TEXT("SFX_Amb_Knock"), TEXT("SFX_Amb_Creak"), TEXT("SFX_Door_Open"), TEXT("SFX_Radio_Static") };
	static const TCHAR* Night[] = { TEXT("SFX_Amb_Steps"), TEXT("SFX_Amb_Knock"), TEXT("SFX_Amb_Creak"), TEXT("SFX_Amb_Whisper"), TEXT("SFX_Amb_Whisper"), TEXT("SFX_Amb_Steps") };
	const TCHAR* S = bNight ? Night[FMath::RandRange(0, UE_ARRAY_COUNT(Night) - 1)] : Day[FMath::RandRange(0, UE_ARRAY_COUNT(Day) - 1)];
	LunarAudio::PlayAt(this, S, At, FCString::Strcmp(S, TEXT("SFX_Amb_Whisper")) == 0 ? 0.8f : 1.f, 4500.f);
	return FString::Printf(TEXT("%s at %.0f m"), S, FVector::Dist(At, P) / 100.0);
}

void ALunarAmbience::TickFlicker(float Dt)
{
	if (Flick >= 0.f) // zářivka zakolísá: pár náhodných výpadků během 0,7 s, pak zpět
	{
		Flick += Dt;
		ULocalLightComponent* L = FlickLight.Get();
		if (!L || Flick > 0.7f) { if (L) { L->SetIntensity(FlickBase); } Flick = -1.f; return; }
		L->SetIntensity(FMath::FRand() < 0.45f ? FlickBase * FMath::FRandRange(0.f, 0.25f) : FlickBase);
		return;
	}
	FlickerT -= Dt;
	if (FlickerT > 0.f) { return; }
	FlickerT = FMath::FRandRange(20.f, 60.f);
	if (In < 0.5f) { return; }
	TArray<ULocalLightComponent*> Ls;
	for (ALunarStation* St : TActorRange<ALunarStation>(GetWorld()))
	{
		if (St->Kind != 3) { continue; }
		TInlineComponentArray<UPointLightComponent*> Ps(St);
		for (UPointLightComponent* L : Ps) { if (L->Intensity > 0.f) { Ls.Add(L); } }
	}
	if (Ls.Num() == 0) { return; }
	ULocalLightComponent* L = Ls[FMath::RandRange(0, Ls.Num() - 1)];
	FlickLight = L; FlickBase = L->Intensity; Flick = 0.f;
	LunarAudio::PlayAt(this, TEXT("SFX_Amb_Flicker"), L->GetComponentLocation(), 0.8f, 2500.f);
}

void ALunarAmbience::TickSteps(ACharacter* Me, bool bInside, float Dt)
{
	const UCharacterMovementComponent* Mv = Me->GetCharacterMovement();
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Mv || !Mv->IsMovingOnGround() || (Eco && Eco->bDriving)) { StepDist = 0.f; return; }
	const FVector V = Mv->Velocity;
	const float Sp = static_cast<float>((V - Me->GetActorUpVector() * FVector::DotProduct(V, Me->GetActorUpVector())).Size());
	if (Sp < 60.f) { StepDist = FMath::Min(StepDist, 150.f); return; }
	StepDist += Sp * Dt;
	if (StepDist < 190.f) { return; }
	StepDist = 0.f;
	const bool bMetal = bInside && Me->GetActorLocation().Z - GetActorLocation().Z > 120.0;   // schody, plošina a kapsle: dutý plech
	const FString N = FString::Printf(TEXT("SFX_Step_%s_%d"), bMetal ? TEXT("Metal") : bInside ? TEXT("Hard") : TEXT("Dust"), FMath::RandRange(1, 4));
	const float Run = Sp > 450.f ? 1.35f : 1.f;                                                    // při běhu hlasitější
	LunarAudio::Play2D(this, *N, (bMetal ? 0.4f : bInside ? 0.35f : 0.45f) * Run, FMath::FRandRange(0.9f, 1.08f)); // výška != 1: kroky nejdou do „slyšených“ zvuků Bellwethera
}

// lunar.ambtest: ozvěna a blikání hned (do logu, co zaznělo).
static FAutoConsoleCommandWithWorld GAmbTest(TEXT("lunar.ambtest"), TEXT("Plays an ambience phantom sound and a light flicker now"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		if (ALunarAmbience* A = ALunarAmbience::Get(W))
		{
			const FString S = A->TestPhantom();
			A->TestFlicker();
			UE_LOG(LogTemp, Display, TEXT("Lunar: ambtest indoor=%.2f phantom=%s"), A->Indoor(), *S);
		}
		else { UE_LOG(LogTemp, Display, TEXT("Lunar: ambtest no ambience actor")); }
	}));

// lunar.atmotest [shot]: hala (zářivky, barvy), venku před základnou, hala v retro režimu PSX (chvění vrcholů); do logu ozvěny. Pak skončí.
static FAutoConsoleCommandWithWorldAndArgs GAtmoTest(TEXT("lunar.atmotest"), TEXT("Headless test of the atmosphere: ambience, grading, PSX jitter"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H, Hs;
		static int32 N = 0;
		static bool bShot = false;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			ALunarAmbience* A = ALunarAmbience::Get(W);
			if (!C || !P || !A) { UE_LOG(LogTemp, Display, TEXT("Lunar: atmotest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Pose = [&](double X, double Y, double Yaw, float Pitch) { C->SetActorLocationAndRotation(P->PoleTop() + FVector(X, Y, 100), FRotator(0, Yaw, 0)); C->GetCharacterMovement()->Velocity = FVector::ZeroVector; C->PlanetLookDown(Pitch); };
			auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/atmo_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.5f, false); } };
			if (N == 5) { Pose(0, 520, -90, 2); }
			if (N == 8) { UE_LOG(LogTemp, Display, TEXT("Lunar: atmotest hall indoor=%.2f phantom=%s"), A->Indoor(), *A->TestPhantom()); A->TestFlicker(); Snap(TEXT("hall")); }
			if (N == 9) { Pose(0, 2600, -90, 4); }
			if (N == 13) { UE_LOG(LogTemp, Display, TEXT("Lunar: atmotest outside indoor=%.2f phantom=%s"), A->Indoor(), *A->TestPhantom()); Snap(TEXT("outside")); }
			static bool bOldRetro = true; static int32 OldRetro = 0;
			if (N == 14) { bOldRetro = LunarSettings::Get().bRetro; OldRetro = LunarSettings::Get().Retro; LunarSettings::Get().bRetro = true; LunarSettings::Get().Retro = 1; LunarSettings::Apply(W); Pose(-650, 450, -55, 10); }
			if (N == 17) { UE_LOG(LogTemp, Display, TEXT("Lunar: atmotest psx on")); Snap(TEXT("psx")); }
			if (N == 18) { LunarSettings::Get().bRetro = bOldRetro; LunarSettings::Get().Retro = OldRetro; LunarSettings::Apply(W); } // původní nastavení zpět
			if (N == 19) { Snap(TEXT("normal")); }
			if (N == 20) { UE_LOG(LogTemp, Display, TEXT("Lunar: atmotest end")); }
			if (N == 21 && FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true);
	}));
