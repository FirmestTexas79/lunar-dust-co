#include "Lunar/LunarBasement.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarEconomySubsystem.h"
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
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"

namespace
{
	const FVector BsHallLiftAt(LunarBase::LiftX, -LunarBase::HallY - 48.0, 0.0);      // výtah za zadní zdí haly (od PoleTop): dveře kabiny v rovině zdi, otevřený k +Y
	const FVector BsCelLiftAt(-305.0, 0.0, 0.0);         // výtah ve sklepě u zadní zdi (od středu podlahy), otevřený k +X
	const FVector BsLenkaAt(215.0, 60.0, 0.0);           // Lenka v kleci
	constexpr double BsCellarDepth = 1800.0;             // sklep leží 18 m pod plošinou (pořád v IsInBase: |z| < 2000)
	const TCHAR* const BsCube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FLinearColor BsSteel(0.09f, 0.10f, 0.12f), BsRusty(0.17f, 0.09f, 0.06f), BsOrange(1.f, 0.38f, 0.04f);
	float BsEase(float T) { T = FMath::Clamp(T, 0.f, 1.f); return T * T * (3.f - 2.f * T); }
	float BsPop(float T) { T = FMath::Clamp(T, 0.f, 1.f) - 1.f; return 1.f + 2.70158f * T * T * T + 1.70158f * T * T; } // vyskočení s přesahem
}

bool ULunarBsCam::ModifyCamera(float DeltaTime, FMinimalViewInfo& POV)
{
	const ALunarBasement* B = Bs.Get();
	if (B && B->bCam) { POV.Location = B->CamLoc; POV.Rotation = B->CamRot; POV.FOV = B->CamFov; }
	return false;
}

void ULunarBsCam::ModifyPostProcess(float DeltaTime, float& Weight, FPostProcessSettings& PP)
{
	const ALunarBasement* B = Bs.Get();
	if (!B || !B->bCam) { return; }
	Weight = 1.f; // VHS jako konec hry: zrno, vinětace, rozjeté barvy
	PP.bOverride_FilmGrainIntensity = true; PP.FilmGrainIntensity = 0.55f;
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.7f;
	PP.bOverride_SceneFringeIntensity = true; PP.SceneFringeIntensity = 1.8f;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(0.8f, 0.8f, 0.8f, 1.f);
	PP.bOverride_MotionBlurAmount = true; PP.MotionBlurAmount = 0.f; // střihy a teleporty by se rozmazaly
}

ALunarBasement::ALunarBasement()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarBasement* ALunarBasement::Get(const UWorld* W)
{
	if (!W) { return nullptr; }
	TActorIterator<ALunarBasement> It(const_cast<UWorld*>(W));
	return It ? *It : nullptr;
}

APlayerController* ALunarBasement::PC() const { return UGameplayStatics::GetPlayerController(this, 0); }
AMyProjectCharacter* ALunarBasement::Player() const { return Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); }
ULunarEconomySubsystem* ALunarBasement::Eco() const { return GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); }
FVector ALunarBasement::HallLiftPos() const { return Hall + BsHallLiftAt; }
FVector ALunarBasement::CellarLiftPos() const { return Cel + BsCelLiftAt; }
FVector ALunarBasement::LenkaPos() const { return Cel + BsLenkaAt; }

UStaticMeshComponent* ALunarBasement::Part(const TCHAR* Mesh, USceneComponent* Parent, FVector Loc, FRotator Rot, FVector Scale, const FLinearColor* Col, float Glow, bool bCollide)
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

static UPointLightComponent* BsMakeLight(AActor* Owner, USceneComponent* Parent, FVector Loc, FLinearColor Col, float Cd, float Radius)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(Owner);
	L->SetupAttachment(Parent); L->SetRelativeLocation(Loc);
	L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(Cd); L->SetAttenuationRadius(Radius); L->SetLightColor(Col); L->SetCastShadows(false);
	L->RegisterComponent();
	return L;
}

// ---------- stavba ----------

void ALunarBasement::Init(ALunarPlanet* InPlanet)
{
	Planet = InPlanet;
	if (!InPlanet) { return; }
	Hall = InPlanet->PoleTop();
	Cel = Hall - FVector(0, 0, BsCellarDepth);
	BuildLift(HallLift, BsHallLiftAt + Hall, 0.0, BsSteel, true);
	BuildCellar();
	if (APlayerController* P = PC(); P && P->PlayerCameraManager)
	{
		if (ULunarBsCam* M = Cast<ULunarBsCam>(P->PlayerCameraManager->AddNewCameraModifier(ULunarBsCam::StaticClass()))) { M->Bs = this; }
	}
}

/** Kabina výtahu: zadní a boční stěna, strop, překlad nad dveřmi a rolovací dveře (zasouvají se nahoru do překladu). Před kabinou je +Y rámce. */
void ALunarBasement::BuildLift(FLift& L, const FVector& Where, double Yaw, const FLinearColor& Col, bool bHall)
{
	USceneComponent* R = NewObject<USceneComponent>(this);
	R->SetupAttachment(RootComponent); R->SetRelativeLocationAndRotation(Where, FRotator(0, Yaw, 0)); R->RegisterComponent();
	L.Root = R;
	Part(BsCube, R, FVector(0, -53, 120), FRotator::ZeroRotator, FVector(1.14f, 0.06f, 2.4f), &Col, 0.f, true);
	for (const float X : { -58.f, 58.f }) { Part(BsCube, R, FVector(X, 0, 120), FRotator::ZeroRotator, FVector(0.06f, 1.12f, 2.4f), &Col, 0.f, true); }
	Part(BsCube, R, FVector(0, 0, 245), FRotator::ZeroRotator, FVector(1.22f, 1.16f, 0.1f), &Col, 0.f, true);
	Part(BsCube, R, FVector(0, 55, 222), FRotator::ZeroRotator, FVector(1.22f, 0.1f, 0.45f), &Col, 0.f, true);
	const FLinearColor Stripe = bHall ? BsOrange : FLinearColor(0.5f, 0.25f, 0.05f);
	Part(BsCube, R, FVector(0, 60.5f, 210), FRotator::ZeroRotator, FVector(1.22f, 0.02f, 0.05f), &Stripe, bHall ? 0.4f : 0.f);
	const FLinearColor Floor = bHall ? FLinearColor(0.2f, 0.2f, 0.22f) : FLinearColor(0.1f, 0.07f, 0.05f);
	Part(BsCube, R, FVector(0, 0, 4), FRotator::ZeroRotator, FVector(1.1f, 1.0f, 0.02f), &Floor);
	const FLinearColor DoorC = bHall ? FLinearColor(0.2f, 0.21f, 0.24f) : FLinearColor(0.22f, 0.12f, 0.08f);
	L.Door = Part(BsCube, R, FVector(0, 49, 100), FRotator::ZeroRotator, FVector(1.1f, 0.04f, 2.f), &DoorC, 0.f, true);
	const FLinearColor DoorStripe = BsOrange;
	if (bHall) { Part(BsCube, L.Door, FVector(0, 0.6f, 0), FRotator::ZeroRotator, FVector(1.f, 1.5f, 0.03f), &DoorStripe, 0.4f); }
	L.Lamp = BsMakeLight(this, R, FVector(0, 0, 215), bHall ? FLinearColor(1.f, 0.85f, 0.6f) : FLinearColor(1.f, 0.55f, 0.25f), 6.f, 420.f);
	L.Lamp->SetVisibility(false);
	L.Open = L.Target = 0.f;
}

void ALunarBasement::BuildCellar()
{
	CelRoot = NewObject<USceneComponent>(this);
	CelRoot->SetupAttachment(RootComponent); CelRoot->SetRelativeLocation(Cel); CelRoot->RegisterComponent();
	const float G[3] = { 0.30f, 0.30f, 0.38f };
	const TCHAR* const Ms[3] = { TEXT("SM_Cellar_Walls"), TEXT("SM_Cellar_Floor"), TEXT("SM_Cellar_Props") };
	for (int32 I = 0; I < 3; ++I)
	{
		UStaticMeshComponent* C = Part(Ms[I], CelRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f), nullptr, 0.f, true);
		if (UMaterialInstanceDynamic* M = C->CreateAndSetMaterialInstanceDynamic(0)) { M->SetScalarParameterValue(TEXT("Glow"), G[I]); }
	}
	BuildLift(CelLift, Cel + BsCelLiftAt, -90.0, BsRusty, false);
	CelLift.Open = CelLift.Target = 1.f;       // dole je výtah otevřený, dokud na něj hráč nenastoupí
	CelLift.Lamp->SetVisibility(true);
	Bulb = BsMakeLight(this, CelRoot, FVector(0, 0, 225), FLinearColor(1.f, 0.78f, 0.45f), 55.f, 1000.f);
	BsMakeLight(this, CelRoot, FVector(120, 0, 235), FLinearColor(0.45f, 0.7f, 1.f), 14.f, 420.f);   // modrá signálka nad klecí

	// Lenka: nohy a sukně, trup s rukama (dýchá), hlava (otáčí se) kolem krku
	Pup = NewObject<USceneComponent>(this);
	Pup->SetupAttachment(CelRoot); Pup->SetRelativeLocationAndRotation(BsLenkaAt, FRotator(0, 180, 0)); Pup->RegisterComponent();
	Body = Part(TEXT("SM_Lenka_Body"), Pup, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.f));
	Torso = Part(TEXT("SM_Lenka_Torso"), Pup, FVector(0, 0, 94), FRotator::ZeroRotator, FVector(1.f));
	Head = Part(TEXT("SM_Lenka_Head"), Torso, FVector(0, 0, 40), FRotator::ZeroRotator, FVector(1.f));
	DressA = Body->CreateAndSetMaterialInstanceDynamic(0);
	DressB = Torso->CreateAndSetMaterialInstanceDynamic(0);
	if (UMaterialInstanceDynamic* M = Head->CreateAndSetMaterialInstanceDynamic(0)) { M->SetScalarParameterValue(TEXT("Glow"), 0.22f); }
}

// ---------- průběh ----------

void ALunarBasement::Unlock()
{
	if (bUnlocked) { return; }
	bUnlocked = true;
	if (Eco()) { Eco()->SetLevel(FName(TEXT("cellar_open")), 1); }
	StartCut(); // poprvé cutscéna, na jejím konci zůstane výtah otevřený
}

bool ALunarBasement::InLift(const FLift& L, const FVector& P) const
{
	if (!L.Root) { return false; }
	const FVector Q = L.Root->GetComponentTransform().InverseTransformPositionNoScale(P);
	return FMath::Abs(Q.X) < 50.f && Q.Y > -45.f && Q.Y < 25.f && Q.Z > -20.f && Q.Z < 260.f;
}

void ALunarBasement::TickLift(FLift& L, float Dt)
{
	if (!L.Door) { return; }
	L.Open = FMath::FInterpConstantTo(L.Open, L.Target, Dt, 1.f / 1.1f);
	const float Hgt = 200.f * (1.f - 0.97f * BsEase(L.Open));              // rolovací dveře: svinou se nahoru
	L.Door->SetRelativeScale3D(FVector(1.1f, 0.04f, Hgt / 100.f));
	L.Door->SetRelativeLocation(FVector(0, 49, 200.f - Hgt * 0.5f));
	L.Door->SetCollisionEnabled(L.Open > 0.5f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	if (L.Lamp) { L.Lamp->SetVisibility(L.Open > 0.05f); }
}

void ALunarBasement::StartRide(ERide R)
{
	Ride = R; RT = 0.f; bMoved = false;
	(R == ERide::Down ? HallLift : CelLift).Target = 0.f;
	LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), R == ERide::Down ? HallLiftPos() : CellarLiftPos(), 0.9f, 2500.f);
	if (APlayerController* P = PC()) { P->SetIgnoreMoveInput(true); P->SetIgnoreLookInput(true); }
}

void ALunarBasement::TickRide(float Dt)
{
	RT += Dt;
	const bool bDown = Ride == ERide::Down;
	FLift& Dst = bDown ? CelLift : HallLift;
	if (RT > 1.3f && !RideSnd) { if (USoundBase* S = LunarAudio::Load(TEXT("SFX_Quake_Loop"))) { RideSnd = UGameplayStatics::SpawnSound2D(this, S, 0.35f); } }
	Black = RT < 2.5f ? BsEase((RT - 1.3f) / 1.0f) : 1.f - BsEase((RT - 2.7f) / 1.1f);
	if (RT >= 2.5f && !bMoved)
	{
		bMoved = true;
		if (AMyProjectCharacter* P = Player(); P && Planet.IsValid())
		{
			const FVector At = Dst.Root->GetComponentLocation();
			const FVector Up = (At - Planet->Center()).GetSafeNormal();
			const FVector Fwd = Dst.Root->GetComponentTransform().TransformVectorNoScale(FVector(0, 1, 0));   // čelem ven z kabiny
			P->SetActorLocationAndRotation(At + Up * 96.0, FRotationMatrix::MakeFromZX(Up, Fwd).ToQuat(), false, nullptr, ETeleportType::TeleportPhysics);
			if (UCharacterMovementComponent* Mv = P->GetCharacterMovement()) { Mv->Velocity = FVector::ZeroVector; }
		}
		Dst.Open = 0.f; Dst.Target = 0.f;
		bNeedLeave = true;
	}
	if (RT >= 3.2f && Dst.Target < 0.5f) { Dst.Target = 1.f; LunarAudio::PlayAt(this, TEXT("SFX_Door_Open"), Dst.Root->GetComponentLocation(), 0.9f, 2500.f); }
	if (RT >= 4.3f)
	{
		Ride = ERide::None; Black = 0.f;
		if (RideSnd) { RideSnd->FadeOut(0.5f, 0.f); RideSnd = nullptr; }
		if (APlayerController* P = PC()) { P->SetIgnoreMoveInput(false); P->SetIgnoreLookInput(false); }
	}
}

// ---------- cutscéna (první odemčení) ----------
// Časy v sekundách. Hala: dveře se otevřou, hráč nastoupí a otočí se, dveře se zavřou, zatmí se. Sklep: dveře se otevřou, hráč vyjde,
// Lenka se otočí a promluví (dvě věty), hráč se otočí, uteče do výtahu, dveře se zavřou, zatmí se. Konec: hráč stojí v hale před otevřeným výtahem.
namespace
{
	constexpr float BsCutDoor1 = 0.4f, BsCutWalkIn = 1.6f, BsCutTurn1 = 3.9f, BsCutClose1 = 4.5f, BsCutDark = 5.2f, BsCutBelow = 6.0f;
	constexpr float BsCutDoor2 = 7.4f, BsCutWalkOut = 8.4f, BsCutLenka = 10.2f, BsCutSay1 = 11.2f, BsCutSay2 = 13.9f;
	constexpr float BsCutFlee = 17.5f, BsCutRun = 17.9f, BsCutClose2 = 18.8f, BsCutDark2 = 19.9f, BsCutBack = 20.7f, BsCutEnd = 21.4f;
	const TCHAR* const BsLine1 = TEXT("Tomáš mě tady zavřel.");
	const TCHAR* const BsLine2 = TEXT("Ten zvrhlík se mnou chce dělat zrzavý děti.");
	float BsSpan(float T, float A, float B) { return BsEase((T - A) / (B - A)); }
}

void ALunarBasement::CutSnd(const TCHAR* Name, float Vol)
{
	LunarAudio::Play2D(this, Name, Vol);
	UE_LOG(LogTemp, Display, TEXT("Lunar: cutsnd frame=%d t=%.3f %s %.2f"), RecFrame, Cut, Name, Vol); // pro zvukovou stopu videa
}

void ALunarBasement::StartCut()
{
	AMyProjectCharacter* P = Player();
	if (!P || !HallLift.Root || !CelLift.Root) { HallLift.Target = 1.f; return; }
	Cut = 0.f; Black = 1.f; Say.Reset(); RecFrame = 0;
	P->SetCine(true, true);
	if (UCharacterMovementComponent* Mv = P->GetCharacterMovement()) { Mv->Velocity = FVector::ZeroVector; Mv->DisableMovement(); }
	if (APlayerController* C = PC()) { C->SetIgnoreMoveInput(true); C->SetIgnoreLookInput(true); }
	PupTurn = 150.f; TgtYaw = 30.f; TgtPitch = -14.f; TgtRoll = 4.f; // Lenka zatím stojí zády, hlavu svěšenou
	HallLift.Open = HallLift.Target = 0.f;
	bCam = true;
	TickCut(0.f);
}

void ALunarBasement::TickCut(float Dt)
{
	const float Prev = Cut;
	Cut += Dt;
	const float T = Cut;
	auto At = [&](float When) { return Prev < When && T >= When; };
	AMyProjectCharacter* P = Player();
	if (!P || !Planet.IsValid()) { Cut = -1.f; bCam = false; return; }
	const FTransform HT = HallLift.Root->GetComponentTransform(), CT = CelLift.Root->GetComponentTransform();
	auto Put = [&](const FTransform& L, const FVector& Local, const FVector& LocalFwd, float Bob, float Lean)
	{
		const FVector W = L.TransformPositionNoScale(Local);
		const FVector Up = (W - Planet->Center()).GetSafeNormal();
		const FQuat Q = FRotationMatrix::MakeFromZX(Up, L.TransformVectorNoScale(LocalFwd)).ToQuat() * FRotator(-Lean, 0.f, 0.f).Quaternion(); // předklon při běhu
		P->SetActorLocationAndRotation(W + Up * (96.0 + Bob), Q, false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* C = PC()) { C->SetControlRotation(Q.Rotator()); }
	};
	auto Look = [&](const FVector& From, const FVector& To, float Fov) { CamLoc = From; CamRot = (To - From).Rotation(); CamFov = Fov; };
	auto Yaw = [](float Deg) { const float R = FMath::DegreesToRadians(Deg); return FVector(FMath::Sin(R), FMath::Cos(R), 0.f); }; // 0 = +Y kabiny (ven), 180 = dovnitř
	auto Walk = [&](float A, float B, float Hz, float Amp) { return (T > A && T < B) ? Amp * FMath::Abs(FMath::Sin((T - A) * PI * Hz)) : 0.f; };

	if (T < BsCutBelow) // ---- hala ----
	{
		Black = 1.f - BsSpan(T, 0.f, 0.5f);
		if (T > BsCutDark) { Black = BsSpan(T, BsCutDark, BsCutBelow - 0.05f); }
		if (At(BsCutDoor1)) { HallLift.Target = 1.f; CutSnd(TEXT("SFX_Door_Open"), 0.9f); }
		if (At(BsCutClose1)) { HallLift.Target = 0.f; CutSnd(TEXT("SFX_Door_Open"), 0.8f); }
		if (At(BsCutDark)) { if (USoundBase* S = LunarAudio::Load(TEXT("SFX_Quake_Loop"))) { RideSnd = UGameplayStatics::SpawnSound2D(this, S, 0.35f); } UE_LOG(LogTemp, Display, TEXT("Lunar: cutsnd frame=%d t=%.3f SFX_Quake_Loop 0.35"), RecFrame, Cut); }
		const float Y = FMath::Lerp(240.f, 0.f, BsSpan(T, BsCutWalkIn, BsCutTurn1));
		Put(HT, FVector(0, Y, 0), Yaw(180.f + 180.f * BsSpan(T, BsCutTurn1, BsCutClose1)), Walk(BsCutWalkIn, BsCutTurn1, 1.7f, 4.f), 0.f);
		const float K = BsSpan(T, 0.f, BsCutBelow);
		Look(HT.TransformPositionNoScale(FMath::Lerp(FVector(-210, 445, 200), FVector(-150, 380, 185), K)), HT.TransformPositionNoScale(FVector(0, 30, 105)), 50.f); // z haly na výtah
	}
	else if (T < BsCutBack) // ---- sklep ----
	{
		if (At(BsCutBelow) || Prev < BsCutBelow) { CelLift.Open = CelLift.Target = 0.f; }
		Black = T < BsCutDark2 ? 1.f - BsSpan(T, BsCutBelow + 1.0f, BsCutBelow + 1.6f) : BsSpan(T, BsCutDark2, BsCutBack - 0.05f);
		if (At(BsCutBelow + 1.0f) && RideSnd) { RideSnd->FadeOut(0.6f, 0.f); RideSnd = nullptr; }
		if (At(BsCutDoor2)) { CelLift.Target = 1.f; CutSnd(TEXT("SFX_Door_Open"), 0.9f); }
		if (At(BsCutSay1)) { Say = BsLine1; CutSnd(TEXT("VO_Lenka1"), 1.f); }
		if (At(BsCutSay1 + 2.0f)) { Say.Reset(); }
		if (At(BsCutSay2)) { Say = BsLine2; CutSnd(TEXT("VO_Lenka2"), 1.f); }
		if (At(BsCutSay2 + 3.4f)) { Say.Reset(); }
		if (At(BsCutClose2)) { CelLift.Target = 0.f; CutSnd(TEXT("SFX_Door_Open"), 0.9f); }
		Talk = (T > BsCutSay1 && T < BsCutSay1 + 1.8f) || (T > BsCutSay2 && T < BsCutSay2 + 3.2f) ? 1.f : 0.f;
		// hráč: ven z kabiny, pak otočka a úprk zpátky
		const float Out = BsSpan(T, BsCutWalkOut, BsCutLenka);
		const float Back = FMath::Clamp((T - BsCutRun) / (BsCutClose2 - 0.15f - BsCutRun), 0.f, 1.f);
		const float Y = FMath::Lerp(0.f, 230.f, Out) - 230.f * Back;
		const float Turn = BsSpan(T, BsCutFlee, BsCutRun);
		const float Bob = Walk(BsCutWalkOut, BsCutLenka, 1.7f, 4.f) + Walk(BsCutRun, BsCutClose2, 3.2f, 7.f);
		Put(CT, FVector(0, Y, 0), Yaw(180.f * Turn), Bob, T > BsCutRun && T < BsCutClose2 ? 14.f : 0.f);
		// Lenka: otočí se tělem k hráči a zvedne hlavu, při úprku ho sleduje
		PupTurn = FMath::Lerp(150.f, 0.f, BsSpan(T, BsCutLenka, BsCutLenka + 0.9f));
		if (T > BsCutLenka + 0.4f && Head && Pup)
		{
			const FVector D = (P->GetActorLocation() - Head->GetComponentLocation()).GetSafeNormal2D();
			TgtYaw = FMath::Clamp(FMath::FindDeltaAngleDegrees(Pup->GetComponentRotation().Yaw, D.Rotation().Yaw), -55.f, 55.f);
			TgtPitch = 2.f; TgtRoll = T > BsCutSay2 ? -5.f : 0.f;
		}
		// záběry
		const FVector Face = LenkaPos() + FVector(0, 0, 148);
		if (T < BsCutLenka) { Look(CT.TransformPositionNoScale(FVector(60, 330, 150)), CT.TransformPositionNoScale(FVector(0, 30, 112)), 55.f); }
		else if (T < BsCutSay2 - 0.3f) { Look(LenkaPos() + FVector(-85, -15, 150), Face + FVector(0, 0, 6), 50.f); }                  // detail Lenky (kamera uvnitř klece, ať nejsou vidět mříže)
		else if (T < BsCutFlee) { Look(CT.TransformPositionNoScale(FVector(-35, 90, 200)), Face - FVector(0, 0, 10), 50.f); }     // přes rameno hráče (lokální -X kabiny = svět +Y, hráč vlevo)
		else { Look(Cel + FVector(95, -175, 165), CT.TransformPositionNoScale(FVector(0, 40, 105)), 58.f); }                         // úprk do výtahu
	}
	else // ---- zpátky v hale, předání ovládání ----
	{
		if (At(BsCutBack))
		{
			Say.Reset(); Talk = 0.f;
			HallLift.Open = 0.f; HallLift.Target = 1.f; CutSnd(TEXT("SFX_Door_Open"), 0.8f);
			Put(HT, FVector(0, 150, 0), Yaw(0.f), 0.f, 0.f);
			bCam = false;
			P->SetCine(false, false);
		}
		Black = 1.f - BsSpan(T, BsCutBack, BsCutEnd);
		if (T >= BsCutEnd)
		{
			Cut = -1.f; Black = 0.f;
			if (UCharacterMovementComponent* Mv = P->GetCharacterMovement()) { Mv->SetMovementMode(MOVE_Walking); }
			if (APlayerController* C = PC()) { C->SetIgnoreMoveInput(false); C->SetIgnoreLookInput(false); }
			Eco()->ShowMessage(FText::FromString(TEXT("Tajný výtah do sklepa zůstal otevřený.")), 4.f); ALunarHUD::Achieve(1);
			UE_LOG(LogTemp, Display, TEXT("Lunar: cellarcut done frames=%d"), RecFrame);
			return;
		}
	}
	if (bRec) { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Cut/f%05d.png"), RecFrame), true, false); }
	++RecFrame;
}

void ALunarBasement::SetPs1(bool bOn)
{
	if (bOn == bPs1) { return; }
	bPs1 = bOn;
	const IConsoleVariable* Gate = IConsoleManager::Get().FindConsoleVariable(TEXT("lunar.ps1"));   // stejný vypínač jako cutscéna konce hry
	const TCHAR* const Names[] = { TEXT("r.ScreenPercentage"), TEXT("r.AntiAliasingMethod"), TEXT("r.Upscale.Quality"), TEXT("r.TemporalAA.Upsampling"), TEXT("r.MotionBlurQuality") };
	const TCHAR* const Want[] = { TEXT("38"), TEXT("0"), TEXT("0"), TEXT("0"), TEXT("0") };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
	{
		IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Names[I]);
		if (!V) { continue; }
		if (bOn && (!Gate || Gate->GetInt() != 0)) { SavedCVars.Add(Names[I], V->GetFloat()); V->Set(Want[I], ECVF_SetByCode); }
		else if (!bOn) { if (const float* Old = SavedCVars.Find(Names[I])) { V->Set(*FString::SanitizeFloat(*Old), ECVF_SetByCode); } }
	}
	if (!bOn) { SavedCVars.Reset(); }
}

void ALunarBasement::TickPuppet(float Dt)
{
	const float T = GetWorld()->GetTimeSeconds();
	if (!Torso || !Head || !Pup) { return; }
	// dýchání: trup se zvedá a nafukuje, hlava se s ním lehce houpe
	const float B = FMath::Sin(T * 2.f * PI * 0.22f);
	Torso->SetRelativeScale3D(FVector(1.f + 0.010f * B, 1.f + 0.014f * B, 1.f + 0.018f * B));
	Pup->SetRelativeRotation(FRotator(0, 180.f + PupTurn + 0.8f * FMath::Sin(T * 0.37f), 0.6f * FMath::Sin(T * 0.29f)));
	// hlava: co pár vteřin nový cíl (zpátky na hráče, do strany, dolů), mezitím plynule
	HeadT -= Dt;
	if (HeadT <= 0.f && !InCut())
	{
		HeadT = FMath::FRandRange(1.8f, 5.2f);
		const AMyProjectCharacter* Me = Player();
		const FVector HeadW = Head->GetComponentLocation();
		const bool bNear = Me && FVector::Dist(Me->GetActorLocation(), HeadW) < 800.f;
		if (bNear && FMath::FRand() < 0.55f)
		{
			const FVector D = (Me->GetActorLocation() - HeadW).GetSafeNormal2D();
			TgtYaw = FMath::Clamp(FMath::FindDeltaAngleDegrees(Pup->GetComponentRotation().Yaw, D.Rotation().Yaw), -55.f, 55.f);
			TgtPitch = FMath::FRandRange(-4.f, 5.f); TgtRoll = FMath::FRandRange(-3.f, 3.f);
		}
		else
		{
			TgtYaw = FMath::FRandRange(-34.f, 34.f);
			TgtPitch = FMath::FRand() < 0.3f ? FMath::FRandRange(-20.f, -12.f) : FMath::FRandRange(-6.f, 6.f);   // občas klopí hlavu
			TgtRoll = FMath::FRandRange(-7.f, 7.f);
		}
	}
	CurYaw = FMath::FInterpTo(CurYaw, TgtYaw, Dt, 2.4f);
	CurPitch = FMath::FInterpTo(CurPitch, TgtPitch, Dt, 2.4f);
	CurRoll = FMath::FInterpTo(CurRoll, TgtRoll, Dt, 2.4f);
	Head->SetRelativeRotation(FRotator(CurPitch + 0.8f * B + Talk * 3.f * FMath::Sin(T * 13.f), CurYaw, CurRoll + Talk * 2.f * FMath::Sin(T * 7.f)));
	// flitry se třpytí: sladěné skoky v lesku šatů
	SparkleT -= Dt;
	if (SparkleT <= 0.f)
	{
		SparkleT = 0.09f;
		Sparkle = 0.06f + 0.5f * FMath::Pow(FMath::FRand(), 3.f);
		if (DressA) { DressA->SetScalarParameterValue(TEXT("Glow"), Sparkle); }
		if (DressB) { DressB->SetScalarParameterValue(TEXT("Glow"), Sparkle); }
	}
}

void ALunarBasement::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Planet.IsValid()) { return; }
	AMyProjectCharacter* Me = Player();
	if (!Me) { return; }
	TickLift(HallLift, Dt);
	TickLift(CelLift, Dt);
	if (!bUnlocked && Eco() && Eco()->GetLevel(FName(TEXT("cellar_open"))) > 0) { bUnlocked = true; } // po načtení hry
	if (!bTapesPlaced && GetWorld()->GetTimeSeconds() > 2.f) { PlaceTapes(); }
	for (int32 I = 0; I < Tapes.Num(); ++I) { if (Tapes[I]) { Tapes[I]->SetVisibility(Eco() && !(Eco()->GetLevel(FName(TEXT("lenka_tapes"))) & (1 << I))); } }
	if (TapeBeacon) { TapeBeacon->SetIntensity(Tapes.IsValidIndex(2) && Tapes[2]->IsVisible() ? 6.f + 5.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.f) : 0.f); }
	if (SayT > 0.f) { SayT -= Dt; Talk = 1.f; if (SayT <= 0.f) { Say.Empty(); Talk = 0.f; } }
	if (Pup && Eco()) { Pup->SetVisibility(!Eco()->GetLevel(FName(TEXT("lenka_free"))), true); }
	TapeSubT -= Dt;
	if (VanishT > -99.f) { VanishT += Dt; } // záporné = Lenka ještě dořekne poslední větu
	if (VanishT >= 0.f) // poslední rozhovor: zhasne, a když se rozsvítí, klec je prázdná
	{
		if (Bulb) { Bulb->SetIntensity(VanishT < 3.2f ? 0.f : 55.f); BulbFlick = 1.f; }
		if (VanishT > 1.5f && Eco() && !Eco()->GetLevel(FName(TEXT("lenka_free")))) { Eco()->SetLevel(FName(TEXT("lenka_free")), 1); Say.Empty(); LunarAudio::Play2D(this, TEXT("SFX_BellNear"), 0.5f, 1.2f); }
		if (VanishT > 3.2f) { VanishT = -100.f; ALunarHUD::Achieve(5); Eco()->ShowMessage(FText::FromString(TEXT("Klec je prázdná. Zamčená zevnitř.")), 5.f); }
	}
	const FVector P = Me->GetActorLocation();
	const FVector Rel = P - Cel;
	bBelow = Rel.Z > -60.0 && Rel.Z < 330.0 && FMath::Abs(Rel.X) < 450.0 && FMath::Abs(Rel.Y) < 350.0;
	SetPs1(bBelow || InCut());
	if (bBelow && !DroneSnd) { if (USoundBase* S = LunarAudio::Load(TEXT("SFX_Cine_Drone_Loop"))) { DroneSnd = UGameplayStatics::SpawnSound2D(this, S, 0.3f); } }
	else if (!bBelow && DroneSnd) { DroneSnd->FadeOut(1.f, 0.f); DroneSnd = nullptr; }
	if (Bulb) // holá žárovka bliká
	{
		BulbFlick -= Dt;
		if (BulbFlick <= 0.f) { BulbFlick = FMath::FRand() < 0.12f ? FMath::FRandRange(0.03f, 0.12f) : FMath::FRandRange(0.4f, 2.5f); Bulb->SetIntensity(BulbFlick < 0.13f ? FMath::FRandRange(6.f, 20.f) : 55.f); }
	}
	if (bBelow) { TickPuppet(Dt); }
	// bublina nad Lenkou: vyskočí, když se hráč přiblíží a dívá se jejím směrem
	const FVector ToHead = (Head ? Head->GetComponentLocation() : LenkaPos()) - P;
	const bool bSee = InCut() ? !Say.IsEmpty() : bBelow && ToHead.Size() < 750.f && FVector::DotProduct(Me->GetActorForwardVector(), ToHead.GetSafeNormal()) > 0.2f;
	BubT = FMath::Clamp(BubT + (bSee ? 1.f : -1.f) * Dt / 0.3f, 0.f, 1.f);
	if (InCut()) { TickCut(Dt); return; }
	if (Ride != ERide::None) { TickRide(Dt); return; }
	if (!Eco() || Eco()->bDriving) { return; }
	const bool bIn = InLift(HallLift, P) || InLift(CelLift, P);
	if (!bIn) { bNeedLeave = false; return; }
	if (bNeedLeave) { return; }
	if (bUnlocked && HallLift.Open > 0.95f && InLift(HallLift, P)) { StartRide(ERide::Down); }
	else if (CelLift.Open > 0.95f && InLift(CelLift, P)) { StartRide(ERide::Up); }
}

void ALunarBasement::EndPlay(const EEndPlayReason::Type Reason)
{
	SetPs1(false);
	bCam = false;
	if (APlayerController* P = PC()) { P->SetIgnoreMoveInput(false); P->SetIgnoreLookInput(false); }
	Super::EndPlay(Reason);
}

// ---------- kreslení ----------

bool ALunarBasement::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!C || !GEngine) { return false; }
	UFont* Font = GEngine->GetLargeFont();
	const float SX = C->SizeX, SY = C->SizeY, S = SY / 720.f;
	auto TW = [&](const FString& T, float Sc) { float W = 0.f, Hh = 0.f; H->GetTextSize(T, W, Hh, Font, Sc * S); return W; };
	auto Txt = [&](const FString& T, float X, float Y, const FLinearColor& Col, float Sc) { H->DrawText(T, FLinearColor(0, 0, 0, Col.A), X + 2 * S, Y + 2 * S, Font, Sc * S); H->DrawText(T, Col, X, Y, Font, Sc * S); };
	const APawn* Me = H->GetOwningPawn();
	if (Me && Ride == ERide::None && !InCut())
	{
		auto Mark = [&](const FVector& W, const FString& T, float Sc)
		{
			const FVector Pr = C->Project(W);
			if (Pr.Z > 0.f) { Txt(T, Pr.X - TW(T, Sc) * 0.5f, Pr.Y, FLinearColor(0.95f, 0.8f, 0.45f), Sc); }
		};
		if (bUnlocked && HallLift.Open > 0.95f && FVector::Dist(Me->GetActorLocation(), HallLiftPos()) < 700.f) { Mark(HallLiftPos() + FVector(0, 0, 270), TEXT("VÝTAH DOLŮ  (vejdi dovnitř)"), 0.6f); }
		if (bBelow && CelLift.Open > 0.95f && FVector::Dist(Me->GetActorLocation(), CellarLiftPos()) < 500.f) { Mark(CellarLiftPos() + FVector(0, 0, 270), TEXT("VÝTAH NAHORU"), 0.6f); }
	}
	if (BubT > 0.01f && Head && Pup && Pup->IsVisible()) // bublina: tvrdé hrany, bílá s černým rámem a schodovitým ocáskem jako ve hrách z PS1
	{
		const FVector Pr = C->Project(Head->GetComponentLocation() + FVector(0, 0, 34));
		if (Pr.Z > 0.f)
		{
			const FString Msg = Say.IsEmpty() ? FString(TEXT("Tomáš mě tady zavřel.  [E]")) : Say;
			const float Sc = BsPop(BubT) * (InCut() ? 1.7f : 1.f), Ts = 0.62f * Sc; // v cutscéně větší, ať se dá číst
			const float W = TW(Msg, 0.62f) * Sc + 34.f * S * Sc, Hh = 46.f * S * Sc;
			const float X = Pr.X - W * 0.5f, Y = FMath::Max(Pr.Y - Hh - 22.f * S * Sc + 2.f * S * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 3.f), InCut() ? SY * 0.11f + 12.f * S : 0.f); // v cutscéně pod černým pruhem
			const FLinearColor Ink(0.02f, 0.02f, 0.03f), Paper(0.97f, 0.97f, 0.9f);
			const float B = 3.f * S;
			H->DrawRect(Ink, X - B, Y - B, W + 2 * B, Hh + 2 * B);
			H->DrawRect(Paper, X, Y, W, Hh);
			const float CX = Pr.X - 6.f * S;                         // ocásek: tři stupínky
			H->DrawRect(Ink, CX - B, Y + Hh, 18.f * S + 2 * B, 6.f * S + B); H->DrawRect(Paper, CX, Y + Hh - B, 18.f * S, 6.f * S + B);
			H->DrawRect(Ink, CX - B, Y + Hh + 6.f * S, 12.f * S + 2 * B, 6.f * S + B); H->DrawRect(Paper, CX, Y + Hh + 5.f * S, 12.f * S, 7.f * S);
			H->DrawRect(Ink, CX - B, Y + Hh + 12.f * S, 6.f * S + 2 * B, 6.f * S + B); H->DrawRect(Paper, CX, Y + Hh + 11.f * S, 6.f * S, 7.f * S);
			H->DrawText(Msg, Ink, X + 17.f * S * Sc, Y + 6.f * S * Sc, Font, Ts * S);
		}
	}
	if (TapeSubT > 0.f && !TapeSub.IsEmpty()) // titulky kazety dole
	{
		TArray<FString> Words; TapeSub.ParseIntoArray(Words, TEXT(" "));
		TArray<FString> Lines; FString Ln;
		for (const FString& Wd : Words) { const FString Tr = Ln.IsEmpty() ? Wd : Ln + TEXT(" ") + Wd; if (TW(Tr, 0.62f) > SX * 0.62f && !Ln.IsEmpty()) { Lines.Add(Ln); Ln = Wd; } else { Ln = Tr; } }
		if (!Ln.IsEmpty()) { Lines.Add(Ln); }
		float Yy = SY - 210 * S - Lines.Num() * 26 * S;
		for (const FString& L2 : Lines) { Txt(L2, (SX - TW(L2, 0.62f)) * 0.5f, Yy, FLinearColor(0.95f, 0.9f, 0.75f), 0.62f); Yy += 26 * S; }
	}
	if (InCut()) { const float Bar = SY * 0.11f; H->DrawRect(FLinearColor::Black, 0, 0, SX, Bar); H->DrawRect(FLinearColor::Black, 0, SY - Bar, SX, Bar); }
	if (Black > 0.001f) { H->DrawRect(FLinearColor(0, 0, 0, Black), 0, 0, SX, SY); }
	return Black > 0.98f || InCut();
}

// lunar.cellartest [shots]: tajný sklep bez hráče. Použije stanice ve správném pořadí, vejde do výtahu, v klidu se rozhlédne po sklepě,
// vrátí se nahoru. Loguje polohy (podlaha, výška) a otočení hlavy Lenky; s "shots" fotí obrazovku (potřebuje grafiku).
#include "UnrealClient.h"
static FAutoConsoleCommandWithWorldAndArgs GCellarTest(TEXT("lunar.cellartest"), TEXT("Headless test of the secret basement: sequence, elevator, Lenka, back"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H;
		static float T = 0.f, Mark = 0.f, MinYaw = 0.f, MaxYaw = 0.f;
		static int32 Stage = 0;
		static bool bShots = false;
		T = 0.f; Mark = 0.f; Stage = 0; MinYaw = MaxYaw = 0.f; bShots = Args.Num() > 0 && Args[0] == TEXT("shots");
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			T += 0.1f;
			ALunarBasement* B = ALunarBasement::Get(W);
			AMyProjectCharacter* P = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			auto Shot = [&]() { if (bShots) { FScreenshotRequest::RequestScreenshot(FString(), true, false); } };
			auto Put = [&](const FVector& At, const FVector& Fwd) // hráč na místo, čelem Fwd
			{
				const FVector Up = (At - Pl->Center()).GetSafeNormal();
				P->SetActorLocationAndRotation(At + Up * 96.0, FRotationMatrix::MakeFromZX(Up, Fwd).ToQuat(), false, nullptr, ETeleportType::TeleportPhysics);
				if (UCharacterMovementComponent* Mv = P->GetCharacterMovement()) { Mv->Velocity = FVector::ZeroVector; }
			};
			auto Log = [&](const TCHAR* What)
			{
				const FVector Rel = P ? P->GetActorLocation() - Pl->GetActorLocation() - FVector(0, 0, Pl->Radius) : FVector::ZeroVector;
				UE_LOG(LogTemp, Display, TEXT("Lunar: cellartest t=%.1f %s unlocked=%d below=%d relPole=(%.0f,%.0f,%.0f) ground=%d"), T, What, B ? B->bUnlocked : -1, B ? B->IsBelow() : -1, Rel.X, Rel.Y, Rel.Z,
					P && P->GetCharacterMovement() ? P->GetCharacterMovement()->IsMovingOnGround() : -1);
			};
			if (T < 8.f || !B || !P || !Pl) { if (T > 30.f) { UE_LOG(LogTemp, Display, TEXT("Lunar: cellartest no basement actor")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } return; }
			const float Since = T - Mark;
			if (Stage >= 3 && Stage <= 4) { MinYaw = FMath::Min(MinYaw, B->HeadYaw()); MaxYaw = FMath::Max(MaxYaw, B->HeadYaw()); }
			switch (Stage)
			{
			case 0: Log(TEXT("start (hall)")); B->TestSequence(); Log(TEXT("right order (expect unlocked=1)")); Mark = T; Stage = 1; break;
			case 1: if (Since > 2.0f && !B->InCut()) { Put(B->HallLiftPos(), FVector(0, 1, 0)); Log(TEXT("stepped into the hall lift")); Mark = T; Stage = 2; } break;
			case 2: if (Since > 5.5f) { Log(TEXT("after ride down (expect below=1, ground=1)")); Put(B->CellarLiftPos() + FVector(320, 60, 0), FVector(1, 0, 0)); Shot(); Mark = T; Stage = 3; } break;
			case 3:
				if (FMath::IsNearlyEqual(Since, 1.5f, 0.05f) || FMath::IsNearlyEqual(Since, 4.0f, 0.05f)) { Shot(); Log(TEXT("looking at Lenka")); }
				if (Since > 12.f) { UE_LOG(LogTemp, Display, TEXT("Lunar: cellartest head yaw range %.1f .. %.1f (expect it moved)"), MinYaw, MaxYaw); Put(B->CellarLiftPos(), FVector(1, 0, 0)); Mark = T; Stage = 4; }
				break;
			case 4: if (Since > 6.f) { Log(TEXT("after ride up (expect below=0)")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } break;
			}
		}), 0.1f, true);
	}));

// lunar.cellarcut [rec]: spustí cutscénu prvního odemčení. S "rec" běž s -benchmark -fps=30 (pevný krok 1/30 s): každý snímek jde do
// Saved/Screenshots/.../Cut/fNNNNN.png a log má časy zvuků (Lunar: cutsnd) pro zvukovou stopu videa. Na konci hru ukončí.
static FAutoConsoleCommandWithWorldAndArgs GCellarCut(TEXT("lunar.cellarcut"), TEXT("Plays the secret basement cutscene; 'rec' saves every frame"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H;
		static float T = 0.f;
		static bool bRecArg = false, bStarted = false;
		T = 0.f; bStarted = false; bRecArg = Args.Num() > 0 && Args[0] == TEXT("rec");
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W]()
		{
			T += 0.1f;
			ALunarBasement* B = ALunarBasement::Get(W);
			if (T < 8.f || !B) { if (T > 30.f) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } return; }
			if (!bStarted) { bStarted = true; B->bRec = bRecArg; B->TestSequence(); UE_LOG(LogTemp, Display, TEXT("Lunar: cellarcut start incut=%d"), B->InCut()); return; }
			if (!B->InCut())
			{
				const APawn* P = UGameplayStatics::GetPlayerPawn(W, 0);
				UE_LOG(LogTemp, Display, TEXT("Lunar: cellarcut end distToHallLift=%.0f unlocked=%d"), P ? FVector::Dist(P->GetActorLocation(), B->HallLiftPos()) : -1.f, B->bUnlocked);
				if (!GIsEditor) { FPlatformMisc::RequestExit(false); }
			}
		}), 0.1f, true);
	}));

// ---------- Lenčin příběh: kazety a rozhovory ----------
namespace
{
	const FName BsTapes(TEXT("lenka_tapes")), BsTalk(TEXT("lenka_talk")), BsFree(TEXT("lenka_free"));
	const TCHAR* const BsLinesA[] = { TEXT("Ty nejsi Tomáš."), TEXT("Ty jsi ten nový uklízeč. Ten poslední."), TEXT("Tomáš byl správce. Odletěl poslední raketou a mě nechal tady."),
		TEXT("Všechno jsem si nahrávala na kazety. Schoval je, ale špatně."), TEXT("Jedna je v garáži. Jedna v hale u výtahu. Jedna venku, kde svítí modrá.") };
	const TCHAR* const BsLinesB[] = { TEXT("Už jsi slyšel ten zvon na pásku?"), TEXT("Nezpívala jsem pro horníky. Zpívala jsem pro něj."), TEXT("Pořád ti chybí kazety. Garáž, hala, modré světlo venku.") };
	const TCHAR* const BsLinesC[] = { TEXT("Tak teď víš, proč prach nikdy nedojde."), TEXT("Ten prach byli lidi. Horníci. Tomášova směna."),
		TEXT("Já jsem zpívala dál. Proto ze mě nezbyl prach."), TEXT("Zvoní pro tebe. Víš to, viď?"), TEXT("Díky, že jsi poslouchal. Zhasni.") };
	const TCHAR* const BsTapeTx[3] = {
		TEXT("„Den 212. Lenka zase zpívá. Ten zvon jde i z vypnutých repráků. Vedení říká izolovat. Klec je ve sklepě. Promiň, Leni.“ (správce Tomáš)"),
		TEXT("„Kdo ho slyší, začne zapomínat. Nejdřív jména. Pak tváře. Nakonec je z něj jen prach na podlaze a nikdo neví, kdo to byl. Zpívám, abych nezapomněla.“ (Lenka)"),
		TEXT("„Poslední raketa odlétá prázdná. Směna neodletěla. Směna je pryč. Firma pošle uklízeče, aby po nás zametl. Neříkejte mu, co zametá.“ (správce Tomáš)") };
}

const TCHAR* ALunarBasement::TapeText(int32 I) { return BsTapeTx[FMath::Clamp(I, 0, 2)]; }
int32 ALunarBasement::TapeCount() const { const int32 M = Eco() ? Eco()->GetLevel(BsTapes) : 0; return (M & 1) + ((M >> 1) & 1) + ((M >> 2) & 1); }
FVector ALunarBasement::TapePos(int32 I) const { return Tapes.IsValidIndex(I) && Tapes[I] ? Tapes[I]->GetComponentLocation() : FVector::ZeroVector; }

void ALunarBasement::PlaceTapes()
{
	bTapesPlaced = true;
	const ALunarPlanet* Pl = Planet.Get();
	if (!Pl) { return; }
	const FVector Pole = Pl->PoleTop();
	// garáž (uvnitř u zadní stěny, otočená o 90°), hala u tajného výtahu, venku na pláni za hranou plošiny
	const FVector Spots[3] = { Pole + LunarBase::Garage + FRotator(0, 90, 0).RotateVector(FVector(-330.0, 300.0, 0.0)),
		Pole + FVector(LunarBase::LiftX - 180.0, -LunarBase::HallY + 70.0, 0.0), Pl->SurfacePoint((Pole + FVector(5200.0, -2600.0, 0.0) - Pl->Center()).GetSafeNormal()) };
	for (int32 I = 0; I < 3; ++I)
	{
		FVector At = Spots[I];
		FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(LunarTape), true, Player());
		const FVector Up = (At - Pl->Center()).GetSafeNormal();
		if (GetWorld()->LineTraceSingleByChannel(H, At + Up * 400.0, At - Up * 600.0, ECC_Visibility, Q)) { At = H.ImpactPoint; }
		USceneComponent* R = NewObject<USceneComponent>(this); R->SetupAttachment(RootComponent); R->RegisterComponent();
		R->SetWorldLocationAndRotation(At + Up * 2.0, FRotationMatrix::MakeFromZX(Up, FVector::ForwardVector).Rotator() + FRotator(0, 31.f * I, 0));
		const FLinearColor Dark(0.03f, 0.03f, 0.035f), Label(0.95f, 0.9f, 0.75f);
		UStaticMeshComponent* T = Part(BsCube, R, FVector(0, 0, 1.2f), FRotator::ZeroRotator, FVector(0.2f, 0.13f, 0.05f), &Dark);
		Part(BsCube, T, FVector(0, 0, 51), FRotator::ZeroRotator, FVector(0.8f, 0.55f, 0.1f), &Label, 0.4f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part(BsCube, T, FVector(0, 0, 53), FRotator::ZeroRotator, FVector(0.5f, 0.18f, 0.08f), &Dark)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tapes.Add(T);
		UPointLightComponent* G = NewObject<UPointLightComponent>(this); // teplý odlesk: kazeta jde zahlédnout
		G->SetupAttachment(T); G->SetRelativeLocation(FVector(0, 0, 400)); G->SetIntensityUnits(ELightUnits::Candelas); G->SetIntensity(2.f);
		G->SetAttenuationRadius(160.f); G->SetLightColor(FLinearColor(1.f, 0.8f, 0.5f)); G->SetCastShadows(false); G->RegisterComponent();
		if (I == 2) // venku: modré světlo, ať jde najít v noci
		{
			TapeBeacon = NewObject<UPointLightComponent>(this);
			TapeBeacon->SetupAttachment(R); TapeBeacon->SetRelativeLocation(FVector(0, 0, 60)); TapeBeacon->SetIntensityUnits(ELightUnits::Candelas);
			TapeBeacon->SetLightColor(FLinearColor(0.25f, 0.45f, 1.f)); TapeBeacon->SetAttenuationRadius(900.f); TapeBeacon->SetCastShadows(false); TapeBeacon->RegisterComponent();
		}
	}
}

bool ALunarBasement::LorePrompt(const FVector& P, FVector& At, FString& Label) const
{
	const ULunarEconomySubsystem* E = Eco();
	if (!E || !bUnlocked) { return false; }
	for (int32 I = 0; I < Tapes.Num(); ++I)
	{
		if (Tapes[I] && Tapes[I]->IsVisible() && FVector::Dist(P, Tapes[I]->GetComponentLocation()) < 260.f) { At = Tapes[I]->GetComponentLocation() + (Tapes[I]->GetComponentLocation() - Planet->Center()).GetSafeNormal() * 30.0; Label = TEXT("Sebrat kazetu"); return true; }
	}
	if (bBelow && !E->GetLevel(BsFree) && VanishT < -99.f && Head && FVector::Dist(P, LenkaPos()) < 330.f) { At = Head->GetComponentLocation() + FVector(0, 0, 70); Label = TEXT("Mluvit s Lenkou"); return true; }
	return false;
}

bool ALunarBasement::UseLore(const FVector& P)
{
	ULunarEconomySubsystem* E = Eco();
	FVector At; FString Label;
	if (!E || !LorePrompt(P, At, Label)) { return false; }
	if (Label.StartsWith(TEXT("Sebrat")))
	{
		for (int32 I = 0; I < Tapes.Num(); ++I)
		{
			if (Tapes[I] && Tapes[I]->IsVisible() && FVector::Dist(P, Tapes[I]->GetComponentLocation()) < 260.f)
			{
				E->SetLevel(BsTapes, E->GetLevel(BsTapes) | (1 << I));
				LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 1.6f);
				LunarAudio::Play2D(this, TEXT("SFX_Radio_Static"), 0.5f, 0.9f);
				const FString Vo = FString::Printf(TEXT("VO_Tape_%d"), I + 1);
				LunarAudio::Play2D(this, *Vo, 1.f);
				USoundBase* VS = LunarAudio::Load(*Vo);
				TapeSub = BsTapeTx[I]; TapeSubT = VS ? VS->GetDuration() + 1.f : 9.f;
				E->ShowMessage(FText::FromString(FString::Printf(TEXT("Kazeta %d/3. Přepis je v deníku [J]."), TapeCount())), 5.f, TEXT("blip_ghost"));
				return true;
			}
		}
		return false;
	}
	// rozhovor: každé E další věta; co říká, záleží na kazetách
	const int32 N = TapeCount(), Stage = E->GetLevel(BsTalk) == 0 ? 0 : (N < 3 ? 1 : 2);
	const TCHAR* const* L = Stage == 0 ? BsLinesA : Stage == 1 ? BsLinesB : BsLinesC;
	const int32 Cnt = static_cast<int32>(Stage == 0 ? UE_ARRAY_COUNT(BsLinesA) : Stage == 1 ? UE_ARRAY_COUNT(BsLinesB) : UE_ARRAY_COUNT(BsLinesC));
	if (LineIdx >= Cnt) { LineIdx = Stage == 1 ? 0 : Cnt - 1; }
	Say = L[LineIdx]; SayT = 4.5f; BubT = 0.f;
	{
		const FString Vo = FString::Printf(TEXT("VO_Lenka%c_%d"), Stage == 0 ? TEXT('A') : Stage == 1 ? TEXT('B') : TEXT('C'), LineIdx + 1);
		if (USoundBase* VS = LunarAudio::Load(*Vo)) { LunarAudio::PlayAt(this, *Vo, Head->GetComponentLocation(), 1.f, 1800.f); SayT = FMath::Max(2.5f, VS->GetDuration() + 0.8f); }
		else { LunarAudio::Play2D(this, TEXT("blip_ghost"), 0.6f, 0.8f + 0.1f * LineIdx); }
	}
	if (Stage == 0 && LineIdx == Cnt - 1) { E->SetLevel(BsTalk, 1); LineIdx = -1; }
	if (Stage == 2 && LineIdx == Cnt - 1) { VanishT = -SayT + 1.f; } // dořekne „Zhasni“, pak tma
	++LineIdx;
	return true;
}

// lunar.loretest [shot]: Lenčin příběh bez hráče. Odemkne sklep, sebere tři kazety (snímky u nich), sjede k Lence, projde všechny rozhovory,
// počká na prázdnou klec a otevře deník (snímek). Loguje stav úrovní.
#include "Lunar/LunarDiary.h"
static FAutoConsoleCommandWithWorldAndArgs GLoreTest(TEXT("lunar.loretest"), TEXT("Headless test of Lenka's story and the diary"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1;
		static int32 N = 0;
		static bool bShot = false;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarBasement* B = ALunarBasement::Get(W);
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			APlayerController* PC = W->GetFirstPlayerController();
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			if (!B || !E || !Me) { UE_LOG(LogTemp, Display, TEXT("Lunar: loretest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Shot = [&](const TCHAR* Nm) { if (bShot) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/lore_%02d_%s.png"), N, Nm), true, false); } };
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: loretest t=%d %s unlocked=%d tapes=%d talk=%d free=%d diary=%d below=%d"), N, What, B->bUnlocked, E->GetLevel(TEXT("lenka_tapes")), E->GetLevel(TEXT("lenka_talk")), E->GetLevel(TEXT("lenka_free")), E->GetLevel(TEXT("diary")), B->IsBelow()); };
			auto Look = [&](const FVector& From, const FVector& To) { Me->SetActorLocation(From); PC->SetControlRotation((To - From).Rotation()); Me->SetActorRotation(FRotator(0, (To - From).Rotation().Yaw, 0)); };
			if (N == 1) { for (const TCHAR* L : { TEXT("lenka_tapes"), TEXT("lenka_talk"), TEXT("lenka_free") }) { E->SetLevel(L, 0); } E->SetLevel(TEXT("cellar_open"), 1); Log(TEXT("reset")); }
			if (N == 3 || N == 6 || N == 9) // ke kazetě: snímek, sebrat
			{
				const int32 I = (N - 3) / 3; const FVector T = B->TapePos(I);
				Look(T + FVector(-160, -60, 120), T); Log(*FString::Printf(TEXT("at tape %d (%.0f,%.0f,%.0f)"), I, T.X, T.Y, T.Z)); Shot(*FString::Printf(TEXT("tape%d"), I));
			}
			if (N == 4 || N == 7 || N == 10) { const bool bOk = B->UseLore(Me->GetActorLocation()); Log(bOk ? TEXT("took tape") : TEXT("tape FAILED")); }
			if (N == 12) { Look(B->LenkaPos() + FVector(-230, -40, 100), B->LenkaPos() + FVector(0, 0, 150)); Log(TEXT("cellar")); }
			if (N >= 14 && N <= 32 && N % 2 == 0) { const bool bOk = B->UseLore(Me->GetActorLocation()); Log(bOk ? TEXT("talk") : TEXT("no talk")); if (N == 14 || N == 24) { Shot(TEXT("talk")); } }
			if (N == 37) { Log(TEXT("after vanish")); Shot(TEXT("empty")); }
			if (N == 38) { if (ALunarDiary* D = ALunarDiary::Get(W)) { D->bOpen = true; } Log(TEXT("diary")); Shot(TEXT("diary")); }
			if (N == 40) { if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H1); } }
		}), 1.f, true, 4.f);
	}));
