#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADroneTerminal::ADroneTerminal()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/Art/Meshes/SM_DroneTerminal.SM_DroneTerminal"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// ponytail: engine cube as the terminal, replace with a Blender model
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	bModel = Model.Succeeded();
	if (bModel) { Body->SetStaticMesh(Model.Object); } // Blender: plinth, column, landing pad
	else if (Cube.Succeeded()) { Body->SetStaticMesh(Cube.Object); Body->SetRelativeLocation(FVector(0, 0, 70)); Body->SetRelativeScale3D(FVector(0.6, 0.6, 1.4)); }
	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	Disc->SetupAttachment(RootComponent);
	if (Cyl.Succeeded()) { Disc->SetStaticMesh(Cyl.Object); }
	Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disc->SetCastShadow(false);
}

void ADroneTerminal::BeginPlay()
{
	Super::BeginPlay();
	if (!bModel) { LunarVisual::Tint(Body, LunarVisual::Depot); }
	Disc->SetRelativeLocation(FVector(0, 0, 27)); // just above a full 25 cm dust layer
	Disc->SetRelativeScale3D(FVector(Radius / 50.0, Radius / 50.0, 0.02)); // engine cylinder: 100 cm wide
	if (UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent")))
	{
		UMaterialInstanceDynamic* MI = UMaterialInstanceDynamic::Create(Glass, this);
		MI->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 0.45f, 1.f, 0.15f));
		Disc->SetMaterial(0, MI);
	}
}

// lunar.terminaltest: after 3 s builds a terminal near the depot with every unit assigned, after 40 s logs what it sold and where the units are, then quits.
#include "Lunar/AutomationUnit.h"
#include "Lunar/DustDepot.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
static FAutoConsoleCommandWithWorld GTerminalTest(TEXT("lunar.terminaltest"), TEXT("Headless check of the drone terminal"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1, H2;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			const ADustDepot* D = TActorIterator<ADustDepot>(W) ? *TActorIterator<ADustDepot>(W) : nullptr;
			int32 N = 0;
			for (AAutomationUnit* U : TActorRange<AAutomationUnit>(W)) { ++N; }
			if (ADroneTerminal* T = W->SpawnActor<ADroneTerminal>((D ? D->GetActorLocation() : FVector::ZeroVector) + FVector(-400, 0, -50), FRotator::ZeroRotator)) { T->AssignedDrones = N; }
			UE_LOG(LogTemp, Display, TEXT("Lunar: terminal built, %d units assigned"), N);
		}), 3.f, false);
		W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W]()
		{
			for (ADroneTerminal* T : TActorRange<ADroneTerminal>(W)) { UE_LOG(LogTemp, Display, TEXT("Lunar: terminal at %s sold %.2f"), *T->GetActorLocation().ToString(), T->Sold); }
			for (AAutomationUnit* U : TActorRange<AAutomationUnit>(W)) { UE_LOG(LogTemp, Display, TEXT("Lunar: unit at %s"), *U->GetActorLocation().ToString()); }
			if (!GIsEditor) { FPlatformMisc::RequestExit(false); }
		}), 40.f, false);
	}));
