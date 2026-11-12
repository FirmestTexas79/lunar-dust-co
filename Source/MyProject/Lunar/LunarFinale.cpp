#include "Lunar/LunarFinale.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DayNightDirector.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

namespace
{
	const FLinearColor FinGold(1.f, 0.62f, 0.12f), FinCarRed(0.55f, 0.015f, 0.01f), FinTyre(0.02f, 0.02f, 0.022f), FinChrome(0.55f, 0.56f, 0.6f), FinRockC(0.12f, 0.11f, 0.1f), FinLava(1.f, 0.35f, 0.05f);

	// rozhovor (titulky = text, VO_* = nahrané repliky z ElevenLabs zkreslené do brblání)
	const TCHAR* const FinLines[] = {
		TEXT("Zdravím, Měsíčníku. Vidím, že sis tady s tím dal dost práce."),
		TEXT("Všechen prach šel na stavbu nové továrny na čipy."),
		TEXT("Zjistil jsem ale, že na Marsu je ještě více prachu a je v něm o dost více zajímavých minerálů."),
		TEXT("Co říkáš na to, že bych tě povýšil na Marsana?"),
		TEXT("Rozmysli si to. Budu tady čekat."),
	};
	const TCHAR* const FinVoices[] = { TEXT("VO_Fin1"), TEXT("VO_Fin2"), TEXT("VO_Fin3"), TEXT("VO_Fin4"), TEXT("VO_FinNo") };
	const TCHAR* const FinSpeaker = TEXT("???");
	constexpr float FinCharsPerS = 30.f;
	constexpr float FinDialogStart = 12.6f;           // v cutscéně: kdy začne mluvit (dřív záběry na auto a dveře)
	const FVector FinPedSpot(-LunarBase::HallX + 240.0, -LunarBase::HallY + 42.0, 0.0); // podstavec u zadní zdi haly vlevo (od PoleTop)
	constexpr double FinPedYaw = -90.0;                // model má tlačítko natočené k -X: takhle míří do haly (+Y)
	constexpr double FinSiteDeg = 36.0;               // místo dopadu: 36° od pólu směrem před základnu (+Y), ~94 m: už na kouli za šikmým přechodem z plošiny
	const FVector2D FinPupSpot(-150.0, -195.0), FinStand(230.0, -430.0); // loutka a hráč v rámci auta (x dopředu, y doprava)

	float FinEase(float T) { T = FMath::Clamp(T, 0.f, 1.f); return T * T * (3.f - 2.f * T); }
	bool FinCrossed(float Prev, float Now, float At) { return Prev < At && Now >= At; }
}

// ---------- kamera ----------

bool ULunarCineCam::ModifyCamera(float DeltaTime, FMinimalViewInfo& POV)
{
	ALunarFinale* F = Fin.Get();
	if (!F) { return false; }
	if (F->bCam) { POV.Location = F->CamLoc; POV.Rotation = F->CamRot.Rotator(); POV.FOV = F->CamFov; }
	if (F->Shake > 0.001f)
	{
		const float T = F->GetWorld()->GetTimeSeconds();
		const float A = F->Shake;
		POV.Location += FVector(FMath::PerlinNoise1D(T * 23.f), FMath::PerlinNoise1D(T * 19.f + 7.f), FMath::PerlinNoise1D(T * 27.f + 3.f)) * 9.f * A;
		POV.Rotation += FRotator(FMath::PerlinNoise1D(T * 17.f + 11.f) * 1.6f * A, FMath::PerlinNoise1D(T * 13.f + 5.f) * 1.6f * A, FMath::PerlinNoise1D(T * 21.f) * 1.2f * A);
	}
	return false;
}

void ULunarCineCam::ModifyPostProcess(float DeltaTime, float& Weight, FPostProcessSettings& PP)
{
	ALunarFinale* F = Fin.Get();
	if (!F || !F->bCam) { return; }
	Weight = 1.f; // VHS: zrno, vinětace, rozjeté barvy, vybledlé a do zelena
	PP.bOverride_FilmGrainIntensity = true; PP.FilmGrainIntensity = 0.65f;
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.75f;
	PP.bOverride_SceneFringeIntensity = true; PP.SceneFringeIntensity = 2.2f;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(0.72f, 0.72f, 0.72f, 1.f);
	PP.bOverride_ColorGain = true; PP.ColorGain = FVector4(0.95f, 1.02f, 0.97f, 1.f);
	PP.bOverride_ColorContrast = true; PP.ColorContrast = FVector4(1.12f, 1.12f, 1.12f, 1.f);
}

// ---------- stavba ----------

ALunarFinale::ALunarFinale()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarFinale* ALunarFinale::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarFinale>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarFinale>(const_cast<UWorld*>(W)) : nullptr;
}

APlayerController* ALunarFinale::PC() const { return UGameplayStatics::GetPlayerController(this, 0); }
AMyProjectCharacter* ALunarFinale::Player() const { return Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); }
ULunarEconomySubsystem* ALunarFinale::Eco() const { return GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); }

UStaticMeshComponent* ALunarFinale::Part(const TCHAR* Mesh, USceneComponent* Parent, FVector Loc, FRotator Rot, FVector Scale, const FLinearColor* Col, float Glow, bool bCollide)
{
	const FString Path = FString(Mesh).Contains(TEXT("/")) ? FString(Mesh) : FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Mesh, Mesh);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
	C->SetupAttachment(Parent ? Parent : RootComponent.Get());
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(Scale);
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->SetCastShadow(false);
	C->RegisterComponent();
	if (Col) { LunarVisual::Tint(C, *Col, Glow); }
	return C;
}

static USceneComponent* FinPivot(AActor* Owner, USceneComponent* Parent, FVector Loc, FRotator Rot = FRotator::ZeroRotator)
{
	USceneComponent* C = NewObject<USceneComponent>(Owner);
	C->SetupAttachment(Parent);
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->RegisterComponent();
	return C;
}

static UPointLightComponent* FinLight(AActor* Owner, USceneComponent* Parent, FVector Loc, FLinearColor Col, float Cd, float Radius)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(Owner);
	L->SetupAttachment(Parent); L->SetRelativeLocation(Loc);
	L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(Cd); L->SetAttenuationRadius(Radius); L->SetLightColor(Col); L->SetCastShadows(false);
	L->RegisterComponent();
	return L;
}

void ALunarFinale::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	if (!InPlanet) { return; }
	const double A = FMath::DegreesToRadians(FinSiteDeg);
	const FVector D(0.0, FMath::Sin(A), FMath::Cos(A));
	Site = InPlanet->SurfacePoint(D);
	SU = D;
	SF = FVector(0.0, -FMath::Cos(A), FMath::Sin(A)); // po povrchu k pólu = k základně
	SR = FRotationMatrix::MakeFromXZ(SF, SU).GetScaledAxis(EAxis::Y);
	BuildPedestal();
	BuildSite();
	if (APlayerController* P = PC(); P && P->PlayerCameraManager)
	{
		if (ULunarCineCam* M = Cast<ULunarCineCam>(P->PlayerCameraManager->AddNewCameraModifier(ULunarCineCam::StaticClass()))) { M->Fin = this; }
	}
}

void ALunarFinale::BuildPedestal()
{
	const ALunarPlanet* Pl = Planet.Get();
	Ped = FinPivot(this, RootComponent, FVector::ZeroVector);
	Ped->SetWorldLocationAndRotation(Pl->PoleTop() + FinPedSpot, FRotator(0.0, FinPedYaw, 0.0));
	PedMesh = Part(TEXT("SM_Fin_Pedestal"), Ped, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), nullptr, 0.f, true);
	Button = Part(TEXT("SM_Fin_Button"), Ped, FVector(0, 0, 112), FRotator(15, 0, 0), FVector(1.f), &FinGold, 0.f, true);
	// skleněný kryt na pantu vzadu (deska je skloněná k hráči, k -X)
	Lid = FinPivot(this, Ped, FVector(27, 0, 105), FRotator(15, 0, 0));
	LidGlass = Part(TEXT("/Engine/BasicShapes/Cube.Cube"), Lid, FVector(-27, 0, 18), FRotator::ZeroRotator, FVector(0.5f, 0.5f, 0.3f), nullptr, 0.f, true);
	if (UMaterialInterface* GM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarGlass.M_LunarGlass")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GM, LidGlass);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.6f, 0.85f, 1.f)); M->SetScalarParameterValue(TEXT("Opacity"), 0.25f);
		LidGlass->SetMaterial(0, M);
	}
	const FLinearColor FinSteel(0.35f, 0.37f, 0.42f);
	for (int32 K = 0; K < 4; ++K) // rám krytu
	{
		const float X = K % 2 ? 24.f : -24.f, Y = K / 2 ? 24.f : -24.f;
		Part(TEXT("/Engine/BasicShapes/Cube.Cube"), Lid, FVector(X - 27, Y, 18), FRotator::ZeroRotator, FVector(0.03f, 0.03f, 0.31f), &FinSteel);
	}
	Part(TEXT("/Engine/BasicShapes/Cube.Cube"), Lid, FVector(-27, 0, 33), FRotator::ZeroRotator, FVector(0.52f, 0.52f, 0.02f), &FinSteel);
	Alarm = FinLight(this, Ped, FVector(-60, 0, 160), FLinearColor(1.f, 0.1f, 0.05f), 0.f, 900.f);
	// školní tabule na zadní zdi nad podstavcem (320 x 160 cm, střed 260 cm nad podlahou): nápisy a kresba křídou jsou textura
	// (Tools/make_boards.py), počet hotových zón píše TextRender vlevo uprostřed; zeď má vnitřní líc v y = -HallY + 10
	Scr = FinPivot(this, RootComponent, FVector::ZeroVector);
	Scr->SetWorldLocation(Pl->PoleTop() + FVector(FinPedSpot.X, -LunarBase::HallY + 14.0, 260.0));
	const FLinearColor Wood(0.22f, 0.13f, 0.07f);
	Part(TEXT("/Engine/BasicShapes/Cube.Cube"), Scr, FVector::ZeroVector, FRotator::ZeroRotator, FVector(3.34f, 0.06f, 1.74f), &Wood);
	Part(TEXT("/Engine/BasicShapes/Cube.Cube"), Scr, FVector(0, 6, -86), FRotator::ZeroRotator, FVector(3.0f, 0.12f, 0.04f), &Wood); // žlábek na křídy
	if (UStaticMeshComponent* B = Part(TEXT("/Engine/BasicShapes/Plane.Plane"), Scr, FVector(0, 3.2, 0), FRotator(0.f, 0.f, 90.f), FVector(3.2f, 1.6f, 1.f), nullptr))
	{
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Chalkboard.M_Chalkboard"))) { BoardMat = UMaterialInstanceDynamic::Create(M, B); B->SetMaterial(0, BoardMat); }
	}
	BoardNum = NewObject<UTextRenderComponent>(this);
	BoardNum->SetupAttachment(Scr); BoardNum->SetRelativeLocationAndRotation(FVector(-83, 4.5, 2), FRotator(0.f, 90.f, 0.f));
	BoardNum->SetHorizontalAlignment(EHTA_Center); BoardNum->SetVerticalAlignment(EVRTA_TextCenter);
	BoardNum->SetWorldSize(34.f); BoardNum->SetTextRenderColor(FColor(232, 234, 226));
	BoardNum->RegisterComponent();
}

void ALunarFinale::BuildSite()
{
	SiteRoot = FinPivot(this, RootComponent, FVector::ZeroVector);
	SiteRoot->SetWorldLocationAndRotation(Site, FRotationMatrix::MakeFromXZ(SF, SU).Rotator());
	Part(TEXT("SM_Fin_Crater"), SiteRoot, FVector(0, 0, -5), FRotator(0, 17, 0), FVector(1.f));
	CarRoot = FinPivot(this, SiteRoot, FVector::ZeroVector);
	CarBody = Part(TEXT("SM_Roadster_Body"), CarRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), &FinCarRed, 0.f, true);
	Part(TEXT("SM_Roadster_Trim"), CarRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), &FinTyre);
	Part(TEXT("SM_Roadster_Chrome"), CarRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), &FinChrome);
	Part(TEXT("SM_Roadster_Shield"), CarRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), &FinTyre);
	if (UStaticMeshComponent* G = Part(TEXT("SM_Roadster_Glass"), CarRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f)))
	{
		if (UMaterialInterface* GM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LunarGlass.M_LunarGlass")))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(GM, G);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.5f, 0.6f)); M->SetScalarParameterValue(TEXT("Opacity"), 0.35f);
			G->SetMaterial(0, M);
		}
	}
	DoorPivot = FinPivot(this, CarRoot, FVector(45, -95, 55));
	Part(TEXT("SM_Roadster_DoorL"), DoorPivot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), &FinCarRed);
	const FLinearColor HeadL(1.f, 0.95f, 0.8f), TailL(1.f, 0.02f, 0.02f);
	for (const float Y : { -62.f, 62.f })
	{
		Part(TEXT("/Engine/BasicShapes/Cube.Cube"), CarRoot, FVector(196, Y, 48), FRotator::ZeroRotator, FVector(0.04f, 0.3f, 0.07f), &HeadL, 6.f);
		Part(TEXT("/Engine/BasicShapes/Cube.Cube"), CarRoot, FVector(-197, Y, 70), FRotator::ZeroRotator, FVector(0.04f, 0.32f, 0.06f), &TailL, 5.f);
	}
	// loutka: stojí za otevřenými dveřmi, kouká na místo, kam se postaví hráč
	const FVector2D ToMe = FinStand - FinPupSpot;
	Pup = FinPivot(this, SiteRoot, FVector(FinPupSpot, 0.0), FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(ToMe.Y, ToMe.X)), 0.0));
	// "Elon Musk 2.0": PS1 panák potažený atlasem T_Elon (materiál M_Elon z importu, nebarví se); hlava a čelist zvlášť
	Part(TEXT("SM_Elon_Body"), Pup, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f));
	PupHead = Part(TEXT("SM_Elon_Head"), Pup, FVector(0, 0, 167), FRotator::ZeroRotator, FVector(1.f));
	PupJaw = Part(TEXT("SM_Elon_Jaw"), PupHead, FVector(-15, 0, 8), FRotator::ZeroRotator, FVector(1.f));
	// zbytky asteroidu: velký kus před autem (do něj to nakonec narve), menší kolem; žhnou a chladnou
	struct FChunk { const TCHAR* M; FVector P; float S; };
	const FChunk Cs[] = { { TEXT("SM_Rock_01"), FVector(640, 20, 20), 2.6f }, { TEXT("SM_Rock_02"), FVector(-260, 390, 10), 1.4f },
		{ TEXT("SM_Rock_03"), FVector(160, 430, 0), 1.0f }, { TEXT("SM_Rock_04"), FVector(-470, -60, 0), 1.2f } };
	for (const FChunk& C : Cs) { Chunks.Add(Part(C.M, SiteRoot, C.P, FRotator(0, C.S * 70.f, 10), FVector(C.S), &FinRockC, 3.f, true)); }
	SiteLight = FinLight(this, SiteRoot, FVector(0, 0, 500), FinLava, 0.f, 3500.f);
	// padající asteroid (ve světě) se žhnoucím ohonem
	Rock = Part(TEXT("SM_Rock_01"), RootComponent, FVector::ZeroVector, FRotator::ZeroRotator, FVector(3.5f), &FinRockC, 4.f);
	Trail = Part(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Rock, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(0.5f, 0.5f, 6.f), &FinLava, 8.f);
	Rock->SetVisibility(false, true);
	SiteRoot->SetVisibility(false, true);
}

void ALunarFinale::ShowSite(bool bFx)
{
	if (bSiteBuilt) { return; }
	bSiteBuilt = true;
	SiteRoot->SetVisibility(true, true);
	Pup->SetVisibility(bSeen, true);
	SiteLight->SetIntensity(bFx ? 400.f : 25.f);
	if (bFx)
	{
		LunarFx::Burst(GetWorld(), L(0, 0, 150), FinLava, 14);
		LunarFx::Burst(GetWorld(), L(0, 0, 100), FinRockC, 14);
	}
	else { for (UStaticMeshComponent* C : Chunks) { LunarVisual::Tint(C, FinRockC, 0.25f); } }
}

void ALunarFinale::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bCam) { EndCine(); }
	Super::EndPlay(Reason);
}

// ---------- vstup ----------

bool ALunarFinale::Use(UPrimitiveComponent* Hit, const FVector& PlayerPos)
{
	if (bCam) { return true; }
	const bool bAtButton = (Hit && Hit->GetOwner() == this && Hit->IsAttachedTo(Ped)) || (Ped && FVector::Dist(PlayerPos, Ped->GetComponentLocation() + FVector(0, 0, 90)) < 170.f);
	if (bAtButton)
	{
		if (Phase == EPhase::Locked)
		{
			int32 Done = 0, All = 0;
			if (const ALunarPlanet* Pl = Planet.Get()) { Done = Pl->GetDoneCount(); All = Pl->GetLiveSectors(); }
			Eco()->ShowMessage(FText::FromString(FString::Printf(TEXT("BATSIGNAL je pod sklem. Otevře se, až bude celý Měsíc uklizený (hotovo %d z %d zón)."), Done, All)), 4.f);
		}
		else if (Phase == EPhase::Ready) { Press(); }
		else { Eco()->ShowMessage(FText::FromString(TEXT("Signál už byl vyslán. Něco dopadlo před základnou.")), 3.f); }
		return true;
	}
	if ((Phase == EPhase::Landed) && CarRoot && FVector::Dist(PlayerPos, CarRoot->GetComponentLocation()) < 700.f) { StartCutscene(); return true; }
	return false;
}

bool ALunarFinale::AdvancePressed() const
{
	const APlayerController* P = PC();
	if (!P) { return false; }
	for (const FKey& K : { EKeys::Enter, EKeys::SpaceBar, EKeys::E, EKeys::LeftMouseButton }) { if (P->WasInputKeyJustPressed(K)) { return true; } }
	return false;
}

// ---------- průběh ----------

void ALunarFinale::Press()
{
	SetPhase(EPhase::Quake);
	PressT = 0.25f;
	LunarAudio::Play2D(this, TEXT("SFX_Batsignal_Press"));
	if (USoundBase* S = LunarAudio::Load(TEXT("SFX_Quake_Loop"))) { QuakeSnd = UGameplayStatics::SpawnSound2D(this, S, 0.9f); }
	Eco()->ShowMessage(FText::FromString(TEXT("BATSIGNAL vyslán... Co to je za otřesy?!")), 3.f);
}

void ALunarFinale::SetCine(bool bOn, bool bPlayerShown)
{
	APlayerController* P = PC();
	bCam = bOn;
	if (AMyProjectCharacter* C = Player()) { C->SetCine(bOn, bPlayerShown); }
	if (P) { P->SetIgnoreMoveInput(bOn); P->SetIgnoreLookInput(bOn); }
	for (ADayNightDirector* D : TActorRange<ADayNightDirector>(GetWorld())) // hudbu ztlumit
	{
		TInlineComponentArray<UAudioComponent*> As(D);
		for (UAudioComponent* A : As) { A->AdjustVolume(1.f, bOn ? 0.05f : 1.f); }
	}
	// PS1 vzhled: nízké rozlišení bez vyhlazení a s nejbližším zvětšením (lunar.ps1 0 vypne)
	static TAutoConsoleVariable<int32> CPs1(TEXT("lunar.ps1"), 1, TEXT("Cutscéna konce hry v nízkém rozlišení (PS1)"));
	const TCHAR* const Names[] = { TEXT("r.ScreenPercentage"), TEXT("r.AntiAliasingMethod"), TEXT("r.Upscale.Quality"), TEXT("r.TemporalAA.Upsampling") };
	const TCHAR* const Want[] = { TEXT("30"), TEXT("0"), TEXT("0"), TEXT("0") };
	for (int32 I = 0; I < 4; ++I)
	{
		IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Names[I]);
		if (!V) { continue; }
		if (bOn && CPs1.GetValueOnGameThread() != 0) { SavedCVars.Add(Names[I], V->GetFloat()); V->Set(Want[I], ECVF_SetByCode); }
		else if (!bOn) { if (const float* Old = SavedCVars.Find(Names[I])) { V->Set(*FString::SanitizeFloat(*Old), ECVF_SetByCode); } }
	}
	if (!bOn) { SavedCVars.Reset(); }
}

void ALunarFinale::EndCine()
{
	SetCine(false, false);
	Black = Flash = Static = 0.f;
	Line = -1;
	if (DroneSnd) { DroneSnd->FadeOut(1.5f, 0.f); DroneSnd = nullptr; }
	if (Voice) { Voice->Stop(); Voice = nullptr; }
	if (APlayerController* P = PC()) { P->bShowMouseCursor = false; P->SetInputMode(FInputModeGameOnly()); }
}

void ALunarFinale::Look(const FVector& From, const FVector& At, float Fov, float Roll)
{
	CamLoc = From;
	CamRot = FRotationMatrix::MakeFromXZ(At - From, SU).ToQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Roll));
	CamFov = Fov;
}

void ALunarFinale::Tick(float Dt)
{
	Super::Tick(Dt);
	ALunarPlanet* Pl = Planet.Get();
	ULunarEconomySubsystem* E = Eco();
	if (!Pl || !E || !Ped) { return; }
	if (BoardNum) // tabule: počet hotových zón křídou, po vyčištění Měsíce jiný nápis (textura)
	{
		const int32 Done = Pl->GetDoneCount(), All = Pl->GetLiveSectors(), Key = Done * 2 + (Phase == EPhase::Locked ? 0 : 1);
		if (Key != BoardShown)
		{
			BoardShown = Key;
			BoardNum->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Done, All)));
			if (BoardMat) { if (UTexture* T = LoadObject<UTexture>(nullptr, Phase == EPhase::Locked ? TEXT("/Game/Art/Textures/T_Chalk_Locked.T_Chalk_Locked") : TEXT("/Game/Art/Textures/T_Chalk_Ready.T_Chalk_Ready"))) { BoardMat->SetTextureParameterValue(TEXT("Tex"), T); } }
		}
	}
	const float Prev = PT;
	PT += Dt;
	Flash = FMath::Max(0.f, Flash - Dt * 1.6f);
	Static = FMath::Max(0.f, Static - Dt * 4.f);
	if (Phase != EPhase::Quake && Phase != EPhase::Banner) { Shake = FMath::Max(0.f, Shake - Dt * 0.8f); }

	// uložený postup: auto už stojí v kráteru
	if (Phase <= EPhase::Ready && E->FinaleStage >= 1) { ShowSite(false); LidT = 1.f; SetPhase(EPhase::Landed); }
	if (Phase == EPhase::Locked && Pl->IsAllClean())
	{
		SetPhase(EPhase::Ready);
		LunarAudio::PlayAt(this, TEXT("SFX_Glass_Open"), Ped->GetComponentLocation(), 1.f, 4000.f);
		E->ShowMessage(FText::FromString(TEXT("Na základně se odkryl zlatý knoflík BATSIGNAL.")), 6.f);
	}
	// kryt a tlačítko
	if (Phase != EPhase::Locked) { LidT = FMath::Min(1.f, LidT + Dt / 1.4f); }
	Lid->SetRelativeRotation(FRotator(15.f - 105.f * FinEase(LidT), 0.f, 0.f));
	PressT = FMath::Max(0.f, PressT - Dt);
	Button->SetRelativeLocation(FVector(0, 0, PressT > 0.f ? 108.f : 112.f));
	const float Pulse = Phase == EPhase::Ready ? 0.4f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f) : 0.05f;
	if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Button->GetMaterial(0))) { M->SetScalarParameterValue(TEXT("Glow"), Pulse); }
	BlinkT += Dt;
	Alarm->SetIntensity(Phase == EPhase::Quake && FMath::Fmod(BlinkT, 0.8f) < 0.4f ? 60.f : 0.f);
	// žhnoucí kusy chladnou
	if (bSiteBuilt && Phase >= EPhase::Landed)
	{
		const float Heat = FMath::Max(0.25f, 3.f - PT * 0.05f);
		for (UStaticMeshComponent* C : Chunks) { if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0))) { M->SetScalarParameterValue(TEXT("Glow"), Phase == EPhase::Landed ? Heat : 0.25f); } }
		SiteLight->SetIntensity(FMath::Max(25.f, SiteLight->Intensity - Dt * 60.f));
	}

	switch (Phase)
	{
	case EPhase::Quake: TickQuake(Dt); break;
	case EPhase::Cutscene: case EPhase::Choice: case EPhase::Declined: TickCutscene(Dt); break;
	case EPhase::Banner: TickBanner(Dt); break;
	default: break;
	}
	(void)Prev;
}

void ALunarFinale::TickQuake(float Dt)
{
	const float T = PT, Prev = PT - Dt;
	Shake = T < 6.f ? FMath::Min(1.f, T / 2.f) : FMath::Max(0.f, 2.5f - (T - 6.f) * 0.7f);
	const FVector From = L(-6500, 4200, 9500);
	if (FinCrossed(Prev, T, 2.4f)) { SetCine(true, false); Static = 1.f; LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.5f); Rock->SetVisibility(true, true); LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Incoming")); }
	if (T >= 2.4f && T < 8.4f) // záběr z okraje plošiny na místo dopadu, kamera sjede s asteroidem dolů
	{
		const float K = FinEase((T - 2.4f) / 3.6f);
		Look(L(3300, -1500, 320), L(0, 0, FMath::Lerp(2600.f, 120.f, K)), 62.f, 2.f);
		if (T < 6.f)
		{
			const float F = FMath::Square((T - 2.4f) / 3.6f); // zrychluje
			const FVector P = FMath::Lerp(From, Site, F);
			Rock->SetWorldLocationAndRotation(P, FRotationMatrix::MakeFromZ(From - Site).Rotator() + FRotator(0, 0, T * 90.f));
			Trail->SetRelativeLocation(FVector(0, 0, 260)); // ohon za asteroidem (osa Z míří tam, odkud letí)
		}
	}
	if (FinCrossed(Prev, T, 6.f))
	{
		Rock->SetVisibility(false, true);
		ShowSite(true);
		Flash = 1.f;
		LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Impact"));
	}
	if (FinCrossed(Prev, T, 8.4f)) { SetCine(false, false); Static = 0.6f; }
	if (FinCrossed(Prev, T, 9.f) && QuakeSnd) { QuakeSnd->FadeOut(2.f, 0.f); QuakeSnd = nullptr; }
	if (T >= 10.f)
	{
		SetPhase(EPhase::Landed);
		Eco()->FinaleStage = 1;
		Eco()->SaveToSlot();
		Eco()->ShowMessage(FText::FromString(TEXT("Něco dopadlo kousek před základnou! Jdi se podívat (značka na obrazovce).")), 7.f);
	}
}

void ALunarFinale::StartCutscene()
{
	SetPhase(EPhase::Cutscene);
	if (bSeen) { PT = FinDialogStart - 0.4f; }
	Line = -1; Sel = 0;
	SetCine(true, true);
	Black = bSeen ? 0.f : 1.f;
	if (!bSeen) { LunarAudio::Play2D(this, TEXT("SFX_VHS_Start"), 0.9f); }
	else { Static = 1.f; LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.5f); }
	if (USoundBase* S = LunarAudio::Load(TEXT("SFX_Cine_Drone_Loop"))) { DroneSnd = UGameplayStatics::SpawnSound2D(this, S, 0.7f); }
	// hráč se postaví šikmo před auto, čelem k němu
	if (AMyProjectCharacter* C = Player(); C && Planet.IsValid())
	{
		const FVector At = Planet->SurfacePoint((L(FinStand.X, FinStand.Y, 0) - Planet->Center()).GetSafeNormal());
		const FVector Up = (At - Planet->Center()).GetSafeNormal();
		FVector To = L(0, -60, 0) - At; To -= Up * FVector::DotProduct(To, Up);
		C->SetActorLocationAndRotation(At + Up * 92.0, FRotationMatrix::MakeFromXZ(To, Up).Rotator());
		C->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	}
}

void ALunarFinale::StartLine(int32 I)
{
	Line = I; LineT = 0.f; LineDone = 0.f;
	if (Voice) { Voice->Stop(); }
	Voice = nullptr;
	if (USoundBase* S = LunarAudio::Load(FinVoices[I])) { Voice = UGameplayStatics::SpawnSound2D(this, S, 1.f); }
	if (I > 0) { Static = 0.35f; } // krátké zrnění při střihu
}

bool ALunarFinale::LineFinished() const
{
	return Line >= 0 && LineT * FinCharsPerS >= FCString::Strlen(FinLines[Line]) && !(Voice && Voice->IsPlaying());
}

void ALunarFinale::TickPuppet(float Dt, bool bTalking)
{
	JerkT -= Dt;
	if (JerkT <= 0.f) // loutka sebou trhne: hlava skočí do nové polohy bez plynulého přechodu
	{
		JerkT = FMath::FRandRange(0.35f, 1.4f);
		PupHead->SetRelativeRotation(FRotator(FMath::FRandRange(-6.f, 8.f), FMath::FRandRange(-9.f, 9.f), FMath::FRandRange(-7.f, 7.f)));
	}
	MouthT -= Dt;
	if (MouthT <= 0.f)
	{
		MouthT = 1.f / 11.f;
		PupJaw->SetRelativeRotation(FRotator(bTalking ? -FMath::FRandRange(0.f, 16.f) : 0.f, 0.f, 0.f)); // čelist klape (přední hrana dolů)
	}
}

void ALunarFinale::TickCutscene(float Dt)
{
	const float T = PT, Prev = PT - Dt;
	const FVector Door = CarRoot->GetComponentTransform().TransformPosition(FVector(-10, -97, 70));
	const FVector Me = Player() ? Player()->GetActorLocation() : L(FinStand.X, FinStand.Y, 92);
	const FVector Head = PupHead->GetComponentLocation() + SU * 25.0; // výška očí (hlava má origin v krku)
	const FVector Fp = (FVector(Me - Head) - SU * FVector::DotProduct(Me - Head, SU)).GetSafeNormal();
	const FVector Rp = FVector::CrossProduct(SU, Fp);
	const float Sway = FMath::Sin(T * 1.3f) * 0.5f;
	// dveře a loutka
	const float DoorA = bSeen ? 1.f : FinEase((T - 7.f) / 2.6f);
	DoorPivot->SetRelativeRotation(FRotator(0.f, 65.f * DoorA, 0.f));
	if (FinCrossed(Prev, T, 7.f)) { LunarAudio::Play2D(this, TEXT("SFX_Door_Open")); }
	if (FinCrossed(Prev, T, 10.6f) || (bSeen && !Pup->IsVisible())) { Pup->SetVisibility(true, true); if (!bSeen) { Static = 1.f; LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.8f); } }
	TickPuppet(Dt, Voice && Voice->IsPlaying());

	if (T < FinDialogStart)
	{
		Black = T < 0.8f ? 1.f : 0.f;
		if (T < 4.f) // přes rameno hráče na auto
		{
			const FVector Fw = (L(0, -60, 0) - Me).GetSafeNormal(), Rt = FVector::CrossProduct(SU, Fw);
			Look(Me - Fw * 75.0 + Rt * 42.0 + SU * 72.0, L(0, -40, 60), 58.f, Sway);
		}
		else if (T < 6.5f) { Look(Door - SR * 300.0 + SF * 60.0 + SU * 30.0, Door, 50.f); } // detail dveří
		else // kamera se pomalu vzdaluje, dveře se otevírají, za nimi se objeví loutka
		{
			const float K = FinEase((T - 6.5f) / 6.f);
			Look(FMath::Lerp(Door - SR * 300.0 + SF * 60.0 + SU * 30.0, Door - SR * 700.0 - SF * 230.0 + SU * 110.0, K), FMath::Lerp(Door, L(-80, -150, 90), K), FMath::Lerp(48.f, 55.f, K), Sway * 0.5f);
		}
		return;
	}
	Black = 0.f;
	if (Phase == EPhase::Cutscene && Line < 0) { StartLine(bSeen ? 3 : 0); }
	if (Line >= 0)
	{
		LineT += Dt;
		const int32 Len = FCString::Strlen(FinLines[Line]);
		const bool bAdv = AdvancePressed() || bAutoAdvance;
		if (LineT * FinCharsPerS < Len && bAdv && !bAutoAdvance) { LineT = Len / FinCharsPerS; } // první stisk dopíše řádek
		else if (LineFinished())
		{
			LineDone += Dt;
			if (Phase == EPhase::Cutscene && Line < 3 && (LineDone > 1.6f || (bAdv && LineDone > 0.05f))) { StartLine(Line + 1); }
			else if (Phase == EPhase::Cutscene && Line == 3 && LineDone > 0.3f)
			{
				SetPhase(EPhase::Choice); PT = 100.f;
				if (APlayerController* P = PC())
				{
					P->bShowMouseCursor = true;
					FInputModeGameAndUI Mode; Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); Mode.SetHideCursorDuringCapture(false);
					P->SetInputMode(Mode);
				}
			}
			else if (Phase == EPhase::Declined && LineDone > 1.2f)
			{
				bSeen = true;
				EndCine();
				Static = 0.f;
				SetPhase(EPhase::Landed);
				Eco()->ShowMessage(FText::FromString(TEXT("Postava u auta čeká. Až si to rozmyslíš, stiskni u ní E.")), 5.f);
				return;
			}
		}
	}
	// záběry podle řádku
	const float Lt = Line >= 0 ? LineT : 0.f;
	switch (FMath::Max(Line, 0))
	{
	case 0: Look(Head + Fp * 270.0 + Rp * 50.0 - SU * 95.0, Head - SU * 10.0, 46.f, 3.f + Sway); break;             // zespodu, celá postava
	case 1: Look(Head + Fp * 190.0 - SU * 12.0, Head - SU * 18.0, 42.f, Sway * 0.4f); break;                          // hlava a ramena
	case 2: Look(Head - Fp * 55.0 + Rp * 38.0 + SU * 8.0, Me + SU * 40.0, 50.f, Sway); break;                        // přes rameno loutky na hráče
	default: Look(Head + Fp * FMath::Lerp(230.0, 150.0, FMath::Min(Lt / 7.f, 1.f)) - SU * 10.0, Head - SU * 12.0, 40.f, -4.f); break; // pomalý nájezd na hlavu a ramena (dřív jen čelo)
	}
	if (Phase == EPhase::Declined) { Look(Head + Fp * 190.0 - SU * 12.0, Head - SU * 18.0, 42.f, Sway * 0.4f); }
	if (Phase == EPhase::Choice)
	{
		const APlayerController* P = PC();
		if (P && (P->WasInputKeyJustPressed(EKeys::Up) || P->WasInputKeyJustPressed(EKeys::W) || P->WasInputKeyJustPressed(EKeys::Down) || P->WasInputKeyJustPressed(EKeys::S))) { Sel = 1 - Sel; }
		if (P && P->WasInputKeyJustPressed(EKeys::One)) { Choose(0); return; }
		if (P && P->WasInputKeyJustPressed(EKeys::Two)) { Choose(1); return; }
		float MX = 0.f, MY = 0.f;
		if (P && P->GetMousePosition(MX, MY))
		{
			for (int32 I = 0; I < 2; ++I) { if (ChoiceBox[I].bIsValid && ChoiceBox[I].IsInside(FVector2D(MX, MY))) { Sel = I; if (P->WasInputKeyJustPressed(EKeys::LeftMouseButton)) { Choose(I); return; } } }
		}
		if (P && (P->WasInputKeyJustPressed(EKeys::Enter) || P->WasInputKeyJustPressed(EKeys::SpaceBar) || P->WasInputKeyJustPressed(EKeys::E))) { Choose(Sel); }
	}
}

void ALunarFinale::Choose(int32 Option)
{
	if (Phase != EPhase::Choice) { return; }
	if (APlayerController* P = PC()) { P->bShowMouseCursor = false; P->SetInputMode(FInputModeGameOnly()); }
	if (Option == 1) { SetPhase(EPhase::Declined); PT = 100.f; StartLine(4); return; }
	SetPhase(EPhase::Banner);
	if (Voice) { Voice->Stop(); Voice = nullptr; }
	Static = 1.f;
	LunarAudio::Play2D(this, TEXT("SFX_Static_Burst"), 0.8f);
	Pup->SetVisibility(false, true); // sedí v autě
	DoorPivot->SetRelativeRotation(FRotator::ZeroRotator);
}

void ALunarFinale::TickBanner(float Dt)
{
	const float T = PT, Prev = PT - Dt;
	Line = -1;
	// auto se rozjede a narve to do největšího kusu asteroidu
	const float Drive = FMath::Square(FMath::Clamp((T - 0.7f) / 1.1f, 0.f, 1.f));
	CarRoot->SetRelativeLocation(FVector(300.0 * Drive, 0, 0));
	if (FinCrossed(Prev, T, 0.6f)) { LunarAudio::Play2D(this, TEXT("SFX_Veh_Start")); }
	if (FinCrossed(Prev, T, 1.8f))
	{
		LunarAudio::Play2D(this, TEXT("SFX_Asteroid_Impact"), 0.8f);
		LunarFx::Burst(GetWorld(), CarRoot->GetComponentTransform().TransformPosition(FVector(200, 0, 60)), FLinearColor(0.6f, 0.02f, 0.01f), 12);
		LunarFx::Burst(GetWorld(), L(560, 0, 120), FinLava, 10);
		Flash = 0.6f; Shake = 1.6f;
		CarRoot->SetRelativeRotation(FRotator(9.f, 7.f, -3.f));
	}
	Shake = FMath::Max(0.f, Shake - Dt * 0.8f);
	Look(L(330, 1350, 260), L(330, 0, 70), 55.f, FMath::Sin(T * 1.1f) * 0.4f);
	if (FinCrossed(Prev, T, 3.f)) { BannerT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_News_Sting")); }
	if (BannerT >= 0.f) { BannerT += Dt; }
	if (FinCrossed(Prev, T, 11.f)) { EndT = 0.f; ALunarHUD::Achieve(0); if (DroneSnd) { DroneSnd->FadeOut(3.f, 0.f); DroneSnd = nullptr; } }
	if (EndT >= 0.f) { EndT += Dt; }
	if (EndT > 2.f && AdvancePressed()) { Finish(); }
}

void ALunarFinale::Finish()
{
	if (bTestNoReset) { UE_LOG(LogTemp, Display, TEXT("Lunar: finale finish (test, no reset)")); Eco()->FinaleStage = 0; Eco()->SaveToSlot(); return; } // testovací pozice zůstane hratelná znovu
	EndCine();
	ULunarEconomySubsystem* E = Eco();
	E->FinaleStage = 0; E->SaveToSlot(); // odlet: postup zůstává, hra se znovu načte a hráč stojí na startu v hale (BATSIGNAL jde zmáčknout znovu)
	UGameplayStatics::OpenLevel(GetWorld(), FName(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true)));
}

// ---------- kreslení ----------

bool ALunarFinale::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !GEngine) { return bCam; }
	UFont* Font = GEngine->GetLargeFont();
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	auto Txt = [&](const FString& T, float X, float Y, const FLinearColor& Col, float Sc, bool bShadow = true)
	{
		if (bShadow) { H->DrawText(T, FLinearColor(0, 0, 0, Col.A), X + 2 * S, Y + 2 * S, Font, Sc * S); }
		H->DrawText(T, Col, X, Y, Font, Sc * S);
	};
	auto TW = [&](const FString& T, float Sc) { float W = 0.f, Hh = 0.f; H->GetTextSize(T, W, Hh, Font, Sc * S); return W; };
	auto Center = [&](const FString& T, float Y, const FLinearColor& Col, float Sc) { Txt(T, (SX - TW(T, Sc)) * 0.5f, Y, Col, Sc); };

	if (!bCam) // značky ve světě
	{
		const APawn* Me = H->GetOwningPawn();
		if (!Me || !Ped) { return false; }
		auto Mark = [&](const FVector& W, const FString& T, const FLinearColor& Col, float Sc)
		{
			const FVector P = C->Project(W);
			if (P.Z > 0.f) { Txt(T, P.X - TW(T, Sc) * 0.5f, P.Y, Col, Sc); }
		};
		const float DPed = FVector::Dist(Me->GetActorLocation(), Ped->GetComponentLocation());
		if (DPed < 1100.f)
		{
			if (DPed < 300.f && Phase == EPhase::Ready) { Mark(Ped->GetComponentLocation() + FVector(0, 0, 150), TEXT("[E] Stisknout"), FLinearColor(0.9f, 0.9f, 0.9f), 0.55f); } // ostatní nápisy jsou křídou na tabuli
		}
		if (Phase == EPhase::Landed && CarRoot)
		{
			const float D = FVector::Dist(Me->GetActorLocation(), CarRoot->GetComponentLocation());
			if (D > 900.f) { Mark(L(0, 0, 400), FString::Printf(TEXT("v  MÍSTO DOPADU  %.0f m"), D / 100.f), FLinearColor(1.f, 0.45f, 0.1f), 0.7f); }
			else { Mark(L(0, 0, 230), bSeen ? TEXT("[E] Mluvit") : TEXT("[E] Prozkoumat"), FLinearColor(0.95f, 0.95f, 0.95f), 0.65f); }
		}
		if (Flash > 0.f) { H->DrawRect(FLinearColor(1.f, 0.9f, 0.75f, Flash), 0, 0, SX, SY); }
		return false;
	}

	// --- VHS překryv ---
	const float Time = GetWorld()->GetRealTimeSeconds();
	if (Black > 0.f) { H->DrawRect(FLinearColor(0, 0, 0, Black), 0, 0, SX, SY); }
	const float Bar = SY * 0.1f;
	H->DrawRect(FLinearColor::Black, 0, 0, SX, Bar);
	H->DrawRect(FLinearColor::Black, 0, SY - Bar, SX, Bar);
	for (float Y = Bar; Y < SY - Bar; Y += 3.f * S) { H->DrawRect(FLinearColor(0, 0, 0, 0.16f), 0, Y, SX, 1.f * S); } // řádky
	const float Band = FMath::Fmod(Time * 70.f * S, SY);
	H->DrawRect(FLinearColor(1, 1, 1, 0.05f), 0, Band, SX, 7.f * S); // putující pruh stopy
	for (int32 I = 0; I < 70; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, 0.22f), FMath::FRand() * SX, Bar + FMath::FRand() * (SY - 2 * Bar), (1 + FMath::FRand() * 3) * S, 1.f * S); }
	if (Static > 0.f)
	{
		for (int32 I = 0; I < 900; ++I) { const float G = FMath::FRand(); H->DrawRect(FLinearColor(G, G, G, Static), FMath::FRand() * SX, FMath::FRand() * SY, 14.f * S, 4.f * S); }
	}
	if (Flash > 0.f) { H->DrawRect(FLinearColor(1.f, 0.92f, 0.8f, Flash), 0, 0, SX, SY); }
	// OSD videorekordéru
	const FLinearColor Osd(0.92f, 0.95f, 0.9f);
	if (FMath::Fmod(Time, 1.2f) < 0.8f) { Txt(Phase == EPhase::Quake ? TEXT("REC  o") : TEXT("PLAY  >"), 48 * S, Bar + 18 * S, Phase == EPhase::Quake ? FLinearColor(1.f, 0.2f, 0.15f) : Osd, 0.8f); }
	Txt(TEXT("SP"), SX - 110 * S, Bar + 18 * S, Osd, 0.8f);
	const int32 Sec = static_cast<int32>(Phase == EPhase::Quake ? PT : FMath::Fmod(PT, 100.f)) + 13;
	Txt(FString::Printf(TEXT("29. 10. 2026   03:%02d:%02d"), 13 + Sec / 60, Sec % 60), 48 * S, SY - Bar - 46 * S, Osd, 0.7f);

	// titulky (psací stroj)
	if (Line >= 0 && Phase != EPhase::Banner)
	{
		const FString Full = FinLines[Line];
		const FString Shown = Full.Left(FMath::Min(Full.Len(), static_cast<int32>(LineT * FinCharsPerS)));
		const float BW = FMath::Min(SX - 80 * S, 980 * S), BX = (SX - BW) * 0.5f, BY = SY - Bar - 150 * S;
		H->DrawRect(FLinearColor(0, 0, 0, 0.85f), BX, BY, BW, 112 * S);
		for (const FVector4f& R : { FVector4f(BX, BY, BW, 2 * S), FVector4f(BX, BY + 110 * S, BW, 2 * S), FVector4f(BX, BY, 2 * S, 112 * S), FVector4f(BX + BW - 2 * S, BY, 2 * S, 112 * S) }) { H->DrawRect(FLinearColor(0.8f, 0.8f, 0.8f), R.X, R.Y, R.Z, R.W); }
		Txt(FinSpeaker, BX + 18 * S, BY + 10 * S, FLinearColor(0.85f, 0.1f, 0.08f), 0.7f);
		// zalomení: slova do šířky boxu
		TArray<FString> Words; Shown.ParseIntoArray(Words, TEXT(" "));
		FString Row; float Y = BY + 40 * S;
		for (const FString& Wd : Words)
		{
			const FString Try = Row.IsEmpty() ? Wd : Row + TEXT(" ") + Wd;
			if (TW(Try, 0.75f) > BW - 40 * S) { Txt(Row, BX + 18 * S, Y, FLinearColor::White, 0.75f); Y += 32 * S; Row = Wd; }
			else { Row = Try; }
		}
		Txt(Row, BX + 18 * S, Y, FLinearColor::White, 0.75f);
		if (Shown.Len() == Full.Len() && Phase == EPhase::Cutscene && FMath::Fmod(Time, 0.8f) < 0.5f) { Txt(TEXT("[Enter]"), BX + BW - 110 * S, BY + 80 * S, FLinearColor(0.6f, 0.6f, 0.6f), 0.5f); }
	}
	// volba
	ChoiceBox[0].bIsValid = ChoiceBox[1].bIsValid = false;
	if (Phase == EPhase::Choice)
	{
		const TCHAR* Opts[2] = { TEXT("ANO   -   Ascendovat na Marsana"), TEXT("NE    -   Ještě ne") };
		const float BW = 720 * S, BX = (SX - BW) * 0.5f, BY = SY * 0.36f;
		for (int32 I = 0; I < 2; ++I)
		{
			const float Y = BY + I * 62 * S;
			const bool bSel = Sel == I;
			H->DrawRect(bSel ? FLinearColor(0.35f, 0.02f, 0.02f, 0.92f) : FLinearColor(0, 0, 0, 0.85f), BX, Y, BW, 50 * S);
			H->DrawRect(bSel ? FLinearColor(1.f, 0.2f, 0.15f) : FLinearColor(0.5f, 0.5f, 0.5f), BX, Y + 48 * S, BW, 2 * S);
			Txt(FString(bSel ? TEXT("> ") : TEXT("  ")) + Opts[I], BX + 18 * S, Y + 10 * S, bSel ? FLinearColor::White : FLinearColor(0.65f, 0.65f, 0.65f), 0.72f);
			ChoiceBox[I] = FBox2D(FVector2D(BX, Y), FVector2D(BX + BW, Y + 50 * S));
		}
		Center(TEXT("[1] / [2]   nebo šipky a Enter"), BY + 136 * S, FLinearColor(0.55f, 0.55f, 0.55f), 0.5f);
	}
	// mimořádné zprávy
	if (BannerT >= 0.f)
	{
		const float In = FinEase(BannerT / 0.5f);
		const float BY = SY - Bar - 120 * S + (1.f - In) * 200 * S;
		const FLinearColor NewsRed(0.62f, 0.02f, 0.02f), Navy(0.02f, 0.03f, 0.09f);
		H->DrawRect(FLinearColor::White, 0, BY - 64 * S, SX * 0.72f, 62 * S);
		Txt(TEXT("AKCIE TESLY ŠLY KE DNU"), 30 * S, BY - 54 * S, Navy, 1.15f, false);
		Txt(TEXT("-87 %"), SX * 0.72f - 150 * S, BY - 54 * S, NewsRed, 1.15f, false);
		H->DrawRect(NewsRed, 0, BY, SX, 46 * S);
		H->DrawRect(Navy, 0, BY, 260 * S, 46 * S);
		Txt(TEXT("MIMOŘÁDNÉ ZPRÁVY"), 16 * S, BY + 10 * S, FLinearColor::White, 0.7f, false);
		const FString Ticker = TEXT("...a tak jsi to raději narval do asteroidu.     MĚSÍC JE UKLIZENÝ, PRACH ŠEL NA ČIPY.     NA MARSU HLEDAJÍ UKLÍZEČE.     ");
		const float TWid = TW(Ticker, 0.7f);
		const float X0 = 280 * S + SX - FMath::Fmod(BannerT * 160.f * S, TWid + SX);
		Txt(Ticker, X0, BY + 10 * S, FLinearColor::White, 0.7f, false);
		H->DrawRect(Navy, 0, BY, 260 * S, 46 * S); // text jede pod štítkem
		Txt(TEXT("MIMOŘÁDNÉ ZPRÁVY"), 16 * S, BY + 10 * S, FLinearColor::White, 0.7f, false);
		H->DrawRect(NewsRed, SX - 150 * S, Bar + 60 * S, 110 * S, 40 * S);
		Txt(TEXT("ŽIVĚ"), SX - 128 * S, Bar + 66 * S, FLinearColor::White, 0.75f, false);
	}
	if (EndT >= 0.f)
	{
		const float A = FMath::Clamp(EndT / 1.5f, 0.f, 1.f);
		H->DrawRect(FLinearColor(0, 0, 0, A), 0, 0, SX, SY);
		const FLinearColor W(1.f, 1.f, 1.f, A);
		Center(TEXT("KONEC HRY"), SY * 0.36f, W, 2.2f);
		Center(TEXT("Měsíc je uklizený. Mars počká."), SY * 0.36f + 90 * S, FLinearColor(0.75f, 0.75f, 0.75f, A), 0.8f);
		Center(TEXT("Lunar Dust Co."), SY * 0.36f + 140 * S, FLinearColor(0.95f, 0.45f, 0.08f, A), 0.8f);
		if (EndT > 2.f && FMath::Fmod(Time, 1.f) < 0.65f) { Center(TEXT("[Enter]  pokračovat (zpět na základnu)"), SY * 0.75f, FLinearColor(0.6f, 0.6f, 0.6f), 0.6f); }
	}
	return true;
}

// lunar.endtest [shots]: celý konec hry bez hráče. Vysaje Měsíc, stiskne BATSIGNAL, počká na dopad, spustí rozhovor (řádky jedou samy),
// vybere Ascend a dojede na KONEC HRY (save nesmaže). S "shots" (potřebuje grafiku) navíc fotí obrazovku i s překryvem.
#include "UnrealClient.h"
#include "Misc/Paths.h"
static FAutoConsoleCommandWithWorldAndArgs GEndTest(TEXT("lunar.endtest"), TEXT("Headless test of the ending: BATSIGNAL, asteroid, cutscene, ascend"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		if (GIsEditor)
		{
			// v editoru by test hrál konec za hráče (sám mluví, sám vybírá a Enter na konci nic neudělá); ručně se konec hraje přes lunar.cleanall
			if (ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>()) { E->ShowMessage(FText::FromString(TEXT("lunar.endtest je automatický test bez hráče. Konec si zahraješ přes lunar.cleanall (pak BATSIGNAL a E u auta).")), 8.f); }
			return;
		}
		static FTimerHandle H;
		static float T = 0.f, Mark = 0.f;
		static int32 Stage = 0;
		static bool bShots = false;
		T = 0.f; Mark = 0.f; Stage = 0; bShots = Args.Num() > 0 && Args[0] == TEXT("shots");
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			T += 0.1f;
			ALunarFinale* F = ALunarFinale::Get(W);
			ALunarPlanet* P = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: endtest t=%.1f %s phase=%d cam=%d"), T, What, F ? static_cast<int32>(F->Phase) : -1, F ? F->bCam : 0); };
			auto Shot = [&]() { static int32 ShotN = 0; if (bShots) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/end_%02d.png"), ShotN++), true, false); } };
			if (T < 8.f || !F || !P) { if (T > 30.f) { Log(TEXT("no finale")); if (!GIsEditor) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } } return; }
			const float Since = T - Mark;
			switch (Stage)
			{
			case 0: Log(TEXT("start")); P->CleanAllExcept(-1); Mark = T; Stage = 1; break;
			case 1: if (Since > 1.5f) { Log(TEXT("after cleanall (expect 1 = Ready)")); F->TestPress(); Mark = T; Stage = 2; } break;
			case 2:
				if (FMath::IsNearlyEqual(Since, 4.5f, 0.05f) || FMath::IsNearlyEqual(Since, 6.3f, 0.05f)) { Shot(); Log(TEXT("quake shot")); }
				if (Since > 10.5f) { Log(TEXT("after quake (expect 3 = Landed)")); UE_LOG(LogTemp, Display, TEXT("Lunar: endtest stage=%d"), W->GetSubsystem<ULunarEconomySubsystem>()->FinaleStage); F->bAutoAdvance = true; F->TestTalk(); Mark = T; Stage = 3; }
				break;
			case 3:
				for (const float S : { 2.5f, 5.0f, 9.0f, 11.5f, 14.f, 22.f }) { if (FMath::IsNearlyEqual(Since, S, 0.05f)) { Shot(); Log(TEXT("cutscene shot")); } }
				if (F->Phase == ALunarFinale::EPhase::Choice) { Log(TEXT("choice reached")); Shot(); Mark = T; Stage = 4; }
				if (Since > 90.f) { Log(TEXT("TIMEOUT waiting for choice")); if (!GIsEditor) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } }
				break;
			case 4: if (Since > 1.f) { F->bTestNoReset = true; F->Choose(0); Log(TEXT("chose ascend (expect 7 = Banner)")); Mark = T; Stage = 5; } break;
			case 5:
				for (const float S : { 1.9f, 5.f, 13.5f }) { if (FMath::IsNearlyEqual(Since, S, 0.05f)) { Shot(); Log(TEXT("banner shot")); } }
				if (Since > 14.f) { Log(TEXT("end screen")); F->TestFinish(); if (!GIsEditor) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } }
				break;
			}
		}), 0.1f, true);
	}));
