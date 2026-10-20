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

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	// Moon: 1.62 / 9.81 of Earth gravity; jump tuned so a jump is ~2.8 m (ponytail: tune in BP if it feels off)
	GetCharacterMovement()->GravityScale = 0.165f;
	GetCharacterMovement()->JumpZVelocity = 300.f;

	PrimaryActorTick.bCanEverTick = true;
}

void AMyProjectCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>(); Eco && PC)
	{
		// Manual vacuuming needs real dust: the nearest unlocked zone with dust within reach (2D).
		ADustZone* Nearest = nullptr;
		float BestD = 230.f;
		for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
		{
			const float D = FVector::Dist2D(Z->GetActorLocation(), GetActorLocation());
			if (Z->bUnlocked && Z->Dust > 0.0 && D < BestD) { BestD = D; Nearest = Z; }
		}
		Eco->SetVacuumZone(Nearest);
		Eco->SetVacuuming(!Eco->IsShopOpen() && PC->IsInputKeyDown(EKeys::LeftMouseButton));
		// Feedback: the held vacuum shakes and pushes forward while it really sucks dust.
		const bool bSuck = Eco->IsVacuuming() && Eco->HasVacuumTarget();
		VacuumMesh->SetRelativeLocation(FVector(45.f, 22.f, -26.f) + (bSuck ? FVector(3.f, 0.f, 0.f) + FMath::VRand() * 0.8f : FVector::ZeroVector));
		if (PC->WasInputKeyJustPressed(EKeys::Tab))
		{
			const bool bOpen = !Eco->IsShopOpen();
			Eco->SetShopOpen(bOpen);
			PC->bShowMouseCursor = bOpen;
			PC->SetIgnoreLookInput(bOpen);
			if (bOpen) { PC->SetInputMode(FInputModeGameAndUI()); } else { PC->SetInputMode(FInputModeGameOnly()); }
		}
		if (PC->WasInputKeyJustPressed(EKeys::E))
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
		// Keys 1..6 buy the matching upgrade from the settings table.
		const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
		const TArray<FLunarUpgradeDef>& Ups = GetDefault<ULunarEconomySettings>()->Upgrades;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Keys) && i < Ups.Num(); ++i)
		{
			if (PC->WasInputKeyJustPressed(Keys[i])) { Eco->BuyUpgrade(Ups[i].Id); }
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
