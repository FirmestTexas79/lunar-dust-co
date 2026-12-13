// Copyright Epic Games, Inc. All Rights Reserved.

#include "MyProjectCharacter.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Lunar/LunarGod.h"
#include "Lunar/LunarHomeDust.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/LunarVending.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarSettings.h"
#include "Lunar/LunarFinale.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarArmory.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarNest.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MyProject.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Lunar/DustZone.h"
#include "Lunar/DustDepot.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarTerrain.h"
#include "Lunar/LunarTypes.h"
#include "Components/PointLightComponent.h"
#include "Lunar/QuestGiver.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarFactory.h"
#include "Lunar/AutomationUnit.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarBalance.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Lunar/LunarDig.h"

// E na tanker na pásu: sebere ho do batohu (nebo do vozidla); vrátí kg
static double PickTanker(ULunarEconomySubsystem* Eco, const FVector& Aim)
{
	if (!Eco || !Eco->GetWorld()) { return 0.0; }
	for (ALunarBelts* Bl : TActorRange<ALunarBelts>(Eco->GetWorld())) { const double Got = Eco->AddDust(Bl->TakeCanister(Aim, Eco->GetInventoryCapacity() - Eco->GetInventory())); if (Got > 0.0) { return Got; } }
	return 0.0;
}

AMyProjectCharacter::AMyProjectCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(GetCapsuleComponent()); // eyes on the capsule: the animated arms/body are hidden (they jerked the view)
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 64.0f), FRotator::ZeroRotator);
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Held vacuum. The Blender nozzle ends up on -Y in Unreal, so yaw 90 turns it forward. ponytail: fixed hand offset, tune by eye.
	VacuumMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Vacuum"));
	VacuumMesh->SetupAttachment(FirstPersonCameraComponent);
	VacuumMesh->SetRelativeLocationAndRotation(FVector(48.f, 22.f, -9.f), FRotator(0.f, 90.f, 0.f));
	VacuumMesh->SetOnlyOwnerSee(true);
	VacuumMesh->SetCollisionProfileName(FName("NoCollision"));
	VacuumMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VacuumAsset(TEXT("/Game/Art/Meshes/SM_Vacuum.SM_Vacuum"));
	if (VacuumAsset.Succeeded()) { VacuumMesh->SetStaticMesh(VacuumAsset.Object); }

	CanisterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Canister"));
	CanisterMesh->SetupAttachment(FirstPersonCameraComponent);
	CanisterMesh->SetRelativeLocation(FVector(85.f, 0.f, -62.f));
	CanisterMesh->SetRelativeScale3D(FVector(1.f)); // kanystr 50 x 70 cm (SM_Canister, Tools/make_canister_blender.py)
	CanisterMesh->SetCollisionProfileName(FName("NoCollision"));
	CanisterMesh->SetCastShadow(false);
	CanisterMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CanAsset(TEXT("/Game/Art/Meshes/SM_Canister.SM_Canister"));
	if (CanAsset.Succeeded()) { CanisterMesh->SetStaticMesh(CanAsset.Object); }

	// The player is the astronaut. ponytail: a static model, no animation; scaled so the helmet top is at the capsule top.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AstronautBody"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetRelativeLocation(FVector(0.f, 0.f, -88.f));
	Body->SetRelativeScale3D(FVector(0.85f));
	Body->SetCollisionProfileName(FName("NoCollision"));
	Body->SetOwnerNoSee(true); // first person: you do not see your own head, only the shadow
	Body->bCastHiddenShadow = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> AstroAsset(TEXT("/Game/Art/Meshes/SM_Astronaut.SM_Astronaut"));
	if (AstroAsset.Succeeded()) { Body->SetStaticMesh(AstroAsset.Object); }

	// First-person arms: SM_ArmFP (50 cm sleeve and glove along +X, origin at the shoulder), stretched from the shoulder to the hand each tick.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArmAsset(TEXT("/Game/Art/Meshes/SM_ArmFP.SM_ArmFP"));
	for (UStaticMeshComponent** A : { &ArmR, &ArmL })
	{
		*A = CreateDefaultSubobject<UStaticMeshComponent>(A == &ArmR ? TEXT("ArmR") : TEXT("ArmL"));
		(*A)->SetupAttachment(FirstPersonCameraComponent);
		(*A)->SetOnlyOwnerSee(true);
		(*A)->SetCollisionProfileName(FName("NoCollision"));
		(*A)->SetCastShadow(false);
		(*A)->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
		if (ArmAsset.Succeeded()) { (*A)->SetStaticMesh(ArmAsset.Object); }
	}

	VacuumSound = CreateDefaultSubobject<UAudioComponent>(TEXT("VacuumSound"));
	VacuumSound->SetupAttachment(VacuumMesh);
	VacuumSound->SetAutoActivate(false);
	VacuumSound->SetVolumeMultiplier(0.55f);
	VacuumFx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("VacuumFx"));
	VacuumFx->SetupAttachment(VacuumMesh);
	VacuumFx->SetAutoActivate(false);

	// Dust motes (engine spheres, one shared dust-coloured material set in BeginPlay).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MoteMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Motes.SetNum(FxPool);
	for (int32 i = 0; i < FxPool; ++i)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Mote%d"), i));
		C->SetupAttachment(RootComponent);
		C->SetCollisionProfileName(FName("NoCollision"));
		C->SetCastShadow(false);
		C->SetVisibility(false);
		if (MoteMesh.Succeeded()) { C->SetStaticMesh(MoteMesh.Object); }
		Fx.Add(C);
	}

	Headlamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Headlamp"));
	Headlamp->SetupAttachment(FirstPersonCameraComponent);
	Headlamp->SetIntensity(3000.f);
	Headlamp->SetAttenuationRadius(1400.f);
	Headlamp->SetCastShadows(false);
	Headlamp->SetVisibility(false);

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 88.0f); // 1.76 m: the base doors are ~2.3 m with a 30 cm sill, step-up (35) + capsule must fit under the header
	GetCharacterMovement()->MaxStepHeight = 35.f;

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	// Moon: 1.62 / 9.81 of Earth gravity; jump tuned so a jump is ~2.8 m (ponytail: tune in BP if it feels off)
	GetCharacterMovement()->GravityScale = 0.165f;
	GetCharacterMovement()->JumpZVelocity = 180.f;   // asi 1 m vysoko (300 = skoro 3 m)

	PrimaryActorTick.bCanEverTick = true;
}

void AMyProjectCharacter::BeginPlay()
{
	Super::BeginPlay();
	for (USkeletalMeshComponent* M : { FirstPersonMesh, GetMesh() }) { if (M) { M->SetVisibility(false); M->SetComponentTickEnabled(false); } } // no mannequin
	VacuumSound->SetSound(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX_VacuumLoop.SFX_VacuumLoop")));
	if (UNiagaraSystem* Sys = GetDefault<ULunarEconomySettings>()->VacuumEffect.LoadSynchronous()) { VacuumFx->SetAsset(Sys); bNiagara = true; }
	if (Fx.Num() > 0) { LunarVisual::Tint(Fx[0], LunarVisual::Dust); }
	for (UStaticMeshComponent* C : Fx) { if (C && C != Fx[0]) { C->SetMaterial(0, Fx[0]->GetMaterial(0)); } }
}

void AMyProjectCharacter::PoseArms()
{
	auto Reach = [](UStaticMeshComponent* Arm, const FVector& Shoulder, const FVector& Hand)
	{
		const FVector D = Hand - Shoulder;
		Arm->SetRelativeLocationAndRotation(Shoulder, D.Rotation());
		Arm->SetRelativeScale3D(FVector(FMath::Max(0.2, D.Size() / 50.0), 0.5, 0.5)); // slimmer: at 1.0 the sleeve filled a quarter of the screen
	};
	// right hand on the tool (follows its shake and swing), left hand resting forward; with an item in hand (slots 4-6) both rest
	const FVector Grip = bBrushOn ? FVector(BrushRoot->GetRelativeLocation()) + FVector(4.f, 0.f, 2.f) : Tool < 3 ? FVector(VacuumMesh->GetRelativeLocation()) + FVector(0.f, 0.f, 4.f) : FVector(48.f, 16.f, -5.f);
	Reach(ArmR, FVector(-12.f, 30.f, -46.f), Grip);
	if (SwipeT >= 0.f) // setřesení skákačů: pravá ruka přejede zprava doleva přes hledí
	{
		const float K = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(SwipeT / 0.45f, 0.f, 1.f));
		const float Lift = FMath::Sin(PI * FMath::Clamp(SwipeT / 0.55f, 0.f, 1.f));
		ArmR->SetVisibility(true);
		Reach(ArmR, FVector(-12.f, 30.f, -46.f), FMath::Lerp(FVector(24.f, 36.f, 10.f), FVector(24.f, -42.f, -4.f), K) + FVector(0.f, 0.f, 6.f * Lift));
	}
	Reach(ArmL, FVector(-12.f, -30.f, -46.f), Tool < 3 ? FVector(48.f, -16.f, -5.f) : FVector(48.f, -16.f, -5.f));
}

void AMyProjectCharacter::SetCine(bool bOn, bool bShowBody)
{
	bCine = bOn;
	Body->SetOwnerNoSee(!(bOn && bShowBody));
	for (USceneComponent* C : { static_cast<USceneComponent*>(ArmR), static_cast<USceneComponent*>(ArmL), static_cast<USceneComponent*>(VacuumMesh), static_cast<USceneComponent*>(CanisterMesh), BrushRoot, SweepFrame })
	{
		if (C) { C->SetVisibility(false, true); } // zpátky je zapne Tick (každý snímek nastavuje viditelnost nástroje a rukou)
	}
	if (bOn) { LunarAudio::SetOn(VacuumSound, false); LunarAudio::SetOn(EngineSound, false); LunarAudio::SetOn(ReverseSound, false); }
	else { ArmR->SetVisibility(MapView == 0); ArmL->SetVisibility(MapView == 0); CanisterMesh->SetVisibility(bCarry && MapView == 0); ApplyTool(); }
}

void AMyProjectCharacter::ApplyTool()
{
	VacuumMesh->SetVisibility(Tool < 3); // buildable items show only as the ghost
	if (Tool >= 3) { return; }
	static const TCHAR* Paths[3] = { TEXT("/Game/Art/Meshes/SM_Vacuum.SM_Vacuum"), TEXT("/Game/Art/Meshes/SM_HandDrill.SM_HandDrill"), TEXT("/Game/Art/Meshes/SM_Bat.SM_Bat") };
	static const FVector Locs[3] = { FVector(48.f, 22.f, -9.f), FVector(42.f, 20.f, -12.f), FVector(32.f, 24.f, -8.f) };
	static const FRotator Rots[3] = { FRotator(0.f, 90.f, 0.f), FRotator::ZeroRotator, FRotator(55.f, 0.f, 0.f) }; // the vacuum nozzle is on -Y, drill and bat point +X
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Paths[Tool])) { VacuumMesh->SetStaticMesh(M); }
	VacuumMesh->SetRelativeLocationAndRotation(Locs[Tool], Rots[Tool]);
}

void AMyProjectCharacter::UpdateBrush(bool bShow, int32 ToolIdx, bool bScrub, float Dt)
{
	bBrushOn = bShow;
	if (!BrushRoot)
	{
		BrushRoot = NewObject<USceneComponent>(this);
		BrushRoot->SetupAttachment(FirstPersonCameraComponent);
		BrushRoot->RegisterComponent();
	}
	BrushRoot->SetVisibility(bShow, true);
	ArmR->SetVisibility(!bShow && MapView == 0 && Hand == 0); ArmL->SetVisibility(!bShow && MapView == 0 && Hand == 0); // s kartáčem jen nástroj, bez rukávů (jako Moon Sweepers)
	if (!bShow) { return; }
	if (BrushFor != ToolIdx) // postav model pro tento nástroj: násada podél X, hlava na konci, štětiny dolů (oranžové)
	{
		for (UStaticMeshComponent* C : BrushParts) { C->DestroyComponent(); }
		BrushParts.Reset();
		BrushFor = ToolIdx;
		struct FShape { float Len, Thick, HeadL, HeadW, HeadH, Bristle, Pitch; FLinearColor Handle, Head; };
		static const FShape Shapes[5] = {
			{ 38.f, 2.0f,  7.f,  2.6f, 1.8f, 1.8f, -4.f, FLinearColor(0.92f, 0.93f, 0.95f), FLinearColor(0.92f, 0.93f, 0.95f) }, // kartáček (zubní)
			{ 14.f, 3.0f, 20.f,  8.0f, 3.5f, 3.0f, -14.f, FLinearColor(0.92f, 0.93f, 0.95f), FLinearColor(1.f, 0.38f, 0.04f) },   // kartáč
			{ 26.f, 2.6f,  9.f, 30.0f, 3.0f, 5.0f, -16.f, FLinearColor(0.92f, 0.93f, 0.95f), FLinearColor(0.25f, 0.27f, 0.3f) },  // smetáček
			{ 95.f, 3.0f,  8.f, 42.0f, 4.0f, 8.0f, -32.f, FLinearColor(0.92f, 0.93f, 0.95f), FLinearColor(1.f, 0.38f, 0.04f) },   // koště
			{ 95.f, 3.4f,  8.f, 88.0f, 4.0f, 8.0f, -32.f, FLinearColor(0.92f, 0.93f, 0.95f), FLinearColor(0.25f, 0.27f, 0.3f) },  // široké koště
		};
		const FShape& Sh = Shapes[FMath::Clamp(ToolIdx, 0, 4)];
		auto Add = [&](const FVector& Loc, const FVector& SizeCm, const FLinearColor& Col)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			C->SetupAttachment(BrushRoot);
			C->SetRelativeLocation(Loc); C->SetRelativeScale3D(SizeCm / 100.f);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetOnlyOwnerSee(true);
			C->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
			C->RegisterComponent();
			LunarVisual::Tint(C, Col);
			BrushParts.Add(C);
		};
		const FLinearColor Grip(0.35f, 0.37f, 0.42f), Orange(1.f, 0.38f, 0.04f);
		Add(FVector(Sh.Len * 0.5f, 0, 0), FVector(Sh.Len, Sh.Thick, Sh.Thick * 0.8f), Sh.Handle);           // násada
		Add(FVector(4.f, 0, 0), FVector(8.f, Sh.Thick * 1.1f, Sh.Thick * 0.95f), Grip);                      // gumový úchop
		Add(FVector(Sh.Len + Sh.HeadL * 0.5f - 1.f, 0, 0), FVector(Sh.HeadL, Sh.HeadW, Sh.HeadH), Sh.Head);  // hlava
		Add(FVector(Sh.Len + Sh.HeadL * 0.5f - 1.f, 0, -(Sh.HeadH + Sh.Bristle) * 0.5f), FVector(Sh.HeadL * 0.9f, Sh.HeadW * 0.92f, Sh.Bristle), Orange); // štětiny
		if (ToolIdx == 0) { Add(FVector(Sh.Len * 0.6f, 0, Sh.Thick * 0.45f), FVector(9.f, Sh.Thick * 0.7f, 0.5f), Orange); } // oranžový proužek na násadě
		BrushRoot->SetRelativeRotation(FRotator(Sh.Pitch, -14.f, 0.f));
	}
	// drhnutí: kartáček kmitá do stran, když bere prach
	BrushT = bScrub ? BrushT + Dt * 16.f : 0.f;
	const FVector BrushAt = BrushFor <= 2 ? FVector(30.f, 14.f, -3.f) : FVector(30.f, 15.f, -10.f);   // malé nástroje (kartáček, kartáč, smetáček) výš v záběru, ať jsou vidět
	BrushRoot->SetRelativeLocation(BrushAt - FVector(0.f, 0.f, 40.f * ToolDrop()) + (bScrub ? FVector(FMath::Cos(BrushT) * 1.2f, FMath::Sin(BrushT) * 2.5f, 0.f) : FVector::ZeroVector));
}

void AMyProjectCharacter::Hurt(float Amount)
{
	if (DeathT >= 0.f || Amount <= 0.f || ALunarGod::IsGod(GetWorld())) { return; }   // režim tvůrce: nesmrtelnost
	Amount *= LunarSuit::HurtMul(GetWorld());   // pancíř skafandru
	HPPending += Amount; NoHurtT = 0.f; HurtT = FMath::Max(HurtT, 0.4f);
}

void AMyProjectCharacter::WebHit(float Amount, float Secs, float Slow)
{
	if (DeathT >= 0.f) { return; }
	Amount *= LunarSuit::HurtMul(GetWorld());
	WebDots.Add({ Amount, Amount / FMath::Max(Secs, 0.5f) }); NoHurtT = 0.f;
	Webbed(Slow);
	LunarAudio::Play2D(this, TEXT("SFX_Web"), 1.f, 0.8f);
}

bool AMyProjectCharacter::UseStamina(float Amount)
{
	if (Stamina < Amount * 0.6f) { return false; }
	Stamina = FMath::Max(0.f, Stamina - Amount); StamCool = 1.f;
	O2 = FMath::Max(0.f, O2 - Amount * 0.02f);   // námaha stojí kyslík (švih ~0,2 %, výpad ~0,4 % láhve)
	return true;
}

static constexpr float FlashCd = 520.f; // baterka: dřív 900 cd, testeři hlásili přesvícený obraz zblízka

void AMyProjectCharacter::TickVitals(float Dt)
{
	PillT = FMath::Max(0.f, PillT - Dt); CoffeeT = FMath::Max(0.f, CoffeeT - Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	NoHurtT += Dt;
	if (DeathT >= 0.f) // smrt: tma, pak probuzení v hale
	{
		const float Was = DeathT; DeathT += Dt;
		if (Was < 1.6f && DeathT >= 1.6f && Planet.IsValid() && Eco)
		{
			if (bDrive) { ExitVehicle(Eco); }
			EnterPlanet(Planet.Get(), FVector(0, 0, 1), FVector(1, 0, 0));
			const double Lost = Eco->GetCredits() * 0.2;
			Eco->TakeDust(Eco->GetInventory()); Eco->AddCredits(-Lost);
			HP = 50.f; HPPending = 0.f; WebDots.Empty(); WebT = 0.f; Stamina = 100.f; O2 = 100.f;
			Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("ZAMETAČ %d převzal směnu. Předchozí zůstal venku.  -%.0f kr"), ALunarFear::Sweeper(GetWorld()), Lost)), 7.f);
		}
		if (DeathT > 4.f) { DeathT = -1.f; if (APlayerController* P = Cast<APlayerController>(GetController())) { P->SetIgnoreMoveInput(false); P->SetIgnoreLookInput(false); } }
		return;
	}
	const float D = FMath::Min(HPPending, 20.f * Dt); HP -= D; HPPending -= D;        // rány se odečítají postupně
	for (int32 I = WebDots.Num() - 1; I >= 0; --I) { const float W = FMath::Min(WebDots[I].Left, WebDots[I].Rate * Dt); HP -= W; WebDots[I].Left -= W; if (WebDots[I].Left <= 0.01f) { WebDots.RemoveAt(I); } }
	if (HP <= 0.f)
	{
		HP = 0.f; DeathT = 0.f;
		ALunarFear::OnDeath(GetWorld(), GetActorLocation());   // prach padlého zametače, další má číslo o jedno vyšší
		LunarAudio::Play2D(this, TEXT("SFX_Cine_Boom"), 0.8f, 0.8f);
		if (APlayerController* P = Cast<APlayerController>(GetController())) { P->SetIgnoreMoveInput(true); P->SetIgnoreLookInput(true); }
		return;
	}
	if (NoHurtT > 6.f && HPPending <= 0.f && WebDots.Num() == 0) // léčení: venku jen do konce načatého dílku, v základně všechno
	{
		const bool bBase = Planet.IsValid() && Planet->IsInBase(GetActorLocation());
		const float Top = bBase ? 100.f : FMath::CeilToFloat(HP / 25.f - 0.001f) * 25.f;
		HP = FMath::Min(Top, HP + (bBase ? 3.f : 4.f) * Dt);
	}
	// výdrž: Shift = sprint (jen pěšky a v pohybu), po vyčerpání se musí vrátit aspoň na 30
	APlayerController* PC = Cast<APlayerController>(GetController());
	const FVector O2L = Planet.IsValid() ? GetActorLocation() - Planet->PoleTop() : FVector::ZeroVector;
	const bool bO2Special = FMath::Abs(O2L.Z) >= 2000.0 && LunarBase::Inside(O2L.X, O2L.Y, 3000.0); // sklep pod pólem, chodba ROZPUŠTĚN nad ním: kyslík stojí
	if (Planet.IsValid() && !bCine && !bO2Special && Eco && Eco->bPlanetTools) // kyslík
	{
		const bool bBase = Planet->IsInBase(GetActorLocation());
		const bool bSealed = bBase && !ALunarStation::BaseDoorOpen(GetWorld());
		if (bSealed && O2 < 100.f) // přetlak: láhev se plní postupně ze zásob kyslíku základny (rafinérie v ENERGII)
		{
			const double PerPct = LunarPower::KgPerBottle * (1.0 + 0.5 * Eco->GetLevel(TEXT("o2tank"))) / 100.0;
			const float Add = FMath::Min3(100.f - O2, 9.f * Dt, static_cast<float>(Eco->BaseO2 / PerPct));
			O2 += Add; Eco->BaseO2 = FMath::Max(0.0, Eco->BaseO2 - Add * PerPct);
			if (Add <= 0.f && O2 < 99.f && FMath::Fmod(GetWorld()->GetTimeSeconds(), 15.0) < Dt) { Eco->ShowMessage(FText::FromString(TEXT("Zásoba kyslíku základny je prázdná. Rafinérie v místnosti ENERGIE ho vyrábí z prachu.")), 4.f); }
		}
		else if (bDrive) { }                                                                       // vozítko má vlastní okruh
		else if (!bBase) { O2 = FMath::Max(0.f, O2 - (100.f / 360.f) * Dt * (bSprint ? 1.6f : 1.f) / (1.f + 0.5f * Eco->GetLevel(TEXT("o2tank")))); } // venku: asi 6 minut, větší láhev +50 % za úroveň
		const float Was = O2Warn; O2Warn = O2;
		if (Was >= 25.f && O2 < 25.f) { Eco->ShowMessage(FText::FromString(TEXT("KYSLÍK POD 25 %. Vrať se do základny a zavři za sebou oba vchody.")), 5.f, TEXT("blip_ghost")); LunarAudio::Play2D(this, TEXT("blip_base"), 0.8f, 0.7f); }
		if (Was >= 10.f && O2 < 10.f) { Eco->ShowMessage(FText::FromString(TEXT("KYSLÍK: 10 %!")), 3.f, TEXT("blip_ghost")); }
		if (bBase && !bSealed && O2 < 99.f && FMath::Fmod(GetWorld()->GetTimeSeconds(), 20.0) < Dt) { Eco->ShowMessage(FText::FromString(TEXT("Vchod je otevřený: vzduch se vyfukuje, láhev se neplní.")), 3.f); }
		if (O2 <= 0.f && DeathT < 0.f) { HPPending += 6.f * Dt; NoHurtT = 0.f; HurtT = FMath::Max(HurtT, 0.3f); }   // dušení
	}
	{ // baterie baterky: svítí asi 90 s, dobíjí se jen v základně; pod 15 % bliká, na nule zhasne
		const bool bBase = Planet.IsValid() && Planet->IsInBase(GetActorLocation());
		const int32 BatLvl = Eco ? Eco->GetLevel(TEXT("battery")) : 0;                // lepší baterka: déle vydrží a svítí dál
		if (bFlash) { Battery = FMath::Max(0.f, Battery - 1.1f * Dt / (1.f + 0.6f * BatLvl)); }
		if (Flash && BatLvl > 0) { Flash->SetAttenuationRadius(FMath::Max(Flash->AttenuationRadius, 2600.f * (1.f + 0.25f * BatLvl))); }
		if (Flash) { Flash->SetOuterConeAngle(24.f * LunarSuit::ConeMul(GetWorld())); Flash->SetInnerConeAngle(6.f * LunarSuit::ConeMul(GetWorld())); }   // hledí: širší kužel
		if (bBase && Eco && !Eco->bPowerOut && Eco->Energy > 0.0 && Battery < 100.f) // nabíjení svítilny bere proud z baterií základny
		{
			const float Add = FMath::Min(100.f - Battery, 7.f * Dt);
			Battery += Add; Eco->Energy = FMath::Max(0.0, Eco->Energy - Add * LunarPower::KWhPerBatteryPct);
		}
		if (bFlash && Battery <= 0.f)
		{
			bFlash = false; if (Flash) { Flash->SetVisibility(false); }
			LunarAudio::Play2D(this, TEXT("SFX_PowerDown"), 0.4f, 1.6f);
			if (ULunarEconomySubsystem* E2 = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E2->ShowMessage(FText::FromString(TEXT("Baterka je vybitá. Dobije se jen v základně.")), 4.f); }
		}
		if (bFlash && Flash) { Flash->SetIntensity((Battery < 15.f ? (FMath::FRand() < 0.15f ? 60.f : FlashCd * (0.4f + Battery / 25.f)) : FlashCd) * (1.f + 0.2f * BatLvl) * ALunarFear::FlashMul(GetWorld())); }   // režie hororu: bliká, zhasne
	}
	if (PC && PC->WasInputKeyJustPressed(EKeys::L) && (bFlash || Battery > 2.f) && !(Eco && Eco->StationMenu == 9)) // 9 = terminál v hale: klávesy píšou // baterka na přilbě
	{
		bFlash = !bFlash;
		if (!Flash)
		{
			Flash = NewObject<USpotLightComponent>(this);
			Flash->SetupAttachment(FirstPersonCameraComponent); Flash->SetRelativeLocation(FVector(10, 12, -8));
			Flash->SetIntensityUnits(ELightUnits::Candelas); Flash->SetIntensity(FlashCd); Flash->SetAttenuationRadius(2600.f);
			Flash->SetInnerConeAngle(6.f * LunarSuit::ConeMul(GetWorld())); Flash->SetOuterConeAngle(24.f * LunarSuit::ConeMul(GetWorld())); Flash->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f)); Flash->SetCastShadows(true);
			Flash->RegisterComponent();
		}
		Flash->SetVisibility(bFlash);
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.3f, 2.4f);
	}
	const bool bWant = PC && PC->IsInputKeyDown(EKeys::LeftShift) && !bDrive && GetVelocity().SizeSquared() > 100.f * 100.f;
	if (Stamina <= 0.f) { bExhausted = true; }
	if (bExhausted && Stamina >= 30.f) { bExhausted = false; }
	bSprint = bWant && !bExhausted && WebT <= 0.f;
	if (bSprint) { Stamina = FMath::Max(0.f, Stamina - 22.f * Dt * LunarSuit::StaminaMul(GetWorld())); StamCool = 1.f; }   // magnetické boty
	else if ((StamCool -= Dt) <= 0.f) { Stamina = FMath::Min(100.f, Stamina + 30.f * Dt * (CoffeeT > 0.f ? 2.f : 1.f)); }
}

void AMyProjectCharacter::Webbed(float Secs)
{
	if (WebT <= 0.f)
	{
		LunarAudio::Play2D(this, TEXT("SFX_Web"), 0.8f);
		if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(TEXT("Zalepila tě pavučina! Pár vteřin se hýbeš pomalu.")), 2.5f); }
	}
	WebT = FMath::Max(WebT, Secs);
}

void AMyProjectCharacter::Bitten(float Frac, const FVector& From)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || IFrameT > 0.f) { return; }   // výpad páčidlem: kousnutí mine
	const bool bShield = Eco->GetInventory() >= 1.0; // prach v nádrži je štít
	const double Kg = bShield ? Eco->TakeDust(FMath::Max(Eco->GetInventory() * Frac, FMath::Min(0.5, Eco->GetInventory()))) : 0.0;
	if (!bShield) { Hurt(Frac * 80.f); }
	HurtT = 0.6f;
	if (!bDrive && GetCharacterMovement()->IsMovingOnGround()) // odhoz: jen ze země (ve vzduchu se nesčítá), 4,5-6,5 m/s do strany a 2,2 m/s nahoru
	{
		const FVector Up = Planet.IsValid() ? (GetActorLocation() - Planet->Center()).GetSafeNormal() : FVector::UpVector;
		FVector Side = GetActorLocation() - From; Side -= Up * FVector::DotProduct(Side, Up);
		LaunchCharacter(Side.GetSafeNormal() * FMath::FRandRange(450.0, 650.0) + Up * 220.0, true, true);
	}
	Eco->ShowMessage(FText::FromString(bShield ? FString::Printf(TEXT("Pavouk tě kousl a vyžral %.1f kg prachu z nádrže!"), Kg) : FString(TEXT("Pavouk tě kousl do masa! Bez prachu v nádrži tě nic nechrání."))), 2.5f);
}

int32 AMyProjectCharacter::AttachJumper(AEnemyUnit* E)
{
	if (!JumperFree() || IFrameT > 0.f) { return -1; }   // výpadem skákači uhneš
	for (int32 I = 0; I < 3; ++I)
	{
		if (Jumpers[I].IsValid()) { continue; }
		Jumpers[I] = E;
		if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
		{
			Eco->ShowMessage(FText::FromString(JumperCount() > 1 ? FString::Printf(TEXT("Na hledí máš %d skákače! Mačkej R a setřes je."), JumperCount())
				: FString(TEXT("Skákač na hledí vysává prach! Mačkej R a setřes ho."))), 4.f);
		}
		return I;
	}
	return -1;
}

void AMyProjectCharacter::DetachJumper(const AEnemyUnit* E) { for (TWeakObjectPtr<AEnemyUnit>& J : Jumpers) { if (J.Get() == E) { J.Reset(); } } }
int32 AMyProjectCharacter::JumperCount() const { int32 N = 0; for (const TWeakObjectPtr<AEnemyUnit>& J : Jumpers) { N += J.IsValid() ? 1 : 0; } return N; }

// zásah paprskem: kromě kolize i koule kolem těla (malí skákači se jinak skoro nedají trefit, ani ve skoku); MaxT = kde paprsek narazil do zdi
static AEnemyUnit* RayEnemy(UWorld* W, const FVector& From, const FVector& Dir, float MaxT, float Extra, FVector* OutAt = nullptr)
{
	AEnemyUnit* Best = nullptr; float BestT = MaxT;
	for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W))
	{
		if (!E->IsTargetable()) { continue; }
		FVector O, Ext; E->GetActorBounds(true, O, Ext);
		const float R = FMath::Max(static_cast<float>(Ext.GetMax()) * 0.7f, E->GetKind() == ESpiderKind::Jumper ? 75.f : 45.f) + Extra;
		const float T = FVector::DotProduct(O - From, Dir);
		if (T < -R || T - R > BestT || FVector::Dist(From + Dir * FMath::Max(T, 0.f), O) > R) { continue; }
		Best = E; BestT = FMath::Max(T - R, 0.f);
		if (OutAt) { *OutAt = From + Dir * FMath::Max(T, 0.f); }
	}
	return Best;
}

// ---------- páčidlo s váhou ----------
namespace
{
	struct FSwDur { float Wind, Strike, Follow, Rec, Dmg, Stam; };
	const FSwDur SwD[5] = {
		{ 0.25f, 0.12f, 0.20f, 0.35f, 1.0f, 10.f },   // 0 forhend: zprava doleva
		{ 0.20f, 0.11f, 0.20f, 0.35f, 1.0f, 10.f },   // 1 bekhend: zleva doprava
		{ 0.38f, 0.14f, 0.28f, 0.50f, 1.6f, 14.f },   // 2 těžký třetí švih komba (omráčí)
		{ 0.45f, 0.14f, 0.25f, 0.55f, 1.6f, 0.f },    // 3 nabitý úder nad hlavou (+ až 0,8 podle nabití; výdrž ubírá držení)
		{ 0.06f, 0.10f, 0.16f, 0.25f, 0.8f, 0.f },    // 4 výpad (výdrž bere StartLunge)
	};
	struct FSwKey { FVector L; FRotator R; };
	FSwKey Mix(const FSwKey& A, const FSwKey& B, float T)
	{
		return { FMath::Lerp(A.L, B.L, T), FRotator(FMath::Lerp(A.R.Pitch, B.R.Pitch, T), FMath::Lerp(A.R.Yaw, B.R.Yaw, T), FMath::Lerp(A.R.Roll, B.R.Roll, T)) };
	}
	// klíčové polohy vůči držení v klidu (Defs[0].Hold/HoldRot): W = napřažení, E = konec úderu
	const FSwKey KRest{ FVector::ZeroVector, FRotator::ZeroRotator };
	const FSwKey KW[5] = { { FVector(4, 2, 16), FRotator(-30, 40, -80) }, { FVector(10, -38, 20), FRotator(-30, -95, -80) }, { FVector(-2, 20, 30), FRotator(-35, 68, -85) },
		{ FVector(-8, 2, 36), FRotator(80, -8, -6) }, { FVector(4, 12, 22), FRotator(-30, 45, -80) } };
	const FSwKey KE[5] = { { FVector(16, -42, 22), FRotator(-30, -100, -80) }, { FVector(8, 18, 22), FRotator(-30, 55, -80) }, { FVector(18, -48, 18), FRotator(-30, -118, -80) },
		{ FVector(22, -4, -20), FRotator(-60, -8, 0) }, { FVector(16, -42, 22), FRotator(-30, -100, -80) } };
}

void AMyProjectCharacter::StartSwing(int32 Type)
{
	Sw = ESwing::Wind; SwT = 0.f; SwType = Type; bSwQueued = false; SwCharge = 0.f;
}

void AMyProjectCharacter::StartLunge(int32 Kind)
{
	if (!UseStamina(22.f)) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.2f, 0.7f); return; }
	const FVector Up = Planet.IsValid() ? (GetActorLocation() - Planet->Center()).GetSafeNormal() : FVector::UpVector;
	FVector Fwd = FirstPersonCameraComponent->GetForwardVector(); Fwd = (Fwd - Up * FVector::DotProduct(Fwd, Up)).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Up, Fwd);
	LungeKind = Kind; LungeCool = 0.75f; IFrameT = 0.32f; Combo = 0;
	LungeDir = Kind == 0 ? Fwd : Kind == 1 ? Right : Kind == 3 ? -Right : -Fwd;
	LungeT = 0.f;   // posun řeší TickCombat (rychle a s doběhem, ~2,5 m)
	StartSwing(4);
	CamKick += FRotator(0.f, 0.f, Kind == 1 ? 4.f : Kind == 3 ? -4.f : 0.f);
	LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.3f, 0.55f);
}

void AMyProjectCharacter::SwingHit()
{
	using namespace LunarWeapons;
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	const FSwDur& D = SwD[SwType];
	float Mul = D.Dmg, Cone = 0.25f, Reach = 330.f, Stun = SwType == 2 ? 0.6f : 0.f;
	if (SwType == 3) { Mul = 1.6f + 0.8f * SwCharge; Cone = 0.55f; Reach = 300.f; Stun = SwCharge > 0.4f ? 1.3f : 0.f; }
	if (SwType == 4) { Reach = 360.f; Cone = 0.05f; }
	FVector VL; FRotator VR; PC->GetPlayerViewPoint(VL, VR);
	const FVector Up = GetActorUpVector();
	const FVector Flat = (VR.Vector() - Up * FVector::DotProduct(VR.Vector(), Up)).GetSafeNormal();
	const FVector Push = Flat * (SwType >= 2 ? 250.0 : 140.0);
	TArray<AEnemyUnit*> Hits;
	for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) // oblouk před sebou (i skákač ve vzduchu): střed těla do dosahu + jeho velikost
	{
		if (!E->IsTargetable()) { continue; }
		FVector O, Ext; E->GetActorBounds(true, O, Ext);
		const FVector To = O - VL;
		const float R = FMath::Max(static_cast<float>(Ext.GetMax()) * 0.6f, 40.f);
		if (To.Size() - R < Reach && FVector::DotProduct(To.GetSafeNormal(), VR.Vector()) > Cone) { Hits.Add(E); }
	}
	if (Hits.Num() == 0) { if (AEnemyUnit* E = RayEnemy(GetWorld(), VL, VR.Vector(), Reach, 30.f)) { Hits.Add(E); } }
	for (AEnemyUnit* E : Hits) { E->SetActorLocation(E->GetActorLocation() + Push); if (!E->TakeHit(Defs[0].Damage * Mul) && Stun > 0.f) { E->Stagger(Stun); } }
	if (Hits.Num() > 0) // zásah: zastavení obrazu a cuknutí kamery = váha
	{
		HitStopEnd = FPlatformTime::Seconds() + (SwType >= 2 ? 0.11 : 0.07);
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 0.05f);
		CamKick += FRotator(SwType == 3 ? -3.5f : -1.2f, 0.f, SwType == 1 ? 3.f : SwType == 3 ? 0.f : -3.f);
		LunarAudio::Play2D(this, TEXT("SFX_Hit"), SwType >= 2 ? 0.9f : 0.65f, SwType >= 2 ? 0.65f : 0.85f);
		return;
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Melee), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, VL, VL + (SwType == 3 ? VR.Vector() : Flat) * 240.f, ECC_Visibility, Q))
	{
		if (ALunarNest* Nest = Cast<ALunarNest>(Hit.GetActor())) { Nest->HitComponent(Hit.GetComponent(), Defs[0].Damage * Mul); CamKick += FRotator(-1.f, 0.f, 0.f); LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.6f, 0.7f); return; }
		if (ALunarVending* Vd = Cast<ALunarVending>(Hit.GetActor())) { Vd->Whack(); } // kopanec do automatu
		Sw = ESwing::Bounce; SwT = 0.f; Combo = 0;   // páčidlo se odrazí od zdi: delší zotavení
		CamKick += FRotator(-0.8f, 0.f, SwType == 1 ? -2.f : 2.f);
		LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.6f, 1.35f);
		return;
	}
	LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.25f, 0.5f);   // máchnutí naprázdno
}

void AMyProjectCharacter::PoseCrowbar(FVector& Loc, FRotator& Rot) const
{
	if (Sw == ESwing::None) { return; }
	const FSwDur& D = SwD[SwType];
	const FSwKey& W = KW[SwType]; const FSwKey& E = KE[SwType];
	const FSwKey Over{ E.L + (E.L - W.L) * 0.12f, E.R + (E.R - W.R) * 0.12f };
	FSwKey K = KRest;
	switch (Sw)
	{
	case ESwing::Wind: K = Mix(KRest, W, FMath::SmoothStep(0.f, 1.f, SwT / D.Wind)); break;                       // pomalý rozjezd
	case ESwing::Charge:                                                                                           // nad hlavu, třese se
	{
		K = Mix(Mix(KRest, KW[0], 0.8f), KW[3], FMath::SmoothStep(0.f, 1.f, FMath::Min(SwT / 0.35f, 1.f)));
		const float Tr = FMath::Sin(GetWorld()->GetRealTimeSeconds() * 47.f) * SwCharge;
		K.L.Y += 1.2f * Tr; K.R.Roll += 2.f * Tr;
		break;
	}
	case ESwing::Strike: K = Mix(SwType == 3 && SwT < 0.f ? KRest : W, E, FMath::Pow(FMath::Clamp(SwT / D.Strike, 0.f, 1.f), 2.4f)); break;   // zrychluje
	case ESwing::Follow: K = Mix(E, Over, 1.f - FMath::Pow(1.f - FMath::Clamp(SwT / D.Follow, 0.f, 1.f), 3.f)); break;                        // přejede a brzdí
	case ESwing::Recover: K = Mix(Over, KRest, FMath::SmoothStep(0.f, 1.f, SwT / D.Rec)); break;
	case ESwing::Bounce:                                                                                           // odraz od zdi a chvění
	{
		const float A = FMath::Clamp(SwT / 0.55f, 0.f, 1.f);
		K = Mix(Mix(Mix(W, E, 0.5f), W, 0.35f), KRest, FMath::SmoothStep(0.f, 1.f, A));
		K.L.Z += FMath::Sin(A * 70.f) * (1.f - A) * 3.f;
		break;
	}
	default: break;
	}
	Loc += K.L; Rot += K.R;
}

void AMyProjectCharacter::MakeScrapMesh()
{
	if (ScrapMesh) { return; }
	ScrapMesh = NewObject<UStaticMeshComponent>(this);
	ScrapMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	ScrapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); ScrapMesh->SetCastShadow(false); ScrapMesh->SetUsingAbsoluteLocation(true); ScrapMesh->SetUsingAbsoluteRotation(true);
	ScrapMesh->SetupAttachment(RootComponent); ScrapMesh->SetWorldScale3D(FVector(0.12f, 0.08f, 0.06f)); ScrapMesh->RegisterComponent();
	LunarVisual::Tint(ScrapMesh, FLinearColor(0.32f, 0.28f, 0.24f), 0.f);
}

void AMyProjectCharacter::TestThrowScrap(const FVector& At)
{
	MakeScrapMesh();
	const FVector Up = Planet.IsValid() ? (At - Planet->Center()).GetSafeNormal() : FVector::UpVector;
	ScrapP = At + Up * 120.f; ScrapV = -Up * 300.f; ScrapT = 0.f; ScrapMesh->SetVisibility(true);
}

void AMyProjectCharacter::TestMelee(float P)
{
	bMeleeHold = P >= 0.f;
	if (!bMeleeHold) { Sw = ESwing::None; return; }
	SwType = 0;
	const FSwDur& D = SwD[0];
	float T = P * (D.Wind + D.Strike + D.Follow + D.Rec);
	if (T < D.Wind) { Sw = ESwing::Wind; SwT = T; return; } T -= D.Wind;
	if (T < D.Strike) { Sw = ESwing::Strike; SwT = T; return; } T -= D.Strike;
	if (T < D.Follow) { Sw = ESwing::Follow; SwT = T; return; } T -= D.Follow;
	Sw = ESwing::Recover; SwT = T;
}

void AMyProjectCharacter::RequestHand(int32 NewHand)
{
	if (NewHand == HandNext && (HandT >= 0.f || NewHand == Hand)) { return; }
	HandNext = NewHand;
	if (NewHand == Hand) { HandT = -1.f; return; }
	HandT = 0.f;
	LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.18f, 1.6f);
}

void AMyProjectCharacter::TickCombat(APlayerController* PC, ULunarEconomySubsystem* Eco, float Dt, bool bCanAct)
{
	using namespace LunarWeapons;
	if (!Eco || !Eco->bPlanetTools || !PC) { return; }
	if (HandT >= 0.f) // schovat staré, vytáhnout nové
	{
		HandT += Dt;
		if (Hand != HandNext && HandT >= 0.22f) { Hand = HandNext; }
		if (HandT >= 0.45f) { HandT = -1.f; }
	}
	const int32 G = Equipped(Eco);
	if ((Hand == 2 && G == 0) || bBuild || bDrive) { Hand = HandNext = 0; HandT = -1.f; }
	if (!WeaponMesh)
	{
		WeaponMesh = NewObject<UStaticMeshComponent>(this);
		WeaponMesh->SetupAttachment(FirstPersonCameraComponent);
		WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); WeaponMesh->SetCastShadow(false); WeaponMesh->SetOnlyOwnerSee(true);
		WeaponMesh->RegisterComponent();
	}
	const int32 W = Hand == 1 ? 0 : Hand == 2 ? G : -1;
	WeaponMesh->SetVisibility(W >= 0 && MapView == 0 && !bDrive && !bCine && SwipeT < 0.f);
	if (W >= 0)
	{
		const FDef& D = Defs[W];
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), D.Mesh, D.Mesh)); M && WeaponMesh->GetStaticMesh() != M) { WeaponMesh->SetStaticMesh(M); }
		const float Drop = HandT < 0.f ? 0.f : Hand != HandNext ? FMath::Min(HandT / 0.22f, 1.f) : 1.f - FMath::Clamp((HandT - 0.22f) / 0.23f, 0.f, 1.f);
		const float Ease = Drop * Drop * (3.f - 2.f * Drop);
		FVector Loc = D.Hold - FVector(0.f, 0.f, 40.f * Ease) + FVector(-4.f * Recoil, 0.f, 1.2f * Recoil);
		FRotator Rot = D.HoldRot + FRotator(-50.f * Ease + 9.f * Recoil, 0.f, 0.f);
		if (W == 0) { PoseCrowbar(Loc, Rot); }
		if (W == 1 && ReloadT >= 0.f) // signálka: zlomit, vložit náboj, zaklapnout
		{
			const float Op = FMath::SmoothStep(0.f, 0.3f, ReloadT) * (1.f - FMath::SmoothStep(1.3f, 1.6f, ReloadT));
			const float In = FMath::Sin(FMath::Clamp((ReloadT - 0.45f) / 0.7f, 0.f, 1.f) * PI);
			Rot += FRotator(-38.f * Op, 6.f * Op, 14.f * Op);
			Loc += FVector(-6.f * Op, -5.f * Op - 3.f * In, -7.f * Op + 2.f * In);
		}
		const float Bob = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.7f) * 0.4f;
		WeaponMesh->SetRelativeLocationAndRotation(Loc + FVector(0.f, 0.f, Bob), Rot);
	}
	Recoil = FMath::FInterpTo(Recoil, 0.f, Dt, 14.f); GunCool -= Dt; LungeCool -= Dt; IFrameT -= Dt;
	if (LungeT >= 0.f) // výpad: rychlost 2000 cm/s klesá k nule za 0,25 s (vzad 1600), posun se zarazí o překážku
	{
		LungeT += Dt;
		const float A = LungeT / 0.25f;
		if (A < 1.f) { AddActorWorldOffset(LungeDir * (LungeKind == 2 ? 2000.f : 2400.f) * (1.f - A) * Dt, true); } else { LungeT = -1.f; }
	}
	CamKick = FMath::RInterpTo(CamKick, FRotator::ZeroRotator, FMath::Min(GetWorld()->GetDeltaSeconds() / FMath::Max(UGameplayStatics::GetGlobalTimeDilation(GetWorld()), 0.01f), 0.1f), 9.f);
	if (ReloadT >= 0.f) // signálka: po každé ráně ruční nabití (zvuky: zlomit, vložit, zaklapnout)
	{
		const float Was = ReloadT; ReloadT += Dt;
		for (const float At : { 0.32f, 0.95f, 1.45f }) { if (Was < At && ReloadT >= At) { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.35f, At < 0.5f ? 1.5f : At < 1.f ? 2.1f : 1.2f); } }
		if (ReloadT >= 1.7f || Hand != 2) { ReloadT = -1.f; }
	}
	if (!bCanAct || bDrive || MapView != 0 || bCine || SwipeT >= 0.f) { return; }
	if (Eco && Eco->StationMenu == 9) { return; }   // terminál: čísla a myš nepatří zbraním
	if (PC->WasInputKeyJustPressed(EKeys::Three)) { RequestHand(1); }
	if (PC->WasInputKeyJustPressed(EKeys::Four))
	{
		if (G) { RequestHand(2); }
		else if (ULunarEconomySubsystem* E2 = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { E2->ShowMessage(FText::FromString(TEXT("Nemáš střelnou zbraň. Možná se nějaká válí v základně...")), 3.f); }
	}
	const bool bMagTool = Hand == 0 && Eco->ActiveTool == LunarTools::Magnet;
	if (G && Hand == 0 && !bMagTool && PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) { RequestHand(2); } // PMB: schová kartáč a vytáhne zbraň (s páčidlem v ruce je PMB výpad, s magnetem hod šrotu)
	// PMB s magnetem: magnet odpudí kus šrotu (oblouk až ~25 m). Kde dopadne, tam se jde podívat jen nejbližší pavouk do 7 m
	// (bez svolání sousedů) = vytažení jednoho jako ve WoW. Přímý zásah pavouka ho trochu zraní a vytáhne. Stojí 4 % baterie.
	ScrapCool -= Dt;
	if (bMagTool && HandT < 0.f && ScrapCool <= 0.f && PC->WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		if (Battery < 4.f) { Eco->ShowMessage(FText::FromString(TEXT("Baterie je vybitá: magnet šrot neodpudí.")), 2.f); ScrapCool = 0.5f; }
		else
		{
			Battery -= 4.f; ScrapCool = 1.5f;
			MakeScrapMesh();
			FVector VL; FRotator VR; PC->GetPlayerViewPoint(VL, VR);
			const FVector Up = Planet.IsValid() ? (GetActorLocation() - Planet->Center()).GetSafeNormal() : FVector::UpVector;
			ScrapP = VL + VR.Vector() * 60.f - Up * 20.f; ScrapV = VR.Vector() * 2200.f + Up * 260.f; ScrapT = 0.f;
			ScrapMesh->SetVisibility(true);
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.5f, 0.8f); CamKick += FRotator(1.f, 0.f, 0.f);
			static bool bTip = false;
			if (!bTip) { bTip = true; Eco->ShowMessage(FText::FromString(TEXT("Šrot zarachotí, kde dopadne. Jde se podívat jen nejbližší pavouk: tak vytáhneš jednoho.")), 4.f); }
		}
	}
	if (ScrapT >= 0.f && ScrapMesh) // let šrotu: gravitace k Měsíci, zásah země / stavby / pavouka
	{
		ScrapT += Dt;
		const FVector Up = Planet.IsValid() ? (ScrapP - Planet->Center()).GetSafeNormal() : FVector::UpVector;
		ScrapV -= Up * 520.f * Dt;
		const FVector Next = ScrapP + ScrapV * Dt;
		FHitResult Hit; FCollisionQueryParams Q(SCENE_QUERY_STAT(Scrap), false, this);
		AEnemyUnit* Direct = RayEnemy(GetWorld(), ScrapP, (Next - ScrapP).GetSafeNormal(), static_cast<float>((Next - ScrapP).Size()), 20.f);
		const bool bHit = Direct || GetWorld()->LineTraceSingleByChannel(Hit, ScrapP, Next, ECC_Visibility, Q) || (Planet.IsValid() && FVector::Dist(Next, Planet->Center()) < Planet->SurfaceRadius(Up) + 5.0);
		ScrapP = Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : Next;
		ScrapMesh->SetWorldLocationAndRotation(ScrapP, FRotator(ScrapT * 700.f, ScrapT * 420.f, 0.f));
		if (bHit || ScrapT > 4.f)
		{
			ScrapT = -1.f; ScrapMesh->SetVisibility(false);
			LunarAudio::PlayAt(this, TEXT("SFX_Clunk"), ScrapP, 1.f, 3500.f, 1.3f);
			LunarFx::Burst(GetWorld(), ScrapP, FLinearColor(0.6f, 0.58f, 0.55f), 6);
			AEnemyUnit* Best = Direct; double BD = 700.0;
			if (!Best) { for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { const double D = FVector::Dist(E->GetActorLocation(), ScrapP); if (E->IsTargetable() && !E->IsAggro() && D < BD) { BD = D; Best = E; } } }
			if (Best) { if (Direct) { Direct->TakeHit(5.f); } Best->Lure(); }
		}
	}
	const bool bReady = HandT < 0.f;
	if (Hand == 2 && bReady && G && GunCool <= 0.f && ReloadT < 0.f)
	{
		const FDef& D = Defs[G];
		const bool bTrig = D.bAuto ? (PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::RightMouseButton))
			: (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PC->WasInputKeyJustPressed(EKeys::RightMouseButton));
		// nýtovačka střílí speciální nýty (jen ze zásobovací rakety a za zakázky), signálka náboje z automatu
		bool bOut = false;
		if (bTrig && G == 2) { bOut = Eco->GetLevel(TEXT("rivets")) <= 0; if (!bOut) { Eco->SetLevel(TEXT("rivets"), Eco->GetLevel(TEXT("rivets")) - 1); } }
		else if (bTrig) { bOut = !LunarShop::TakeAmmo(Eco); }
		if (bTrig && bOut) // došly náboje: cvaknutí
		{
			GunCool = 0.5f;
			LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.35f, 2.2f);
			Eco->ShowMessage(FText::FromString(G == 2 ? TEXT("Cvak. Došly nýty. Speciální nýty chodí jen v zásobovací raketě a za splněné zakázky.") : TEXT("Cvak. Došly náboje. Automat v hale je má.")), 2.f);
		}
		else if (bTrig)
		{
			GunCool = D.Cooldown; Recoil = 1.f;
			if (G == 1) { ReloadT = 0.f; GunCool = 1.7f; }   // signálka: každý náboj ručně
			FVector VL; FRotator VR; PC->GetPlayerViewPoint(VL, VR);
			const FVector Dir = D.bAuto ? FMath::VRandCone(VR.Vector(), FMath::DegreesToRadians(1.2f)) : VR.Vector();
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(Gun), false, this);
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, VL, VL + Dir * 7000.f, ECC_Visibility, Q);
			const FVector Muzzle = WeaponMesh->GetComponentTransform().TransformPosition(D.Muzzle);
			FVector At = bHit ? FVector(Hit.ImpactPoint) : VL + Dir * 7000.f;
			AEnemyUnit* Enemy = bHit ? Cast<AEnemyUnit>(Hit.GetActor()) : nullptr;
			if (!Enemy) { Enemy = RayEnemy(GetWorld(), VL, Dir, bHit ? Hit.Distance : 7000.f, 0.f, &At); }
			LunarFx::Tracer(GetWorld(), Muzzle, At, G == 1 ? FLinearColor(2.4f, 3.2f, 6.f) : FLinearColor(6.f, 3.5f, 1.f));
			LunarAudio::Play2D(this, TEXT("SFX_Shoot"), G == 1 ? 0.7f : 0.45f, D.Pitch);
			const bool bEyes = Enemy && G == 1 && Enemy->IsWeakSpot(At);   // signálka do očí: dvojnásobek
			if (bEyes) { LunarFx::Burst(GetWorld(), At, FLinearColor(0.4f, 3.f, 2.6f), 6); LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.7f, 1.4f); }
			if (Enemy) { if (!Enemy->TakeHit(D.Damage * (bEyes ? 2.f : 1.f)) && G == 1) { Enemy->Stagger(bEyes ? 1.4f : 0.8f); } }
			else if (ALunarNest* Nest = bHit ? Cast<ALunarNest>(Hit.GetActor()) : nullptr) { Nest->HitComponent(Hit.GetComponent(), D.Damage); }
		}
	}
	// G s vysavačem v ruce: prachová clona. Vyfoukne 1 kg prachu z nádrže, pavouci v kuželu 6,5 m na 2,5 s oslepnou (stojí, neútočí).
	DustCloudCool -= Dt;
	if (Hand == 0 && bReady && DustCloudCool <= 0.f && PC->WasInputKeyJustPressed(EKeys::G))
	{
		if (Eco->GetInventory() < 1.0) { Eco->ShowMessage(FText::FromString(TEXT("Na prachovou clonu potřebuješ v nádrži aspoň 1 kg prachu.")), 2.f); DustCloudCool = 0.5f; }
		else
		{
			Eco->TakeDust(1.0); DustCloudCool = 4.f;
			FVector VL; FRotator VR; PC->GetPlayerViewPoint(VL, VR);
			for (int32 K = 1; K <= 5; ++K) { LunarFx::Burst(GetWorld(), VL + VR.Vector() * (90.f * K) - GetActorUpVector() * 40.f, FLinearColor(0.7f, 0.66f, 0.58f), 8); }
			LunarAudio::Play2D(this, TEXT("SFX_Shoot"), 0.5f, 0.35f);
			int32 Blind = 0;
			for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld()))
			{
				const FVector To = E->GetActorLocation() - VL;
				if (E->IsTargetable() && To.Size() < 650.f && FVector::DotProduct(To.GetSafeNormal(), VR.Vector()) > 0.45f) { E->Stagger(2.5f); ++Blind; }
			}
			if (Blind > 0) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Prachová clona: oslepeno %d. Teď!"), Blind)), 1.5f); }
		}
	}
	// páčidlo: LMB švih (kombo 3 švihů, podržet = nabitý úder nad hlavou), PMB + směr = výpad. Úder rozjetý se dokončí.
	if (Hand != 1 && Sw != ESwing::None && !bMeleeHold) { Sw = ESwing::None; Combo = 0; }
	if (Hand == 1 && bReady && !bMeleeHold)
	{
		const bool bL = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
		if (bL && Sw == ESwing::None) { if (UseStamina(SwD[0].Stam)) { Combo = 0; StartSwing(0); } else { LunarAudio::Play2D(this, TEXT("SFX_Clunk"), 0.2f, 0.7f); } }
		else if (bL && Sw == ESwing::Follow) { bSwQueued = true; }
		else if (bL && Sw == ESwing::Recover && SwType <= 2 && Combo < 2 && SwT < SwD[SwType].Rec * 0.5f && UseStamina(SwD[Combo + 1].Stam)) { ++Combo; StartSwing(Combo); }
		if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton) && LungeCool <= 0.f && (Sw == ESwing::None || Sw == ESwing::Follow || Sw == ESwing::Recover))
		{
			StartLunge(PC->IsInputKeyDown(EKeys::D) ? 1 : PC->IsInputKeyDown(EKeys::A) ? 3 : PC->IsInputKeyDown(EKeys::S) ? 2 : 0);
		}
	}
	if (Sw != ESwing::None && !bMeleeHold)
	{
		const FSwDur& D = SwD[SwType];
		SwT += Dt;
		switch (Sw)
		{
		case ESwing::Wind:
			if (SwType == 0 && Combo == 0 && SwT >= 0.2f && PC->IsInputKeyDown(EKeys::LeftMouseButton)) { Sw = ESwing::Charge; SwT = 0.f; SwType = 3; SwCharge = 0.f; }
			else if (SwT >= D.Wind) { Sw = ESwing::Strike; SwT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.15f, 0.45f); }
			break;
		case ESwing::Charge:
			SwCharge = FMath::Min(1.f, SwT / 0.8f);
			if (SwT > 0.35f) { Stamina = FMath::Max(0.f, Stamina - 12.f * Dt); StamCool = 1.f; }
			if (!PC->IsInputKeyDown(EKeys::LeftMouseButton) || Stamina <= 0.f) { Sw = ESwing::Strike; SwT = 0.f; LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.2f, 0.4f); }
			break;
		case ESwing::Strike:
			if (SwT >= D.Strike) { Sw = ESwing::Follow; SwT = 0.f; SwingHit(); }   // SwingHit může přepnout na odraz
			break;
		case ESwing::Follow:
			if (SwT >= D.Follow)
			{
				if (bSwQueued && SwType <= 2 && Combo < 2 && UseStamina(SwD[Combo + 1].Stam)) { ++Combo; StartSwing(Combo); }
				else { Sw = ESwing::Recover; SwT = 0.f; bSwQueued = false; }
			}
			break;
		case ESwing::Recover: if (SwT >= D.Rec) { Sw = ESwing::None; Combo = 0; } break;
		case ESwing::Bounce: if (SwT >= 0.55f) { Sw = ESwing::None; Combo = 0; } break;
		default: break;
		}
	}
}

void AMyProjectCharacter::TickShakeOff(APlayerController* PC, float Dt)
{
	const int32 N = JumperCount();
	if (SwipeT >= 0.f) // ruka přejede přes hledí; v půlce pohybu skákače smete
	{
		SwipeT += Dt;
		if (!bSwipeTorn && SwipeT > 0.2f) { bSwipeTorn = true; for (int32 I = 2; I >= 0; --I) { if (AEnemyUnit* J = Jumpers[I].Get()) { J->TakeHit(1e6f); } } } // smetení je zabije
		if (SwipeT > 0.55f) { SwipeT = -1.f; ApplyTool(); } // ruce zpět podle nástroje
		return;
	}
	if (N == 0) { ShakeBar = 0.f; return; }
	// víc skákačů = každé zmáčknutí přidá méně a ukazatel padá rychleji
	if (PC && PC->WasInputKeyJustPressed(EKeys::R)) { ShakeBar += 0.16f / FMath::Pow(static_cast<float>(N), 0.75f); HurtT = FMath::Max(HurtT, 0.1f); }
	ShakeBar = FMath::Max(0.f, ShakeBar - Dt * 0.11f * N);
	if (ShakeBar >= 1.f)
	{
		ShakeBar = 0.f; SwipeT = 0.f; bSwipeTorn = false;
		LunarAudio::Play2D(this, TEXT("SFX_Bite"), 0.5f, 1.4f);
	}
}

bool AMyProjectCharacter::TearJumper()
{
	for (int32 I = 2; I >= 0; --I) { if (AEnemyUnit* J = Jumpers[I].Get()) { J->TearOff(); return true; } }
	return false;
}

void AMyProjectCharacter::EnterPlanet(ALunarPlanet* P, const FVector& Dir, const FVector& Fwd)
{
	Planet = P;
	const FVector Up = Dir.GetSafeNormal();
	bUseControllerRotationYaw = false;
	FirstPersonCameraComponent->bUsePawnControlRotation = false;
	GetCharacterMovement()->SetGravityDirection(-Up);
	const FVector F = (Fwd - Up * FVector::DotProduct(Fwd, Up)).GetSafeNormal();
	SetActorLocationAndRotation(P->Center() + Up * (P->Radius + 150.0), FRotationMatrix::MakeFromZX(Up, F).ToQuat());
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
}

void AMyProjectCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HitStopEnd > 0.0 && FPlatformTime::Seconds() >= HitStopEnd) { HitStopEnd = 0.0; UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f); } // konec zastavení obrazu po zásahu
	if (!bCine) { PoseArms(); }
	if (ALunarPlanet* Pl = Planet.Get())
	{
		const FVector Up = (GetActorLocation() - Pl->Center()).GetSafeNormal();
		GetCharacterMovement()->SetGravityDirection(-Up);
		SetActorRotation(FQuat::FindBetweenNormals(GetActorUpVector(), Up) * GetActorQuat()); // keep yaw, tilt the feet to the ground
		if (bDrive) // teleport během jízdy (režim tvůrce, chycení, výpadek...): vozidlo zůstane, kde stálo, hráč jde pěšky
		{
			if (bDriveLast && FVector::DistSquared(GetActorLocation(), DriveLast.GetLocation()) > FMath::Square(2500.0)) // 25 m za snímek: jízda tolik nezvládne ani při záseku
			{
				const FTransform Was = DriveLast;
				ExitVehicle(GetWorld()->GetSubsystem<ULunarEconomySubsystem>(), &Was);
			}
			else { DriveLast = GetActorTransform(); bDriveLast = true; }
		}
		if (!bDrive) // strop rychlosti vzhůru: odhozy (kousnutí, věže, fyzika) se nesčítají a nevystřelí hráče desítky metrů do vzduchu
		{
			FVector& V = GetCharacterMovement()->Velocity;
			const double Vu = FVector::DotProduct(V, Up);
			if (Vu > 450.0) { V -= Up * (Vu - 450.0); }
		}
		if (APlayerController* Pc = Cast<APlayerController>(GetController()); Pc && MapView != 0 && Pc->WasInputKeyJustPressed(EKeys::BackSpace)) { MapView = 2; } // Backspace mapu zavře (další krok cyklu = zpět do pohledu)
		if (APlayerController* Pc = Cast<APlayerController>(GetController()); Pc && (Pc->WasInputKeyJustPressed(EKeys::M) || (MapView == 2 && Pc->WasInputKeyJustPressed(EKeys::BackSpace))) && !(GetWorld()->GetSubsystem<ULunarEconomySubsystem>() && GetWorld()->GetSubsystem<ULunarEconomySubsystem>()->StationMenu == 9))
		{
			MapView = (MapView + 1) % 3;
			if (MapView == 0) { ArmR->SetVisibility(!bDrive); ArmL->SetVisibility(!bDrive); ApplyTool(); FirstPersonCameraComponent->SetRelativeLocation(bDrive ? DriveCam() : FVector(0.f, 0.f, 64.f)); }
			else { ArmR->SetVisibility(false); ArmL->SetVisibility(false); VacuumMesh->SetVisibility(false); }
		}
		if (MapView == 0) { FirstPersonCameraComponent->SetRelativeRotation(FRotator(PlanetPitch + CamKick.Pitch, CamKick.Yaw, CamKick.Roll)); }
		else
		{
			// view from above: 1 = 60 m over the player, 2 = the whole sphere; looks at the center, the nose of the player stays "up" on screen
			const FVector Cam = Pl->Center() + Up * (MapView == 1 ? Pl->Radius + 6000.0 : Pl->Radius * 3.1);
			FirstPersonCameraComponent->SetWorldLocationAndRotation(Cam, FRotationMatrix::MakeFromXZ(Pl->Center() - Cam, GetActorForwardVector()).Rotator());
		}
		if (PlanetAuto != 0.f) { AddMovementInput(GetActorForwardVector(), PlanetAuto); }
	}
	if (bCine) { return; } // cutscéna konce hry: žádné ovládání
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); Eco && PC)
	{
		auto LockedMsg = [&](const TCHAR* Text)
		{
			static double Last = -100.0;
			const double Now = GetWorld()->GetTimeSeconds();
			if (Now - Last > 4.0) { Last = Now; Eco->ShowMessage(FText::FromString(Text), 3.f); }
		};
		// Hotbar: 1 vacuum, 2 drill (once bought), 3 bat, 4 belt, 5 factory, 6 sell pad; the mouse wheel cycles. B buys the item in hand.
		if (Eco->bPlanetTools && !bDrive && PC->WasInputKeyJustPressed(EKeys::Tab)) // Tab: menu Stavět
		{
			if (Eco->StationMenu == 0 && !Eco->IsShopOpen()) { Eco->BuildItem = 0; LunarStationUi::Open(Eco, PC, 3); }
			else if (Eco->StationMenu == 3) { LunarStationUi::Close(Eco, PC); }
		}
		const ALunarHUD* InvHud = Cast<ALunarHUD>(PC->GetHUD());
		const bool bFree = !Eco->IsShopOpen() && Eco->StationMenu == 0 && !bDrive && !Eco->bShowEnd && !(InvHud && InvHud->bInventory); // otevřený inventář: myš kliká na tlačítka
		const bool bHasDrill = Eco->GetLevel(FName(TEXT("drill"))) > 0;
		ALunarFactory* Fab = TActorIterator<ALunarFactory>(GetWorld()) ? *TActorIterator<ALunarFactory>(GetWorld()) : nullptr;
		if (bFree && Eco->bPlanetTools) // na planetě klávesy 1-6 a kolečko přepínají nástroje na vysávání
		{
			int32 NewTool = Eco->BuildItem ? 3 : 0; // pás v ruce (z menu Stavět) = režim stavění
			int32 Want = Eco->ActiveTool;
				static const FKey Keys[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
				for (int32 I = 0; I < 6; ++I) // u sebe jsou jen dva nástroje: 1 = slot 1, 2 = slot 2
				{
					if (!PC->WasInputKeyJustPressed(Keys[I])) { continue; }
					if (I == 2 || I == 3) { continue; } // 3 páčidlo, 4 střelná zbraň (TickCombat)
					if (I >= 4) { LunarShop::UseItem(Eco, this, I - 4); } // 5 lékárnička, 6 prášky
					else if (Eco->Slots[I] >= 0) { Want = Eco->Slots[I]; NewTool = 0; Eco->BuildItem = 0; RequestHand(0); }
					else { LockedMsg(TEXT("Slot 2 je prázdný. Druhý nástroj si vezmi ve stanici NÁSTROJE.")); }
				}
				const int32 Wheel = PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 3 : 0;
				if (Wheel) // kolečko projde všechny 4 sloty lišty (1 a 2 úklid, 3 páčidlo, 4 střelná zbraň), prázdné přeskočí
				{
					const int32 G = LunarWeapons::Equipped(Eco);
					int32 Cur = HandNext == 1 ? 2 : HandNext == 2 ? 3 : (Eco->Slots[1] >= 0 && Want == Eco->Slots[1] ? 1 : 0);
					for (int32 K = 0; K < 4; ++K) { Cur = (Cur + Wheel) % 4; if (Cur == 2 || (Cur == 3 && G) || (Cur < 2 && Eco->Slots[Cur] >= 0)) { break; } }
					if (Cur < 2) { Want = Eco->Slots[Cur]; RequestHand(0); } else { RequestHand(Cur - 1); }
				}
				if (Wheel || PC->WasInputKeyJustPressed(EKeys::Q)) { NewTool = 0; Eco->BuildItem = 0; } // kolečko / Q: konec stavění
			Eco->SelectTool(Want);
			if (NewTool != Tool)
			{
				Tool = NewTool; ApplyTool();
				LastBuildCell = FIntPoint(MAX_int32, MAX_int32);
				if (Tool < 3 && Fab) { Fab->ShowGhost(EFab::None, FIntPoint(), 0, 0.f, false); }
			}
		}
		else if (bFree)
		{
			int32 Want = Tool;
			static const FKey Keys[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
			for (int32 I = 0; I < 6; ++I) { if (PC->WasInputKeyJustPressed(Keys[I])) { Want = I; } }
			const int32 Dir = PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 5 : 0;
			for (int32 I = 0; Dir && I < 6; ++I) { Want = (Want + Dir) % 6; if (Want != 1 || bHasDrill) { break; } } // the wheel skips the drill until it is bought
			if (Want == 1 && !bHasDrill) { LockedMsg(TEXT("Vrt\u00e1k si nejd\u0159\u00edv kup v obchod\u011b (Tab).")); Want = Tool; }
			if (Want != Tool)
			{
				Tool = Want; ApplyTool();
				LastBuildCell = FIntPoint(MAX_int32, MAX_int32);
				if (Tool < 3 && Fab) { Fab->ShowGhost(EFab::None, FIntPoint(), 0, 0.f, false); }
			}
		}
		bBuild = Tool >= 3;
		BuildType = static_cast<uint8>(FMath::Max(0, Tool - 2));
		// Item in hand (slots 4-6): green/red ghost with an arrow, R rotates, LMB builds one from the inventory (hold and drag for belts),
		// RMB demolishes and returns the item, B buys one more at a fixed price (Shift = 10).
		if (!(bBuild && bFree && Eco->BuildItem >= 5)) { ALunarTower::HideGhost(); }
		if (ALunarBelts* Bl = Planet.IsValid() ? (TActorIterator<ALunarBelts>(GetWorld()) ? *TActorIterator<ALunarBelts>(GetWorld()) : nullptr) : nullptr)
		{
			if (bBuild && bFree && Eco->BuildItem >= 5) // věže noční obrany: LMB postavit, PMB zbourat, R otočit
			{
				Bl->HideGhost();
				ALunarTower::BuildTick(PC, this, Eco, Planet.Get(), static_cast<ETowerKind>(FMath::Clamp(Eco->BuildItem - 5, 0, LunarTowers::Kinds - 1)), PC->WasInputKeyJustPressed(EKeys::LeftMouseButton), PC->WasInputKeyJustPressed(EKeys::RightMouseButton), PC->WasInputKeyJustPressed(EKeys::R));
			}
			else if (bBuild && bFree && Eco->BuildItem == 4) // robot: klik na kontejner, ke kterému bude patřit
				{
					Bl->HideGhost();
					Eco->BuildCount = 0;
					if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
					{
						FVector RL; FRotator RR;
						PC->GetPlayerViewPoint(RL, RR);
						FHitResult RH;
						FCollisionQueryParams RQ(SCENE_QUERY_STAT(RobotPlace), false, this);
						const int32 Ct = GetWorld()->LineTraceSingleByChannel(RH, RL, RL + RR.Vector() * 800.f, ECC_Visibility, RQ) && RH.GetActor() == Bl ? Bl->ContainerOf(RH.GetComponent()) : -1;
						ALunarRobots* Rb = TActorIterator<ALunarRobots>(GetWorld()) ? *TActorIterator<ALunarRobots>(GetWorld()) : nullptr;
						if (Ct < 0 || !Rb) { LockedMsg(TEXT("Zamiř na prachový kontejner: robot k němu bude vozit prach.")); }
						else if (Eco->RobotStock <= 0 && Eco->GetCredits() < LunarRobot::PriceFor(ALunarRobots::Owned(GetWorld(), Eco->RobotStock))) { LockedMsg(TEXT("Na robota nemáš dost kreditů.")); }
						else
						{
							if (Eco->RobotStock > 0) { --Eco->RobotStock; } else { Eco->AddCredits(-LunarRobot::PriceFor(ALunarRobots::Owned(GetWorld(), Eco->RobotStock))); } // nejdřív sebraní roboti z inventáře
							LunarAudio::Play2D(this, TEXT("SFX_Buy"));
							Rb->Add(Bl->ContainerPos(Ct));
							Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Robot vyjel. U tohoto kontejneru uklízí %d robotů."), Rb->CountAt(Bl->ContainerPos(Ct)))), 4.f);
						}
					}
					if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) // PMB na kontejner: jeden jeho robot se vrátí (celá cena zpět, náklad do kontejneru)
					{
						FVector RL; FRotator RR;
						PC->GetPlayerViewPoint(RL, RR);
						FHitResult RH;
						FCollisionQueryParams RQ(SCENE_QUERY_STAT(RobotRemove), false, this);
						const int32 Ct = GetWorld()->LineTraceSingleByChannel(RH, RL, RL + RR.Vector() * 800.f, ECC_Visibility, RQ) && RH.GetActor() == Bl ? Bl->ContainerOf(RH.GetComponent()) : -1;
						ALunarRobots* Rb = TActorIterator<ALunarRobots>(GetWorld()) ? *TActorIterator<ALunarRobots>(GetWorld()) : nullptr;
						double Kg = 0.0;
						if (Ct < 0 || !Rb) { LockedMsg(TEXT("Zamiř na prachový kontejner, od kterého chceš robota odebrat.")); }
						else if (Rb->RemoveAt(Bl->ContainerPos(Ct), 1, Kg) == 0) { LockedMsg(TEXT("U tohoto kontejneru žádný robot není.")); }
						else
						{
							const double Back = LunarRobot::PriceFor(ALunarRobots::Owned(GetWorld(), Eco->RobotStock)); // cena posledního koupeného
							Eco->AddCredits(Back);
							Bl->ContainerAdd(Ct, Kg);
							LunarAudio::Play2D(this, TEXT("SFX_Sell"));
							Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Robot odebrán (+%.0f kr). U kontejneru zbývá %d robotů."), Back, Rb->CountAt(Bl->ContainerPos(Ct)))), 4.f);
						}
					}
				}
				else if (bBuild && bFree) { Bl->BuildTick(PC, this, Eco, PC->WasInputKeyJustPressed(EKeys::LeftMouseButton), PC->IsInputKeyDown(EKeys::LeftMouseButton), PC->WasInputKeyJustReleased(EKeys::LeftMouseButton), PC->WasInputKeyJustPressed(EKeys::RightMouseButton), PC->WasInputKeyJustPressed(EKeys::R)); }
				else { Bl->HideGhost(); }
		}
		else if (bBuild && bFree && Fab)
		{
			if (PC->WasInputKeyJustPressed(EKeys::B))
			{
				const int32 N = PC->IsInputKeyDown(EKeys::LeftShift) ? 10 : 1;
				const double Price = ALunarFactory::Cost(static_cast<EFab>(BuildType)) * N;
				if (Eco->GetCredits() >= Price) { Eco->AddCredits(-Price); Eco->AddStock(BuildType, N); }
				else { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Na to pot\u0159ebuje\u0161 %.0f kredit\u016f."), Price)), 3.f); }
			}
			if (PC->WasInputKeyJustPressed(EKeys::R)) { BuildDir = (BuildDir + 1) & 3; }
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(Build), true, this);
			Q.AddIgnoredActor(Fab);
			if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewRot.Vector() * 1200.f, ECC_Visibility, Q))
			{
				const FIntPoint C = ALunarFactory::CellOf(Hit.ImpactPoint);
				const FVector Ctr = Fab->CenterOf(C, 0.f);
				const ALunarTerrain* Ter = TActorIterator<ALunarTerrain>(GetWorld()) ? *TActorIterator<ALunarTerrain>(GetWorld()) : nullptr;
				const EFab Type = static_cast<EFab>(BuildType);
				const ALunarPlanet* BPl = Planet.Get();
				const bool bOk = (BPl ? BPl->IsOnPlatform(Ctr) : (Ter && Ter->IsOpenAt(Ctr.X, Ctr.Y))) && Fab->IsFree(C) && Eco->GetStock(BuildType) > 0;
				Fab->ShowGhost(Type, C, BuildDir, Hit.ImpactPoint.Z, bOk);
				if (PC->IsInputKeyDown(EKeys::LeftMouseButton))
				{
					if (C != LastBuildCell && bOk && Fab->Place(Type, C, BuildDir, Hit.ImpactPoint.Z, true)) { Eco->AddStock(BuildType, -1); LastBuildCell = C; }
					else if (C != LastBuildCell && Eco->GetStock(BuildType) <= 0) { LockedMsg(TEXT("Do\u0161ly kusy. Kup dal\u0161\u00ed kl\u00e1vesou B (Shift = 10).")); }
				}
				else { LastBuildCell = FIntPoint(MAX_int32, MAX_int32); }
				if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton))
				{
					const EFab Gone = Fab->Remove(C);
					if (Gone != EFab::None) { Eco->AddStock(static_cast<int32>(Gone), 1); LunarFx::Burst(GetWorld(), Fab->CenterOf(C, Hit.ImpactPoint.Z) + FVector(0, 0, 40), FLinearColor(0.3f, 0.6f, 1.f), 8); } // blue crumbs
				}
			}
			else { Fab->ShowGhost(EFab::None, FIntPoint(), 0, 0.f, false); }
		}

		// Tanker (X): až 5 kg prachu z kontejneru v náručí; LMB ho položí na pás, na který míříš (do 4,5 m).
		if (!(Eco->bPlanetTools && bFree && Tool == 0)) { bCarry = false; }
		else if (PC->WasInputKeyJustPressed(EKeys::X)) { bCarry = !bCarry; }
		CanisterMesh->SetVisibility(bCarry && MapView == 0);
		if (bCarry && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			FVector CL; FRotator CR;
			PC->GetPlayerViewPoint(CL, CR);
			FHitResult CH;
			FCollisionQueryParams CQ(SCENE_QUERY_STAT(Canister), false, this);
			const double Kg = FMath::Min(Eco->GetInventory(), 5.0); // tanker pojme až 5 kg
			if (Kg < 0.05) { LockedMsg(TEXT("V kontejneru nástroje nemáš žádný prach.")); }
			else if (GetWorld()->LineTraceSingleByChannel(CH, CL, CL + CR.Vector() * 450.f, ECC_Visibility, CQ) && TActorIterator<ALunarBelts>(GetWorld()) && (*TActorIterator<ALunarBelts>(GetWorld()))->PutCanister(CH.ImpactPoint, Kg)) { Eco->TakeDust(Kg); }
			else { LockedMsg(TEXT("Zamiř na volný pás (postavíš ho v menu Tab - Stavět).")); }
		}
		// Vacuum: LMB sucks the top dust layers of the ground where the crosshair points, in any unlocked location.
		FVector SuckPoint = FVector::ZeroVector;
		bool bSuck = false;
		const bool bHeld = bFree && !bBuild && !bCarry && Tool == 0 && (!Eco->bPlanetTools || (Hand == 0 && HandT < 0.f)) && PC->IsInputKeyDown(EKeys::LeftMouseButton);
		// MAGNET (nástroj 6): v ruce je to detektor, LMB táhne železný prach, nálezy a plech ve vraku; bere baterii svítilny
		const bool bMagnet = Eco->bPlanetTools && Eco->ActiveTool == LunarTools::Magnet && Tool == 0 && MapView == 0 && !bDrive && Hand == 0;
		bool bMagPull = false;
		if (bMagnet && bHeld && Battery > 0.f) { Battery = FMath::Max(0.f, Battery - 1.6f * DeltaSeconds); }
		if (ALunarDig* Dg = bMagnet ? ALunarDig::Get(GetWorld()) : nullptr)
		{
			bMagPull = Dg->MagnetUse(FirstPersonCameraComponent->GetComponentLocation(), FirstPersonCameraComponent->GetForwardVector(), bHeld && Battery > 0.f, DeltaSeconds);
		}
			Eco->SetVacuuming(bHeld);
			if (!bHeld && !bDrive) { VacRate = 0.f; }
			Eco->SetVacFlow(VacRate);
			bool bDriveSuck = false;
			if (bDrive && Planet.IsValid() && Eco->GetInventory() > 0.01) // garáž: vozidlo, které do ní zajede, se samo vyprázdní a prach se prodá
			{
				const FVector Loc = FRotator(0, 90, 0).UnrotateVector(GetActorLocation() - (Planet->PoleTop() + LunarBase::Garage)); // osy garáže: x k vratům, y vpravo od nich
				if (Loc.X > -400.0 && Loc.X < 380.0 && FMath::Abs(Loc.Y) < 440.0 && FMath::Abs(Loc.Z) < 400.0) { Eco->MachineKg += Eco->TakeDust(Eco->GetInventory()); Eco->SellMachine(); }
			}
			if (bDrive && Planet.IsValid()) // jízda: sání pod předkem vozidla (LMB), poloha pro uložení
			{
				ALunarPlanet* Pl = Planet.Get();
				const FVector Up = (GetActorLocation() - Pl->Center()).GetSafeNormal();
				if (MapView == 0) // kamera za vozidlem; když je za ním zeď (garáž, základna), přisune se blíž
				{
					const FTransform& CT = GetCapsuleComponent()->GetComponentTransform();
					const FVector From = GetActorLocation() + Up * static_cast<double>(DriveCam().Z), Want = CT.TransformPosition(DriveCam()); // nad střechou: velký sběrač jinak kameru zakryje
					FHitResult CH;
					FCollisionQueryParams CQ(SCENE_QUERY_STAT(DriveCam), false, this);
					const FVector Cam = GetWorld()->LineTraceSingleByChannel(CH, From, Want, ECC_Visibility, CQ) ? FVector(CH.Location + (From - Want).GetSafeNormal() * 30.0) : Want;
					FirstPersonCameraComponent->SetRelativeLocation(CT.InverseTransformPosition(Cam));
				}
				const FLunarVehicleDef& VD = Eco->VehDef();
				const FVector Front = GetActorLocation() + GetActorForwardVector() * VD.FrontX - Up * (VD.CapHalf - 3.f);
				{ // náklon podle terénu: rovina povrchu pod předkem, zadkem a boky vozidla
					const FVector P0 = GetActorLocation(), F = GetActorForwardVector(), R = GetActorRightVector();
					auto Gnd = [&](const FVector& Off) { return Pl->SurfacePoint((P0 + Off - Pl->Center()).GetSafeNormal()); };
					FVector N = FVector::CrossProduct(Gnd(F * 170.0) - Gnd(F * -170.0), Gnd(R * 100.0) - Gnd(R * -100.0)).GetSafeNormal();
					if (FVector::DotProduct(N, Up) < 0.5) { N = Up; }
					const FQuat Want = FQuat::FindBetweenNormals(FVector::UpVector, GetActorQuat().Inverse().RotateVector(N));
					DriveMesh->SetRelativeRotation(FQuat::Slerp(DriveMesh->GetRelativeRotation().Quaternion(), Want, FMath::Min(1.f, DeltaSeconds * 8.f)));
				}
				if (DriveDrum) { DriveDrum->AddLocalRotation(FRotator(-(PC->IsInputKeyDown(EKeys::LeftMouseButton) ? 540.f : 90.f) * DeltaSeconds, 0.f, 0.f)); } // válec se točí, při sání rychle
				for (int32 K = 0; K < DriveBeacons.Num(); ++K) { DriveBeacons[K]->SetIntensity(FMath::Max(0.f, FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f + K * PI)) * 12.f); } // majáky střídavě blikají
				RamCool -= DeltaSeconds;
				const float Ahead = static_cast<float>(FVector::DotProduct(GetVelocity(), GetActorForwardVector()));
				if (RamCool <= 0.f && Ahead > LunarBalance::RamMinSpeed) // náraz: pavouci i stavby hnízd dostanou poškození podle rychlosti
				{
					const FVector Nose = GetActorLocation() + GetActorForwardVector() * 170.0;
					const float Dmg = LunarBalance::Ram(Ahead) * VD.RamMul;
					bool bRam = false;
					TArray<AEnemyUnit*> Rammed;
					for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { if (E->IsTargetable() && FVector::Dist(E->GetActorLocation(), Nose) < 200.0) { Rammed.Add(E); } }
					for (AEnemyUnit* E : Rammed) { E->SetActorLocation(E->GetActorLocation() + GetActorForwardVector() * 160.0 + Up * 30.0); E->TakeHit(Dmg); bRam = true; }
					if (ALunarNest* Ne = ALunarNest::NearestTo(GetWorld(), Nose))
					{
						const int32 I = Ne->NearestPart(Nose, 1200.f);
						if (I >= 0 && FVector::Dist(Ne->PartPos(I), Nose) < LunarNests::PartRadius[static_cast<int32>(Ne->PartKind(I))] + 140.f)
						{
							Ne->HitPart(I, Dmg); bRam = true;
							GetCharacterMovement()->Velocity *= Eco->VehType == 1 ? 0.75f : 0.35f; // stavba vozidlo zabrzdí (těžký sběrač jen trochu)
						}
					}
					if (bRam) { RamCool = 0.45f; LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.8f, 0.6f); }
				}
				Eco->VehPos = GetActorLocation() - Up * VD.CapHalf; Eco->VehRot = GetActorQuat(); Eco->bVehPlaced = true;
				const bool bOn = Eco->StationMenu == 0 && !Eco->IsShopOpen() && PC->IsInputKeyDown(EKeys::LeftMouseButton);
				Eco->SetVacuuming(bOn);
				const double Room = Eco->GetInventoryCapacity() - Eco->GetInventory();
				double Got = 0.0;
				if (bOn && bHasFront && Room > 0.0 && Pl->VacuumStroke(LastFront, Front, GetActorRightVector(), LunarVehicles::Width(Eco->VehType, Eco->VehLevel[2]), 35.0, Room, Got, DriveCarry)) { Eco->AddDust(Got); bDriveSuck = true; }
				else if (bOn && Room <= 0.0) { LockedMsg(TEXT("Zásobník vozidla je plný. Zajeď ke kontejneru a stiskni E.")); }
				LastFront = Front; bHasFront = true;
				VacRate = bOn ? FMath::FInterpTo(VacRate, static_cast<float>(Got / FMath::Max(DeltaSeconds, 0.001f)), DeltaSeconds, 5.f) : 0.f;
				Eco->SetVacFlow(VacRate);
			}
		if (bHeld && bMagnet && Battery <= 0.f) { LockedMsg(TEXT("Baterie je vybitá: magnet ani svítilna nejedou. Dobiješ ji v základně.")); }
		double DriftGot = 0.0;
		if (bHeld && !bMagnet && Eco->bPlanetTools && Eco->GetInventoryCapacity() > Eco->GetInventory())   // závěj ve vchodu vraku
		{
			if (ALunarHomeDust* Hd = ALunarHomeDust::Get(GetWorld())) // prach zanesený do haly
			{
				DriftGot = Hd->Suck(FirstPersonCameraComponent->GetComponentLocation(), FirstPersonCameraComponent->GetForwardVector(), LunarTools::Defs[Eco->ActiveTool].Reach, Eco->GetInventoryCapacity() - Eco->GetInventory(), DeltaSeconds, SuckPoint);
				if (DriftGot > 0.0) { Eco->AddDust(DriftGot); bSuck = true; }
			}
			if (ALunarDig* Dg = DriftGot > 0.0 ? nullptr : ALunarDig::Get(GetWorld()))
			{
				DriftGot = Dg->SuckDrift(FirstPersonCameraComponent->GetComponentLocation(), FirstPersonCameraComponent->GetForwardVector(), LunarTools::Defs[Eco->ActiveTool].Reach, Eco->GetInventoryCapacity() - Eco->GetInventory(), DeltaSeconds, SuckPoint);
				if (DriftGot > 0.0) { Eco->AddDust(DriftGot); bSuck = true; }
			}
		}
		if (bHeld && !bMagPull && DriftGot <= 0.0 && !(bMagnet && Battery <= 0.f))
		{
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			const double Room = Eco->GetInventoryCapacity() - Eco->GetInventory();
			double Sucked = 0.0;
			const FLunarToolDef& TD = LunarTools::Defs[Eco->ActiveTool];
			for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld()))
			{
				double Got = 0.0;
				const FVector Loc = FirstPersonCameraComponent->GetComponentLocation(), Dr = FirstPersonCameraComponent->GetForwardVector();
				const FVector Right = FirstPersonCameraComponent->GetRightVector().RotateAngleAxis(SweepYaw, (GetActorLocation() - Pl->Center()).GetSafeNormal()); // natočení rámečku (R)
				Pl->StrokeMode = bMagnet ? 1 : Eco->ActiveTool == 0 ? 2 : 0;   // magnet jen železo, kartáček i prach posádky
				const float Wd = LunarTools::Width(Eco->ActiveTool, Eco->ToolLevel[Eco->ActiveTool]) * (bMagnet && Eco->GetLevel(TEXT("mag_bp")) > 0 ? 1.5f : 1.f);
				if (Room > 0.0 && Pl->VacuumAtView(Loc, Dr, Right, Wd, TD.Depth, TD.Reach, Room, Got, SuckPoint))
				{
					bSuck = true;
					if (Pl->LastAsh > 0.0) { Got -= Pl->LastAsh; if (ALunarDig* Dg = ALunarDig::Get(GetWorld())) { Dg->OnAsh(Pl->LastAshAt, Pl->LastAsh); } } // prach posádky jde do urny, ne do nádrže
					Eco->IronKg += Pl->LastIron; Eco->GlowKg += Pl->LastGlow;
					const ADayNightDirector* NDN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
					const bool bNightGlow = NDN && NDN->IsNight() && FVector::Dist(GetActorLocation(), Pl->PoleTop()) > 8000.0;   // svítící noční prach dál než 80 m od základny
					if (bNightGlow && NightGlowTip != NDN->GetDay()) { NightGlowTip = NDN->GetDay(); Eco->ShowMessage(FText::FromString(TEXT("Prach tady v noci svítí. Je třikrát cennější, dokud nevyjde slunce.")), 5.f); }
					Sucked += Got; Eco->AddDust(Got * ((bNightGlow || ALunarAmbience::InSilence(GetWorld(), GetActorLocation())) ? 3.0 : 1.0)); // kráter ticha a noční prach: trojnásobek
				}
				else if (Pl->bLastWebbed) { LockedMsg(TEXT("Prach je zapředený pavučinou hnízda. Znič jeho Úl (pravé tlačítko) a pavučina zmizí.")); }
				else if (Pl->LastBlocked == 1) { LockedMsg(TEXT("Rezavý železný prach se lepí na štětiny a ucpává sání. Na ten je MAGNET (stanice NÁSTROJE).")); }
				else if (Pl->LastBlocked == 3) { LockedMsg(Eco->ActiveTool == 5 ? TEXT("Vysavač se sám vypnul. „Tohle nevezmu.“ Tenhle prach patří kartáčku.") : TEXT("Tenhle bělavý prach je jemný jako popel. Vezmi ho kartáčkem (nástroj 1).")); }
				else if (bMagnet && Room > 0.0) { FVector Iron; if (!Pl->NearestKind(GetActorLocation(), 400.0, ALunarPlanet::KIron, Iron)) { LockedMsg(TEXT("Magnet nic nedrží: tady není železný prach. Rezavé žíly hledej dál od základny.")); } }
				break;
			}
			for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld())) { if (!bSuck && Pl->IsOnPad(GetActorLocation())) { LockedMsg(TEXT("Na plo\u0161e z\u00e1kladny prach nen\u00ed. Vys\u00e1vej za oran\u017eov\u00fdm okrajem.")); } break; }
			VacRate = FMath::FInterpTo(VacRate, static_cast<float>(Sucked / FMath::Max(DeltaSeconds, 0.001f)), DeltaSeconds, 5.f);
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(GetWorld()))
			{
				double Got = 0.0;
				if (Room > 0.0 && T->VacuumAtView(ViewLoc, ViewRot.Vector(), FMath::Min(Eco->GetManualRate() * DeltaSeconds, Room), Got, SuckPoint)) { bSuck = true; Eco->AddDust(Got); }
				else if (T->bLastLocked) { LockedMsg(TEXT("Tahle lokace je zam\u010dena. Odemkni ji v obchod\u011b (z\u00e1lo\u017eka Z\u00f3ny).")); }
				break;
			}
		}
		// rámeček záběru na zemi: šířka x hloubka nástroje, natočený podle pohledu + SweepYaw (drž R)
		if (Eco->bPlanetTools)
		{
			if (!SweepFrame)
			{
				SweepFrame = NewObject<USceneComponent>(this);
				SweepFrame->SetUsingAbsoluteLocation(true); SweepFrame->SetUsingAbsoluteRotation(true);
				SweepFrame->SetupAttachment(RootComponent);
				SweepFrame->RegisterComponent();
				for (UStaticMeshComponent*& Bar : SweepBars)
				{
					Bar = NewObject<UStaticMeshComponent>(this);
					Bar->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
					Bar->SetupAttachment(SweepFrame);
					Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bar->SetCastShadow(false);
					Bar->RegisterComponent();
					LunarVisual::Tint(Bar, FLinearColor(1.f, 0.85f, 0.4f), 3.f);
				}
			}
			if (bFree && !bBuild && Tool == 0 && JumperCount() == 0 && PC->IsInputKeyDown(EKeys::R)) { SweepYaw = FMath::Fmod(SweepYaw + 120.f * DeltaSeconds, 360.f); }
			FVector Aim = FVector::ZeroVector;
			ALunarPlanet* Pl = Planet.Get();
			const FVector CamL = FirstPersonCameraComponent->GetComponentLocation();
			const bool bAbove = Pl && FVector::Dist(CamL, Pl->Center()) > Pl->SurfaceRadius(CamL - Pl->Center()) - 60.0;   // pod povrchem (jeskyně, sklep) by paprsek zevnitř koule kreslil rámeček do dálky
			const bool bShowFrame = Pl && bAbove && bFree && !bBuild && !bCarry && Tool == 0 && MapView == 0 && Hand == 0 && HandT < 0.f
				&& Pl->AimAt(FirstPersonCameraComponent->GetComponentLocation(), FirstPersonCameraComponent->GetForwardVector(), LunarTools::Defs[Eco->ActiveTool].Reach, Aim);
			SweepFrame->SetVisibility(bShowFrame, true);
			if (bShowFrame)
			{
				const FLunarToolDef& TD = LunarTools::Defs[Eco->ActiveTool];
				const FVector Nrm = Pl->IsOnPlatform(Aim) ? FVector::UpVector : (Aim - Pl->Center()).GetSafeNormal();
				FVector R = FirstPersonCameraComponent->GetRightVector().RotateAngleAxis(SweepYaw, (GetActorLocation() - Pl->Center()).GetSafeNormal());
				R = (R - Nrm * FVector::DotProduct(R, Nrm)).GetSafeNormal();
				SweepFrame->SetWorldLocationAndRotation(Aim + Nrm * 1.5f, FRotationMatrix::MakeFromYZ(R, Nrm).Rotator());
				const float W = LunarTools::Width(Eco->ActiveTool, Eco->ToolLevel[Eco->ActiveTool]), D = TD.Depth, T = 1.2f;
				SweepBars[0]->SetRelativeLocation(FVector(D * 0.5f, 0, 0)); SweepBars[0]->SetRelativeScale3D(FVector(T, W + T, 0.5f) / 100.f);
				SweepBars[1]->SetRelativeLocation(FVector(-D * 0.5f, 0, 0)); SweepBars[1]->SetRelativeScale3D(FVector(T, W + T, 0.5f) / 100.f);
				SweepBars[2]->SetRelativeLocation(FVector(0, W * 0.5f, 0)); SweepBars[2]->SetRelativeScale3D(FVector(D, T, 0.5f) / 100.f);
				SweepBars[3]->SetRelativeLocation(FVector(0, -W * 0.5f, 0)); SweepBars[3]->SetRelativeScale3D(FVector(D, T, 0.5f) / 100.f);
			}
		}
		{
			const bool bBrush = Tool == 0 && Eco->bPlanetTools && Eco->ActiveTool < 5 && MapView == 0 && !bDrive && Hand == 0;
				UpdateBrush(bBrush, Eco->ActiveTool, bSuck, DeltaSeconds);
				if (bDrive) { ArmR->SetVisibility(false); ArmL->SetVisibility(false); }
				if (Tool == 0 && Eco->bPlanetTools) { VacuumMesh->SetVisibility(!bBrush && !bMagnet && MapView == 0 && !bDrive && Hand == 0); VacuumMesh->SetRelativeScale3D(FVector(1.f)); } // vysavač = nástroj 6
				if (!MagnetMesh && bMagnet) // magnet v ruce (Tools/make_dig_blender.py), připnutý ke kameře jako vysavač
				{
					MagnetMesh = NewObject<UStaticMeshComponent>(this);
					MagnetMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Tool_Magnet.SM_Tool_Magnet")));
					MagnetMesh->SetupAttachment(FirstPersonCameraComponent);
					MagnetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); MagnetMesh->SetCastShadow(false); MagnetMesh->SetOnlyOwnerSee(true);
					MagnetMesh->RegisterComponent();
				}
				if (MagnetMesh)
				{
					MagnetMesh->SetVisibility(bMagnet);
					const float Sh = bSuck || bMagPull ? 1.f : 0.f;
					MagnetMesh->SetRelativeLocationAndRotation(FVector(32.f, 24.f, -26.f) - FVector(0.f, 0.f, 40.f * ToolDrop()) + FMath::VRand() * 0.5f * Sh, FRotator(-12.f + 4.f * Sh, -6.f, 0.f));
				}
		}
		if (Tool == 0) { VacuumMesh->SetRelativeLocation(FVector(48.f, 22.f, -9.f) - FVector(0.f, 0.f, 40.f * ToolDrop()) + (bSuck ? FVector(3.f, 0.f, 0.f) + FMath::VRand() * 0.8f : FVector::ZeroVector)); }

		// Dust motes: ~12 per second from random piles to the nozzle (the Blender nozzle tip is at about -48 cm on local Y).
		FxSpawn = bSuck ? FxSpawn + 12.f * DeltaSeconds : 0.f;
		{ // každý nástroj má vlastní smyčku (kartáček tenký a vysoký ... vysavač hluboký), vozidlo kartáče + ventilátor
			static const TCHAR* ToolLoops[] = { TEXT("SFX_Tool0_Loop"), TEXT("SFX_Tool1_Loop"), TEXT("SFX_Tool2_Loop"), TEXT("SFX_Tool3_Loop"), TEXT("SFX_Tool4_Loop"), TEXT("SFX_Tool5_Loop"), TEXT("SFX_Magnet_Loop") };
			LunarAudio::SetLoopSound(VacuumSound, bDrive ? TEXT("SFX_Veh_Suction_Loop") : Eco->bPlanetTools ? ToolLoops[FMath::Clamp(Eco->ActiveTool, 0, 6)] : ToolLoops[5]);
			LunarAudio::SetOn(VacuumSound, bSuck || bDriveSuck || bMagPull || (bMagnet && bHeld && Battery > 0.f));
		}
		if (bDrive && EngineSound) // motor: výška a hlasitost podle rychlosti; couvání pípá
		{
			const FVector V = GetCharacterMovement()->Velocity;
			const float Ratio = FMath::Clamp(static_cast<float>(V.Size()) / FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f), 0.f, 1.f);
			EngineSound->SetPitchMultiplier(0.75f + 0.55f * Ratio);
			EngineSound->SetVolumeMultiplier(0.25f + 0.4f * Ratio);
			LunarAudio::SetOn(EngineSound, true);
			LunarAudio::SetOn(ReverseSound, FVector::DotProduct(V, GetActorForwardVector()) < -40.0, 0.05f);
		}
		const FVector Nozzle = VacuumMesh->GetComponentTransform().TransformPosition(FVector(0.f, -48.f, 0.f));
		if (bNiagara)
		{
			if (bSuck)
			{
				const FVector Source = SuckPoint + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 5.f); // the stream wanders over the sucked patch
				VacuumFx->SetVariableVec3(FName(TEXT("User.Source")), Source);
				VacuumFx->SetVariableVec3(FName(TEXT("User.Target")), Nozzle);
				if (!VacuumFx->IsActive()) { VacuumFx->Activate(true); }
			}
			else if (VacuumFx->IsActive()) { VacuumFx->Deactivate(); }
		}
		for (int32 i = 0; !bNiagara && i < Fx.Num() && i < Motes.Num(); ++i)
		{
			FFxMote& M = Motes[i];
			FVector P;
			if (M.Age >= M.Life && FxSpawn >= 1.f && bSuck && (P = SuckPoint + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 5.f), true))
			{
				M.Start = P; M.Age = 0.f; M.Life = FMath::FRandRange(0.35f, 0.55f); FxSpawn -= 1.f;
			}
			if (M.Age < M.Life)
			{
				M.Age += DeltaSeconds;
				const float T = FMath::Clamp(M.Age / M.Life, 0.f, 1.f);
				Fx[i]->SetWorldLocation(FMath::Lerp(M.Start, Nozzle, T * T) + FVector(0.f, 0.f, FMath::Sin(T * PI) * 20.f)); // accelerates, small arc
				Fx[i]->SetWorldScale3D(FVector(0.035f * (1.f - 0.6f * T)));
				Fx[i]->SetVisibility(true);
			}
			else { Fx[i]->SetVisibility(false); }
		}
		// Blaster: right mouse button, instant hit, no ammo. ponytail: the vacuum doubles as the gun; 20 damage, 0.35 s between shots.
		// sebrání robota: podržet PMB, když míříš na robota do 3 m; kolem kurzoru se plní kroužek a robot jde do inventáře
		bool bAimRobot = false;
		if (bFree && !bBuild && Eco->bPlanetTools && PC->IsInputKeyDown(EKeys::RightMouseButton))
		{
			FVector VL; FRotator VR;
			PC->GetPlayerViewPoint(VL, VR);
			for (ALunarRobots* R : TActorRange<ALunarRobots>(GetWorld()))
			{
				const int32 Id = R->Aimed(VL, VR.Vector(), 300.f);
				if (Id < 0) { break; }
				bAimRobot = true;
				RobotPickT += DeltaSeconds / 0.8f;
				if (RobotPickT >= 1.f)
				{
					RobotPickT = 0.f;
					const double Kg = R->Pick(Id);
					++Eco->RobotStock;
					Eco->AddDust(Kg);
					LunarAudio::Play2D(this, TEXT("SFX_Clunk"));
					Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Robot sebrán. V inventáři máš %d (polož ho v Stavět > Robot zdarma)."), Eco->RobotStock)), 4.f);
				}
				break;
			}
		}
		if (!bAimRobot) { RobotPickT = 0.f; }
		WebT -= DeltaSeconds; HurtT -= DeltaSeconds;
		TickVitals(DeltaSeconds);
		if (!bDrive && Planet.IsValid()) // pavučina na hráči i zapředená zem zpomalují
		{
			if (WalkBase <= 0.f) { WalkBase = GetCharacterMovement()->MaxWalkSpeed; }
			GetCharacterMovement()->MaxWalkSpeed = WalkBase * (WebT > 0.f ? 0.35f : 1.f) * (ALunarNest::IsWebbed(GetWorld(), GetActorLocation()) ? 0.7f : 1.f) * ALunarMycelium::WalkMul(GetWorld()) * (bSprint ? 1.6f : 1.f) * (PillT > 0.f ? 0.75f : 1.f) * LunarSuit::WalkMul(GetWorld())
				* (Hand == 2 && LunarWeapons::Equipped(Eco) == 1 ? 0.55f : 1.f);   // se signálkou v ruce jde pomalu
		}
		FireCooldown -= DeltaSeconds;
		TickCombat(PC, Eco, DeltaSeconds, bFree && !bBuild && !bAimRobot);
		// PMB s nástrojem v ruce už nestřílí (playtest 16. 11.: dřív vysavač fungoval i jako blaster)
		ShopToggleCooldown -= DeltaSeconds;
		if (!Eco->bPlanetTools && ShopToggleCooldown <= 0.f && (PC->WasInputKeyJustPressed(EKeys::Tab) || (Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::BackSpace))))
		{
			ShopToggleCooldown = 0.3f; // debounce
			const bool bOpen = !Eco->IsShopOpen();
			UE_LOG(LogTemp, Display, TEXT("Lunar: shop %s"), bOpen ? TEXT("open") : TEXT("closed"));
			Eco->SetShopOpen(bOpen);
			PC->bShowMouseCursor = bOpen; // mouse clicks the upgrades; the keyboard (arrows/WASD, Enter, Q/E) works too
			PC->SetIgnoreLookInput(bOpen);
			PC->SetIgnoreMoveInput(bOpen);
			if (bOpen)
			{
				FInputModeGameAndUI Mode;
				Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
				Mode.SetHideCursorDuringCapture(false);
				PC->SetInputMode(Mode);
			}
			else { PC->SetInputMode(FInputModeGameOnly()); }
		}
		// Hand drill: hold Q (needs the "drill" upgrade). Bit = 2 x 2 x 2 voxels of 2.5 cm (5 cm) + the "bit" upgrades (2 voxels wider per level).
		// Digs inside the 5 x 5 m zones, and anywhere deeper than 1 m (tunnels). Deeper voxels give more dust; stops when the backpack is full.
		DrillCooldown -= DeltaSeconds;
		const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Headlamp->SetVisibility(Feet.Z < LunarArena::Floor.Z - 40.0); // dark below the slab
		if (!HeadSpot) // čelovka: jasný kužel před hráčem, rozsvítí se se soumrakem
		{
			HeadSpot = NewObject<USpotLightComponent>(this);
			HeadSpot->SetupAttachment(FirstPersonCameraComponent); HeadSpot->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
			HeadSpot->SetIntensityUnits(ELightUnits::Candelas); HeadSpot->SetIntensity(0.f); HeadSpot->SetAttenuationRadius(3200.f);
			HeadSpot->SetInnerConeAngle(13.f); HeadSpot->SetOuterConeAngle(24.f); HeadSpot->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
			HeadSpot->SetCastShadows(true); HeadSpot->SetVolumetricScatteringIntensity(0.f);
			HeadSpot->RegisterComponent();
		}
		{
			const ADayNightDirector* HDN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
			const float Want = (HDN && HDN->IsDark() && !bDrive && !HideSpot.IsValid() && !Planet.IsValid()) ? 1400.f : 0.f;   // jen stará plochá aréna; na Měsíci svítí baterka [L] (testeři: čelovka 1400 cd v noci přepalovala obraz)
			HeadSpot->SetIntensity(FMath::FInterpConstantTo(HeadSpot->Intensity, Want, DeltaSeconds, 1400.f));
			HeadSpot->SetVisibility(HeadSpot->Intensity > 1.f);
		}
		if (!Eco->IsShopOpen() && DrillCooldown <= 0.f && bHasDrill && !bBuild && (PC->IsInputKeyDown(EKeys::Q) || (Tool == 1 && PC->IsInputKeyDown(EKeys::LeftMouseButton))))
		{
			DrillCooldown = 0.1f;
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(GetWorld()))
			{
				double Dust = 0.0; int32 Voxels = 0;
				if (T->DigAtView(ViewLoc, ViewRot.Vector(), 1 + static_cast<int32>(Eco->GetEffectSum(ELunarUpgradeEffect::DrillSize)), Eco->GetInventoryCapacity() - Eco->GetInventory(), Dust, Voxels))
				{
					Eco->AddDust(Dust);
					Eco->SetLevel(FName(TEXT("stat_dug")), Eco->GetLevel(FName(TEXT("stat_dug"))) + Voxels);
					LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.25f);
				}
				else if (T->bLastCrust) { LockedMsg(TEXT("Tvrd\u00e1 krusta. Prokopat ji jde jen v kopac\u00edm m\u00edst\u011b lokace (oran\u017eov\u00fd \u010dtverec 5\u00d75 m), pod 1 m pak i do stran.")); }
				else if (T->bLastLocked) { LockedMsg(TEXT("Tahle lokace je zam\u010dena. Odemkni ji v obchod\u011b (z\u00e1lo\u017eka Z\u00f3ny).")); }
				break;
			}
		}		// E next to a quest giver talks to them; otherwise it unlocks a zone (below).
		// Bat (tool 3): LMB swings and hits beetles up to 2.8 m in front (45 damage, knocks them back).
		SwingLeft = FMath::Max(0.f, SwingLeft - DeltaSeconds);
		if (Tool == 2)
		{
			if (bFree && !bBuild && SwingLeft <= 0.f && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
			{
				SwingLeft = 0.35f;
				LunarAudio::Play2D(this, TEXT("SFX_Hit"), 0.4f);
				FVector ViewLoc; FRotator ViewRot;
				PC->GetPlayerViewPoint(ViewLoc, ViewRot);
				const FVector Push = FVector(ViewRot.Vector().X, ViewRot.Vector().Y, 0.0).GetSafeNormal() * 120.0;
				TArray<AEnemyUnit*> Hit;
				for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld()))
				{
					const FVector To = E->GetActorLocation() - ViewLoc;
					if (To.Size() < 280.f && FVector::DotProduct(To.GetSafeNormal(), ViewRot.Vector()) > 0.4f) { Hit.Add(E); }
				}
				for (AEnemyUnit* E : Hit) { E->SetActorLocation(E->GetActorLocation() + Push); E->TakeHit(LunarBalance::Crowbar); }
			}
			const float A = SwingLeft > 0.f ? FMath::Sin((1.f - SwingLeft / 0.35f) * PI) : 0.f;
			VacuumMesh->SetRelativeRotation(FRotator(55.f - 100.f * A, -20.f * A, 0.f));
		}
		if (Eco->StationMenu == 0 && Eco->bPlanetTools && !Eco->bShowEnd && PC->WasInputKeyJustPressed(EKeys::E)) // stanice, kontejner, vozidlo: pohled na ně do 5 m
			{
				FVector VL; FRotator VR;
				PC->GetPlayerViewPoint(VL, VR);
				if (bDrive) // z vozidla: paprsek z předku vozidla (kamera je za ním)
				{
					VL = GetActorLocation() + GetActorUpVector() * 30.0;
					VR = GetActorForwardVector().Rotation();
				}
				FHitResult SH;
				FCollisionQueryParams SQ(SCENE_QUERY_STAT(Station), false, this);
				const bool bHit = GetWorld()->LineTraceSingleByChannel(SH, VL, VL + VR.Vector() * (bDrive ? 380.f : 500.f), ECC_Visibility, SQ);
				ALunarFinale* Fin = bDrive ? nullptr : ALunarFinale::Get(GetWorld());
				ALunarBelts* HitBelts = bHit ? Cast<ALunarBelts>(SH.GetActor()) : nullptr;
				int32 Ct = HitBelts ? HitBelts->ContainerOf(SH.GetComponent()) : -1;
				if (Ct < 0) // míření vedle (zem u kontejneru, pás pod ním): stačí být u kontejneru
				{
					for (ALunarBelts* Bl : TActorRange<ALunarBelts>(GetWorld())) { const int32 Near = Bl->ContainerNear(bHit ? FVector(SH.ImpactPoint) : GetActorLocation(), bHit ? 180.f : 250.f); if (Near >= 0) { HitBelts = Bl; Ct = Near; } break; }
				}
				double TankerGot = 0.0;
				ALunarTower* Tw = bHit ? Cast<ALunarTower>(SH.GetActor()) : nullptr; // věž / sklad munice: vysypat prach
				if (!Tw && !bDrive && Ct < 0) { Tw = ALunarTower::Near(GetWorld(), bHit ? FVector(SH.ImpactPoint) : GetActorLocation(), 260.f); }
				ALunarBellwether* Bw = bDrive ? nullptr : ALunarBellwether::Get(GetWorld());
				if (!bDrive && ALunarHideSpot::UseE(GetWorld(), this)) {} // úkryt: zalézt / vylézt
				else if (Fin && Fin->Use(bHit ? SH.GetComponent() : nullptr, GetActorLocation())) {} // BATSIGNAL, auto v kráteru (konec hry)
				else if (Bw && Bw->UseLever(bHit ? SH.GetComponent() : nullptr, GetActorLocation())) {} // nouzová páka v hale
				else if (ALunarArmory* Arm = bDrive ? nullptr : ALunarArmory::Get(GetWorld()); Arm && Arm->UsePickup(bHit ? SH.GetComponent() : nullptr, GetActorLocation())) {} // pistole na stole, houby z meteoritu, skříňka a duhové tlačítko
				else if (ALunarRobots* Rb = bDrive ? nullptr : (TActorIterator<ALunarRobots>(GetWorld()) ? *TActorIterator<ALunarRobots>(GetWorld()) : nullptr); Rb && Rb->Unweb(VL, VR.Vector())) // zapředený robot: E strhne pavučinu
				{
					LunarAudio::Play2D(this, TEXT("SFX_Web"), 0.6f, 1.4f);
					Eco->ShowMessage(FText::FromString(TEXT("Strhl jsi z robota pavučinu. Jede dál.")), 2.5f);
				}
				else if (Tw && (Tw->Kind == ETowerKind::Heavy || Tw->Kind == ETowerKind::Light)) { Eco->ShowMessage(FText::FromString(Tw->Kind == ETowerKind::Heavy ? TEXT("Těžká věž střílí cihly: veď k ní pás z lisu, nebo ji postav k plnému skladu munice.") : TEXT("Reflektor munici nepotřebuje.")), 3.f); }
				else if (Tw)
				{
					const double Took = Tw->AcceptDust(Eco->PourUpTo(Tw->DustRoom()));
					if (Took >= 0.01) { LunarAudio::PlayAt(this, TEXT("SFX_Pour_Container"), Tw->GetActorLocation()); }
					Eco->ShowMessage(FText::FromString(Took >= 0.01 ? FString::Printf(TEXT("Vysypáno %.1f kg prachu jako munice (%s)."), Took, *Tw->Label()) : Tw->DustRoom() < 0.01 ? FString(TEXT("Zásobník je plný.")) : FString(TEXT("Nemáš u sebe žádný prach."))), 3.f);
				}
				else if (Ct >= 0) // vysypat prach do kontejneru
				{
					const double Took = Eco->PourUpTo(HitBelts->ContainerFree(Ct));
					HitBelts->ContainerAdd(Ct, Took);
					if (Took >= 0.01) { LunarAudio::PlayAt(this, TEXT("SFX_Pour_Container"), HitBelts->ContainerPos(Ct)); }
					Eco->ShowMessage(FText::FromString(Took >= 0.01 ? FString::Printf(TEXT("Vysypáno %.1f kg do kontejneru."), Took) : HitBelts->ContainerFree(Ct) < 0.01 ? FString(TEXT("Kontejner je plný. Veď z něj pás do základny.")) : FString(TEXT("Nemáš u sebe žádný prach."))), 3.f);
				}
				else if (!bDrive && bHit && (TankerGot = PickTanker(Eco, FVector(SH.ImpactPoint))) > 0.0) { Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Sebral jsi tanker: %.1f kg prachu."), TankerGot)), 2.f); }
				else if (bDrive) { ExitVehicle(Eco); }
				else if (ALunarVehicle* Veh = bHit ? Cast<ALunarVehicle>(SH.GetActor()) : nullptr) { EnterVehicle(Veh, Eco); }
				else if (ALunarStation* St = bHit ? Cast<ALunarStation>(SH.GetActor()) : nullptr) { const FVector At = SH.ImpactPoint; St->Use(Eco, PC, SH.GetComponent(), &At); }
			}
		if (Eco->bPlanetTools) { TickShakeOff(PC, DeltaSeconds); } // R: setřást skákače z hledí
		if (Eco->bPlanetTools && bFree && !bBuild && PC->WasInputKeyJustPressed(EKeys::U)) // U u věže: vylepšení za chitin
		{
			if (ALunarTower* T = ALunarTower::Near(GetWorld(), GetActorLocation(), 520.f)) { T->Upgrade(); }
			else { LockedMsg(TEXT("Stoupni si k věži (do 5 m) a stiskni U: vylepšení za chitin.")); }
		}
		bool bTalked = false;
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			for (AQuestGiver* G : TActorRange<AQuestGiver>(GetWorld()))
			{
				if (FVector::Dist(G->GetActorLocation(), GetActorLocation()) < 350.f) { G->Talk(Eco); bTalked = true; break; }
			}
		}
		// Drone terminal: T builds one where the crosshair points; next to one E gives it a drone, R takes one back.
		auto Say = [&](const FString& Msg) { Eco->ShowMessage(FText::FromString(Msg), 4.f); };
		if (bFree && !bBuild && PC->WasInputKeyJustPressed(EKeys::T))
		{
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(PlaceTerminal), true, this);
			const ALunarTerrain* Ground = GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewRot.Vector() * 1000.f, ECC_Visibility, Q) ? Cast<ALunarTerrain>(Hit.GetActor()) : nullptr;
			if (!Ground || !Ground->IsOpenAt(Hit.ImpactPoint.X, Hit.ImpactPoint.Y)) { Say(TEXT("Termin\u00e1l jde postavit jen na zem v odem\u010den\u00e9 lokaci (mi\u0159 na zem, do 10 m).")); }
			else if (Eco->GetCredits() < ADroneTerminal::Cost) { Say(FString::Printf(TEXT("Dronov\u00fd termin\u00e1l stoj\u00ed %.0f kredit\u016f."), ADroneTerminal::Cost)); }
			else
			{
				Eco->AddCredits(-ADroneTerminal::Cost);
				GetWorld()->SpawnActor<ADroneTerminal>(FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, LunarArena::Floor.Z), FRotator::ZeroRotator);
				Say(TEXT("Termin\u00e1l postaven. U n\u011bj: E p\u0159id\u00e1 dron, R ubere dron, F prod\u00e1 prach."));
			}
		}
		ADroneTerminal* NearTerminal = nullptr;
		for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { if (FVector::Dist2D(DT->GetActorLocation(), GetActorLocation()) < 300.f) { NearTerminal = DT; break; } }
		if (NearTerminal && !bTalked && PC->WasInputKeyJustPressed(EKeys::E))
		{
			int32 Units = 0, Assigned = 0;
			for (AAutomationUnit* U : TActorRange<AAutomationUnit>(GetWorld())) { ++Units; }
			for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { Assigned += DT->AssignedDrones; }
			if (Assigned < Units) { NearTerminal->AssignedDrones++; Say(FString::Printf(TEXT("Dron p\u0159i\u0159azen, termin\u00e1l m\u00e1 %d."), NearTerminal->AssignedDrones)); }
			else { Say(TEXT("Nem\u00e1\u0161 voln\u00fd dron. Kup dal\u0161\u00ed v obchod\u011b.")); }
		}
		if (!bBuild && NearTerminal && PC->WasInputKeyJustPressed(EKeys::R) && NearTerminal->AssignedDrones > 0)
		{
			NearTerminal->AssignedDrones--;
			Say(FString::Printf(TEXT("Dron uvoln\u011bn, termin\u00e1l m\u00e1 %d."), NearTerminal->AssignedDrones));
		}
		// G: aim at a terminal to pick it, then at a belt: its drones carry the dust to that belt. G on the terminal again unlinks it.
		if (bFree && Fab && PC->WasInputKeyJustPressed(EKeys::G))
		{
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(LinkTerminal), true, this);
			if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewRot.Vector() * 1500.f, ECC_Visibility, Q))
			{
				if (ADroneTerminal* DT = Cast<ADroneTerminal>(Hit.GetActor()))
				{
					FIntPoint L;
					if (LinkSel.Get() == DT && Fab->LinkOf(DT, L)) { Fab->Unlink(DT); LinkSel.Reset(); Say(TEXT("Drony zase nos\u00ed prach do termin\u00e1lu.")); }
					else { LinkSel = DT; Say(TEXT("Termin\u00e1l vybr\u00e1n. Zami\u0159 na p\u00e1s a stiskni G.")); }
				}
				else if (LinkSel.IsValid() && Hit.GetActor() == Fab && Fab->IsBelt(ALunarFactory::CellOf(Hit.ImpactPoint - Hit.ImpactNormal * 5.0)))
				{
					Fab->Link(LinkSel.Get(), ALunarFactory::CellOf(Hit.ImpactPoint - Hit.ImpactNormal * 5.0));
					LinkSel.Reset();
					Say(TEXT("P\u00e1s propojen: drony budou nosit prach na n\u011bj."));
				}
				else if (LinkSel.IsValid()) { Say(TEXT("G: zam\u00ed\u0159 na p\u00e1s.")); } // jinak je G prachová clona
			}
		}
		if (PC->WasInputKeyJustPressed(EKeys::F))
		{
			for (const ADustDepot* D : TActorRange<ADustDepot>(GetWorld()))
			{
				if (FVector::Dist(D->GetActorLocation(), GetActorLocation()) < 600.f) { if (Eco->SellInventory() >= 1.0) { const_cast<ADustDepot*>(D)->LaunchFx(); } break; }
			}
			if (NearTerminal) { Eco->SellInventory(); }
		}
	}
}

void AMyProjectCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AMyProjectCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AMyProjectCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMyProjectCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMyProjectCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMyProjectCharacter::LookInput);
	}
	else
	{
		UE_LOG(LogMyProject, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AMyProjectCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AMyProjectCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X * LunarSettings::Get().Sens, LookAxisVector.Y * LunarSettings::Get().Sens); // citlivost myši z nastavení

}

void AMyProjectCharacter::DoAim(float Yaw, float Pitch)
{
	if (const APlayerController* Pc = Cast<APlayerController>(GetController()); Pc && Pc->IsLookInputIgnored()) { return; }
	if (ALunarPlanet* Pl = Planet.Get())
	{
		AddActorWorldRotation(FQuat((GetActorLocation() - Pl->Center()).GetSafeNormal(), FMath::DegreesToRadians(Yaw)));
		PlanetPitch = FMath::Clamp(PlanetPitch - Pitch, -89.f, 89.f);
		return;
	}
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AMyProjectCharacter::DoMove(float Right, float Forward)
{
	if (bDrive && Planet.IsValid()) // vozidlo: W/S plyn a couvání, A/D zatáčí (při couvání obráceně)
	{
		const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
		const float Turn = LunarVehicles::Turn(Eco ? Eco->VehType : 0, Eco ? Eco->VehLevel[1] : 0) * GetWorld()->GetDeltaSeconds() * Right * (Forward < -0.1f ? -1.f : 1.f);
		AddActorWorldRotation(FQuat((GetActorLocation() - Planet->Center()).GetSafeNormal(), FMath::DegreesToRadians(Turn)));
		AddMovementInput(GetActorForwardVector(), Forward);
		return;
	}
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

FVector AMyProjectCharacter::DriveCam() const
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const FLunarVehicleDef& VD = Eco ? Eco->VehDef() : LunarVehicles::Defs[0];
	return FVector(-VD.CamBack, 0.f, VD.CamUp);
}

void AMyProjectCharacter::SetupDriveExtras(const FLunarVehicleDef& VD, bool bOn)
{
	// sběrač: točící se válec, dva reflektory z kabiny a oranžové majáky na střeše (zametač nic z toho nemá)
	if (DriveDrum) { DriveDrum->DestroyComponent(); DriveDrum = nullptr; }
	for (USceneComponent* L : DriveLights) { if (L) { L->DestroyComponent(); } }
	DriveLights.Reset(); DriveBeacons.Reset();
	if (!bOn || !VD.Drum || !DriveMesh) { return; }
	DriveDrum = NewObject<UStaticMeshComponent>(this);
	DriveDrum->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, VD.Drum));
	DriveDrum->SetupAttachment(DriveMesh); DriveDrum->SetRelativeLocation(FVector(275.f, 0.f, 45.f));
	DriveDrum->SetCollisionEnabled(ECollisionEnabled::NoCollision); DriveDrum->SetCastShadow(false);
	DriveDrum->RegisterComponent();
	for (const float Y : { -60.f, 60.f })
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(this);
		L->SetupAttachment(DriveMesh); L->SetRelativeLocationAndRotation(FVector(196.f, Y, 158.f), FRotator(-12.f, 0.f, 0.f));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(900.f); L->SetAttenuationRadius(4500.f);
		L->SetInnerConeAngle(14.f); L->SetOuterConeAngle(30.f); L->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f)); L->SetCastShadows(false); L->ShadowResolutionScale = 0.5f;
		L->RegisterComponent(); DriveLights.Add(L);
	}
	for (const float Y : { -92.f, 92.f })
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(DriveMesh); L->SetRelativeLocation(FVector(155.f, Y, 312.f));
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f); L->SetAttenuationRadius(900.f);
		L->SetLightColor(FLinearColor(1.f, 0.45f, 0.05f)); L->SetCastShadows(false);
		L->RegisterComponent(); DriveLights.Add(L); DriveBeacons.Add(L);
	}
}

void AMyProjectCharacter::EnterVehicle(AActor* Vehicle, ULunarEconomySubsystem* Eco)
{
	ALunarPlanet* Pl = Planet.Get();
	if (!Pl || !Vehicle || !Eco) { return; }
	const FVector Up = (Vehicle->GetActorLocation() - Pl->Center()).GetSafeNormal();
	const FLunarVehicleDef& VD = Eco->VehDef();
	SetActorLocationAndRotation(Vehicle->GetActorLocation() + Up * (VD.CapHalf + 4.0), Vehicle->GetActorQuat(), false, nullptr, ETeleportType::TeleportPhysics);
	Vehicle->Destroy();
	Eco->EnterVehicle();
	bDrive = true; bHasFront = false; bCarry = false;
	if (!DriveMesh)
	{
		DriveMesh = NewObject<UStaticMeshComponent>(this);

		DriveMesh->SetupAttachment(GetCapsuleComponent());

		DriveMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DriveMesh->SetCastShadow(false);
		DriveMesh->RegisterComponent();
	}
	DriveMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, VD.Mesh));
	DriveMesh->SetRelativeLocation(FVector(0.f, 0.f, -VD.CapHalf));
	DriveMesh->SetVisibility(true);
	SetupDriveExtras(VD);
	Body->SetVisibility(false);
	if (!EngineSound) { EngineSound = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Veh_Engine_Loop"), 0.4f, 0.f); ReverseSound = LunarAudio::MakeLoop(RootComponent, TEXT("SFX_Veh_Reverse_Loop"), 0.35f, 0.f); }
	LunarAudio::Play2D(this, TEXT("SFX_Veh_Start"));
	GetCapsuleComponent()->SetCapsuleSize(VD.CapR, VD.CapHalf);
	SavedWalk = GetCharacterMovement()->MaxWalkSpeed; SavedAccel = GetCharacterMovement()->MaxAcceleration;
	GetCharacterMovement()->MaxWalkSpeed = LunarVehicles::Speed(Eco->VehType, Eco->VehLevel[1]);
	GetCharacterMovement()->MaxAcceleration = 500.f + 100.f * Eco->VehLevel[1];
	FirstPersonCameraComponent->SetRelativeLocation(DriveCam());
	PlanetPitch = -16.f;
	Eco->ShowMessage(FText::FromString(TEXT("Jedeš! W/S plyn, A/D a myš zatáčí, LMB sání. E u kontejneru vysype zásobník, jinde vystoupíš.")), 6.f);
}

void AMyProjectCharacter::ExitVehicle(ULunarEconomySubsystem* Eco, const FTransform* LeaveAt)
{
	ALunarPlanet* Pl = Planet.Get();
	if (!Pl || !bDrive || !Eco) { return; }
	const FVector CarAt = LeaveAt ? LeaveAt->GetLocation() : GetActorLocation();
	const FVector Up = (CarAt - Pl->Center()).GetSafeNormal();
	const FLunarVehicleDef& VD = Eco->VehDef();
	const FVector Ground = CarAt - Up * VD.CapHalf;
	const FQuat Rot = LeaveAt ? LeaveAt->GetRotation() : GetActorQuat();
	bDrive = false; bDriveLast = false;
	LunarAudio::SetOn(EngineSound, false, 0.4f); LunarAudio::SetOn(ReverseSound, false, 0.05f);
	LunarAudio::Play2D(this, TEXT("SFX_Veh_Stop"), 0.8f);
	DriveMesh->SetVisibility(false);
	SetupDriveExtras(VD, false);
	Body->SetVisibility(true);
	GetCapsuleComponent()->SetCapsuleSize(34.f, 88.f);
	GetCharacterMovement()->MaxWalkSpeed = SavedWalk; GetCharacterMovement()->MaxAcceleration = SavedAccel;
	FirstPersonCameraComponent->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	PlanetPitch = 0.f;
	if (!LeaveAt) { SetActorLocation(GetActorLocation() - GetActorRightVector() * (VD.CapR + 90.0) + Up * 10.0 - Up * (VD.CapHalf - 88.0), false, nullptr, ETeleportType::TeleportPhysics); } // vystoupí vlevo
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ALunarVehicle>(Ground, Rot.Rotator(), P);
	Eco->ExitVehicle();
	Eco->VehPos = Ground; Eco->VehRot = Rot; Eco->bVehPlaced = true;
}

void AMyProjectCharacter::DoJumpStart()
{
	if (bDrive || DeathT >= 0.f || HideSpot.IsValid()) { return; } // v úkrytu je mezerník zadržení dechu
	if (GetCharacterMovement()->IsMovingOnGround() && !UseStamina(10.f)) { return; } // skok stojí výdrž
	// pass Jump to the character
	Jump();
}

void AMyProjectCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

// lunar.vitaltest: bez prachu kousnutí (postupná ztráta), pavučinová koule (zalepený dílek), léčení, smrt a probuzení v hale.
static FAutoConsoleCommandWithWorld GVitalTest(TEXT("lunar.vitaltest"), TEXT("Headless test of health, webs, stamina and death"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			AMyProjectCharacter* Me = W->GetFirstPlayerController() ? Cast<AMyProjectCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			ULunarEconomySubsystem* E = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Me || !E) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: vitaltest t=%d %s hp=%.1f pend=%.1f webs=%d stam=%.0f death=%.1f dust=%.1f credits=%.0f"), N, What, Me->HP, Me->HPPending, Me->WebDots.Num(), Me->Stamina, Me->DeathT, E->GetInventory(), E->GetCredits()); };
			if (N == 1) { E->TakeDust(E->GetInventory()); Me->HP = 100.f; Log(TEXT("start")); }
			if (N == 2) { E->AddDust(5.0); Me->Bitten(0.25f, Me->GetActorLocation() + FVector(200, 0, 0)); Log(TEXT("bite with dust (shield)")); }
			if (N == 4) { E->TakeDust(E->GetInventory()); Me->Bitten(0.25f, Me->GetActorLocation() + FVector(200, 0, 0)); Log(TEXT("bite no dust")); }
			if (N == 5 || N == 6) { Log(TEXT("draining")); }
			if (N == 7) { Me->WebHit(25.f, 8.f, 2.5f); Log(TEXT("big web")); }
			if (N == 10 || N == 16) { Log(TEXT("web dot")); }
			if (N == 24) { Log(TEXT("regen")); }
			if (N == 25) { Me->Hurt(200.f); Log(TEXT("lethal")); }
			if (N == 29 || N == 31) { Log(TEXT("after death")); }
			if (N == 32) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.f, true, 4.f);
	}));
