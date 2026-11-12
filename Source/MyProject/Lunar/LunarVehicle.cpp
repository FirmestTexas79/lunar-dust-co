#include "Lunar/LunarVehicle.h"
#include "Lunar/LunarTools.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ALunarVehicle::ALunarVehicle()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCastShadow(false);
}

void ALunarVehicle::BeginPlay()
{
	Super::BeginPlay();
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const FLunarVehicleDef& D = Eco ? Eco->VehDef() : LunarVehicles::Defs[0];
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, D.Mesh)) { Body->SetStaticMesh(M); }
	if (D.Drum) // sběrač: kartáčový válec pod krytem vpředu
	{
		Drum = NewObject<UStaticMeshComponent>(this);
		Drum->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, D.Drum));
		Drum->SetupAttachment(Body); Drum->SetRelativeLocation(FVector(275.f, 0.f, 45.f));
		Drum->SetCollisionEnabled(ECollisionEnabled::NoCollision); Drum->SetCastShadow(false);
		Drum->RegisterComponent();
	}
}

#include "MyProjectCharacter.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

// lunar.vehtest [shot]: koupí TS-9 Krtek, vyjede s ním z garáže (snímek zvenku), nasedne (snímek z kabiny se světly), jede vpřed,
// vystoupí, přepne zpět na Z-1 (snímek). Loguje typ, kapacitu a polohu.
static FAutoConsoleCommandWithWorldAndArgs GVehTest(TEXT("lunar.vehtest"), TEXT("Headless test of the second vehicle"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		static FTimerHandle H1, Hs;
		static int32 N = 0;
		static bool bShot = false;
		static TWeakObjectPtr<ACameraActor> Cam;
		bShot = Args.Contains(TEXT("shot")); N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			ULunarEconomySubsystem* Eco = W->GetSubsystem<ULunarEconomySubsystem>();
			if (!Me || !Eco) { UE_LOG(LogTemp, Display, TEXT("Lunar: vehtest missing")); if (!GIsEditor) { FPlatformMisc::RequestExit(false); } return; }
			ALunarVehicle* V = TActorIterator<ALunarVehicle>(W) ? *TActorIterator<ALunarVehicle>(W) : nullptr;
			auto Snap = [&](const TCHAR* Name) { if (bShot) { const FString F = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/veh_%02d_%s.png"), N, Name); W->GetTimerManager().SetTimer(Hs, FTimerDelegate::CreateLambda([F]() { FScreenshotRequest::RequestScreenshot(F, true, false); }), 0.6f, false); } };
			auto Log = [&](const TCHAR* What) { UE_LOG(LogTemp, Display, TEXT("Lunar: vehtest t=%d %s type=%d own2=%d veh=%d driving=%d cap=%.0f mesh=%s credits=%.0f"), N, What, Eco->VehType, Eco->OwnsVehicle(1), V != nullptr, Me->IsDriving(), Eco->VehicleCapacity(), V && V->Body->GetStaticMesh() ? *V->Body->GetStaticMesh()->GetName() : TEXT("-"), Eco->GetCredits()); };
			if (N == 1) { Eco->AddCredits(20000.0); Eco->BuyVehicle(1); Log(TEXT("buy")); }
			if (N == 4 && V)
			{
				const FVector Up = V->GetActorUpVector(), F = V->GetActorForwardVector(), R = V->GetActorRightVector();
				const FVector From = V->GetActorLocation() + F * 900.0 + R * 650.0 + Up * 380.0;
				Cam = W->SpawnActor<ACameraActor>(From, (V->GetActorLocation() - From).Rotation());
				PC->SetViewTargetWithBlend(Cam.Get(), 0.f); Log(TEXT("parked")); Snap(TEXT("parked"));
			}
			if (N == 6 && V) { PC->SetViewTargetWithBlend(Me, 0.f); Me->EnterVehicleFor(V, Eco); Log(TEXT("enter")); }
			if (N >= 8 && N <= 10) { Me->AddMovementInput(Me->GetActorForwardVector(), 1.f); Me->SetActorLocation(Me->GetActorLocation() + Me->GetActorForwardVector() * 400.0, true); Log(TEXT("drive")); if (N == 10) { Snap(TEXT("drive")); } }
			if (N == 11) { Me->ExitVehicleFor(Eco); Log(TEXT("exit")); }
			if (N == 13 && V)
			{
				const FVector Up = V->GetActorUpVector(), F = V->GetActorForwardVector(), R = V->GetActorRightVector();
				const FVector From = V->GetActorLocation() - F * 700.0 + R * 600.0 + Up * 300.0;
				if (!Cam.IsValid()) { Cam = W->SpawnActor<ACameraActor>(From, FRotator::ZeroRotator); }
				Cam->SetActorLocationAndRotation(From, (V->GetActorLocation() - From).Rotation()); PC->SetViewTargetWithBlend(Cam.Get(), 0.f); Log(TEXT("rear")); Snap(TEXT("rear"));
			}
			if (N == 15) { Eco->SwitchVehicle(0); Log(TEXT("switch0")); }
			if (N == 18) { Log(TEXT("back0")); }
			if (N == 20) { if (FApp::IsUnattended()) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } } else { W->GetTimerManager().ClearTimer(H1); } }
		}), 1.f, true, 4.f);
	}));
