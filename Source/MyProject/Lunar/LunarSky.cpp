#include "Lunar/LunarSky.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/PostProcessVolume.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ALunarSky::ALunarSky()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera moved
	Dome = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Dome"));
	RootComponent = Dome;
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetCastShadow(false);
	Dome->bAffectDistanceFieldLighting = false;
}

void ALunarSky::BeginPlay()
{
	Super::BeginPlay();
	// UV sphere seen from inside. Equirectangular UVs that match the generator of T_SpaceSky: u = (atan2(Y, X) + pi) / 2pi, v = (pi/2 - elevation) / pi.
	constexpr int32 Seg = 96, Rings = 48;
	constexpr double R = 500000.0; // 5 km: beyond everything, the dome follows the camera anyway
	TArray<FVector> Vtx, Nrm;
	TArray<FVector2D> UV;
	TArray<int32> Tri;
	for (int32 J = 0; J <= Rings; ++J)
	{
		const double El = UE_DOUBLE_HALF_PI - UE_DOUBLE_PI * J / Rings;
		for (int32 I = 0; I <= Seg; ++I)
		{
			const double Az = -UE_DOUBLE_PI + UE_DOUBLE_TWO_PI * I / Seg;
			const FVector D(FMath::Cos(El) * FMath::Cos(Az), FMath::Cos(El) * FMath::Sin(Az), FMath::Sin(El));
			Vtx.Add(D * R);
			Nrm.Add(-D);
			UV.Add(FVector2D(double(I) / Seg, double(J) / Rings));
		}
	}
	for (int32 J = 0; J < Rings; ++J)
	{
		for (int32 I = 0; I < Seg; ++I)
		{
			const int32 A = J * (Seg + 1) + I, B = A + 1, C2 = A + Seg + 1, D2 = C2 + 1;
			Tri.Append({ A, B, C2, B, D2, C2 }); // ponytail: the material is two-sided, so the winding does not matter
		}
	}
	Dome->CreateMeshSection(0, Vtx, Tri, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	const ADirectionalLight* Sun0 = TActorIterator<ADirectionalLight>(GetWorld()) ? *TActorIterator<ADirectionalLight>(GetWorld()) : nullptr;
	const float SunLux = Sun0 ? Sun0->GetLightComponent()->Intensity : 10.f;
	// Fixed exposure from the sun: a black sky would push auto exposure up and burn the ground and the stars out.
	// Grey ground (albedo ~0.3) under the sun ends up mid-bright: EV100 = log2(E * 0.3 / pi / 0.48).
	const float EV = FMath::Log2(FMath::Max(SunLux, 0.1f) * 0.3f / UE_PI / 0.48f) + ExposureOffset;
	if (APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		PP->bUnbound = true;
		PP->Priority = 1000.f; // above any volume of the level
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Manual;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S.AutoExposureApplyPhysicalCameraExposure = false;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.15f; // the bright ground must not glow over the whole black sky
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -(EV + FMath::Log2(1.2f)); // manual: exposure = 2^bias = 1 / (1.2 * 2^EV100)
	}
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/M_Skydome.M_Skydome")))
	{
		UMaterialInstanceDynamic* MI = UMaterialInstanceDynamic::Create(M, this);
		MI->SetScalarParameterValue(TEXT("Brightness"), SkyBrightness * 1.2f * FMath::Pow(2.f, EV)); // shown at ~SkyBrightness whatever the exposure
		Dome->SetMaterial(0, MI);
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: sky sun %.2f lux, EV100 %.2f"), SunLux, EV);

	if (FParse::Param(FCommandLine::Get(), TEXT("listactors"))) { for (TActorIterator<AActor> It(GetWorld()); It; ++It) { UE_LOG(LogTemp, Display, TEXT("Lunar: actor %s (%s)"), *It->GetName(), *It->GetClass()->GetName()); } }
	// Space: no blue air, no fog, no clouds.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->FindComponentByClass<USkyAtmosphereComponent>() || It->FindComponentByClass<UExponentialHeightFogComponent>() || It->FindComponentByClass<UVolumetricCloudComponent>())
		{
			UE_LOG(LogTemp, Display, TEXT("Lunar: sky removes %s"), *It->GetName());
			It->Destroy();
		}
		if (USkyLightComponent* Sky = It->FindComponentByClass<USkyLightComponent>()) { Sky->bLowerHemisphereIsBlack = false; Sky->RecaptureSky(); }
	}
	// Earthshine: a weak bluish light from the Earth (east, low) so shadows are not pitch black. The level's sun stays the first directional light.
	const ADirectionalLight* Sun = TActorIterator<ADirectionalLight>(GetWorld()) ? *TActorIterator<ADirectionalLight>(GetWorld()) : nullptr;
	if (ADirectionalLight* Fill = GetWorld()->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-35.f, 180.f, 0.f))) // light travels west = comes from the Earth in the east
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Fill->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity((Sun ? Sun->GetLightComponent()->Intensity : 10.f) * FillShare);
		L->SetLightColor(FLinearColor(0.55f, 0.7f, 1.f));
		L->SetCastShadows(false);
		L->SetAtmosphereSunLight(false);
		L->ForwardShadingPriority = -1; // the sun stays the main light for translucency and fog
	}
}

void ALunarSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0)) { SetActorLocation(Cam->GetCameraLocation()); }
	// World Partition may stream the level's atmosphere back in: keep it off.
	if ((CheckTimer -= DeltaSeconds) <= 0.f)
	{
		CheckTimer = 1.f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			for (UActorComponent* C : It->GetComponents())
			{
				if (C->IsA<USkyAtmosphereComponent>() || C->IsA<UExponentialHeightFogComponent>() || C->IsA<UVolumetricCloudComponent>())
				{
					if (C->IsRegistered()) { UE_LOG(LogTemp, Display, TEXT("Lunar: sky switches off %s of %s"), *C->GetName(), *It->GetName()); C->UnregisterComponent(); }
				}
			}
		}
	}
}

// lunar.capture X Y Up Yaw Pitch [File]: after 6 s renders the view from that spot (world X/Y, Up cm above the floor) into a PNG
// (default C:/dev/capture.png) with a scene capture, independent of the game window, then quits. For checking visuals without a screen.
#include "Engine/SceneCapture2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Lunar/LunarTypes.h"
static FAutoConsoleCommandWithWorldAndArgs GCapture(TEXT("lunar.capture"), TEXT("lunar.capture X Y Up Yaw Pitch [File]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (A.Num() < 5) { return; }
		const FVector Pos(FCString::Atod(*A[0]), FCString::Atod(*A[1]), LunarArena::Floor.Z + FCString::Atod(*A[2]));
		const FRotator Rot(FCString::Atof(*A[4]), FCString::Atof(*A[3]), 0.f);
		const FString File = A.Num() > 5 ? A[5] : FString(TEXT("C:/dev/capture.png"));
		static FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, Pos, Rot, File]()
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(W, 0)) { P->SetActorLocation(Pos - FVector(0, 0, 60)); }
			ASceneCapture2D* Cap = W->SpawnActor<ASceneCapture2D>(Pos, Rot);
			UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(Cap);
			RT->InitCustomFormat(1280, 720, PF_B8G8R8A8, false);
			RT->UpdateResourceImmediate(true);
			USceneCaptureComponent2D* C = Cap->GetCaptureComponent2D();
			C->TextureTarget = RT;
			C->CaptureSource = SCS_FinalColorLDR;
			C->FOVAngle = 90.f;
			for (TActorIterator<APostProcessVolume> It(W); It; ++It) { if (It->bUnbound && It->Priority >= 10.f) { C->PostProcessSettings = It->Settings; C->PostProcessBlendWeight = 1.f; } } // same fixed exposure as the game view
			C->bCaptureEveryFrame = true;
			C->bAlwaysPersistRenderingState = true; // keeps eye adaptation history, so the exposure settles like in the game
			static FTimerHandle H2;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([W, RT, File]()
			{
			if (FArchive* Ar = IFileManager::Get().CreateFileWriter(*File))
			{
				FImageUtils::ExportRenderTarget2DAsPNG(RT, *Ar);
				delete Ar;
				UE_LOG(LogTemp, Display, TEXT("Lunar: capture saved %s"), *File);
			}
			if (!GIsEditor) { FPlatformMisc::RequestExit(false); }
			}), 3.f, false);
		}), 6.f, false);
	}));
