// Copyright Epic Games, Inc. All Rights Reserved.

#include "MyProjectCharacter.h"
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
#include "Lunar/LunarFx.h"
#include "Lunar/LunarAudio.h"
#include "NiagaraComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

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
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Held vacuum. The Blender nozzle ends up on -Y in Unreal, so yaw 90 turns it forward. ponytail: fixed hand offset, tune by eye.
	VacuumMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Vacuum"));
	VacuumMesh->SetupAttachment(FirstPersonCameraComponent);
	VacuumMesh->SetRelativeLocationAndRotation(FVector(45.f, 22.f, -26.f), FRotator(0.f, 90.f, 0.f));
	VacuumMesh->SetOnlyOwnerSee(true);
	VacuumMesh->SetCollisionProfileName(FName("NoCollision"));
	VacuumMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VacuumAsset(TEXT("/Game/Art/Meshes/SM_Vacuum.SM_Vacuum"));
	if (VacuumAsset.Succeeded()) { VacuumMesh->SetStaticMesh(VacuumAsset.Object); }

	VacuumSound = CreateDefaultSubobject<UAudioComponent>(TEXT("VacuumSound"));
	VacuumSound->SetupAttachment(VacuumMesh);
	VacuumSound->SetAutoActivate(false);
	VacuumSound->SetVolumeMultiplier(0.35f);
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
	GetCharacterMovement()->JumpZVelocity = 300.f;

	PrimaryActorTick.bCanEverTick = true;
}

void AMyProjectCharacter::BeginPlay()
{
	Super::BeginPlay();
	VacuumSound->SetSound(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX_VacuumLoop.SFX_VacuumLoop")));
	if (UNiagaraSystem* Sys = GetDefault<ULunarEconomySettings>()->VacuumEffect.LoadSynchronous()) { VacuumFx->SetAsset(Sys); bNiagara = true; }
	if (Fx.Num() > 0) { LunarVisual::Tint(Fx[0], LunarVisual::Dust); }
	for (UStaticMeshComponent* C : Fx) { if (C && C != Fx[0]) { C->SetMaterial(0, Fx[0]->GetMaterial(0)); } }
}

void AMyProjectCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); Eco && PC)
	{
		auto LockedMsg = [&](const TCHAR* Text)
		{
			static double Last = -100.0;
			const double Now = GetWorld()->GetTimeSeconds();
			if (Now - Last > 4.0) { Last = Now; Eco->ShowMessage(FText::FromString(Text), 3.f); }
		};
		// Vacuum: LMB sucks the top dust layers of the ground where the crosshair points, in any unlocked location.
		FVector SuckPoint = FVector::ZeroVector;
		bool bSuck = false;
		const bool bHeld = !Eco->IsShopOpen() && PC->IsInputKeyDown(EKeys::LeftMouseButton);
		Eco->SetVacuuming(bHeld);
		if (bHeld)
		{
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			const double Room = Eco->GetInventoryCapacity() - Eco->GetInventory();
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(GetWorld()))
			{
				double Got = 0.0;
				if (Room > 0.0 && T->VacuumAtView(ViewLoc, ViewRot.Vector(), FMath::Min(Eco->GetManualRate() * DeltaSeconds, Room), Got, SuckPoint)) { bSuck = true; Eco->AddDust(Got); }
				else if (T->bLastLocked) { LockedMsg(TEXT("Tahle lokace je zam\u010dena. Odemkni ji v obchod\u011b (z\u00e1lo\u017eka Z\u00f3ny).")); }
				break;
			}
		}		VacuumMesh->SetRelativeLocation(FVector(45.f, 22.f, -26.f) + (bSuck ? FVector(3.f, 0.f, 0.f) + FMath::VRand() * 0.8f : FVector::ZeroVector));

		// Dust motes: ~12 per second from random piles to the nozzle (the Blender nozzle tip is at about -48 cm on local Y).
		FxSpawn = bSuck ? FxSpawn + 12.f * DeltaSeconds : 0.f;
		if (bSuck && !VacuumSound->IsPlaying()) { VacuumSound->Play(); }
		else if (!bSuck && VacuumSound->IsPlaying()) { VacuumSound->FadeOut(0.15f, 0.f); }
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
		FireCooldown -= DeltaSeconds;
		if (!Eco->IsShopOpen() && FireCooldown <= 0.f && PC->IsInputKeyDown(EKeys::RightMouseButton))
		{
			FireCooldown = 0.35f;
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			const FVector End = ViewLoc + ViewRot.Vector() * 6000.f;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(Blaster), false, this);
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, End, ECC_Visibility, Params);
			LunarFx::Tracer(GetWorld(), VacuumMesh->GetComponentTransform().TransformPosition(FVector(0.f, -48.f, 0.f)), bHit ? FVector(Hit.ImpactPoint) : End);
			LunarAudio::Play2D(this, TEXT("SFX_Shoot"), 0.5f);
			if (AEnemyUnit* Enemy = bHit ? Cast<AEnemyUnit>(Hit.GetActor()) : nullptr) { Enemy->TakeHit(20.f); }
		}
		ShopToggleCooldown -= DeltaSeconds;
		if (ShopToggleCooldown <= 0.f && (PC->WasInputKeyJustPressed(EKeys::Tab) || (Eco->IsShopOpen() && PC->WasInputKeyJustPressed(EKeys::BackSpace))))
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
		if (!Eco->IsShopOpen() && DrillCooldown <= 0.f && Eco->GetLevel(FName(TEXT("drill"))) > 0 && PC->IsInputKeyDown(EKeys::Q))
		{
			DrillCooldown = 0.1f;
			FVector ViewLoc; FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			for (ALunarTerrain* T : TActorRange<ALunarTerrain>(GetWorld()))
			{
				double Dust = 0.0; int32 Voxels = 0;
				if (T->DigAtView(ViewLoc, ViewRot.Vector(), 2 + static_cast<int32>(Eco->GetEffectSum(ELunarUpgradeEffect::DrillSize)), Eco->GetInventoryCapacity() - Eco->GetInventory(), Dust, Voxels))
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
		bool bTalked = false;
		if (PC->WasInputKeyJustPressed(EKeys::E))
		{
			for (AQuestGiver* G : TActorRange<AQuestGiver>(GetWorld()))
			{
				if (FVector::Dist(G->GetActorLocation(), GetActorLocation()) < 350.f) { G->Talk(Eco); bTalked = true; break; }
			}
		}
		if (!bTalked && PC->WasInputKeyJustPressed(EKeys::E))
		{
			ADustZone* Best = nullptr;
			for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
			{
				if (!Z->bUnlocked && FVector::Dist(Z->GetActorLocation(), GetActorLocation()) < 500.f && (!Best || FVector::Dist(Z->GetActorLocation(), GetActorLocation()) < FVector::Dist(Best->GetActorLocation(), GetActorLocation()))) { Best = Z; }
			}
			if (Best) { Best->TryUnlock(); }
		}
		if (PC->WasInputKeyJustPressed(EKeys::F))
		{
			for (const ADustDepot* D : TActorRange<ADustDepot>(GetWorld()))
			{
				if (FVector::Dist(D->GetActorLocation(), GetActorLocation()) < 450.f) { Eco->SellInventory(); break; }
			}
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
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AMyProjectCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AMyProjectCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AMyProjectCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AMyProjectCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}
