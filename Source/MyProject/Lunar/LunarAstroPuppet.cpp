#include "Lunar/LunarAstroPuppet.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"
#include "Lunar/LunarPlanet.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr float AstroK = 2.05f / 1.95f * 100.f;   // návrh modelu v metrech (1,95 m) -> cm
	// klouby v souřadnicích UE (Y = -Y Blenderu; L = Blender +Y = UE -Y), viz PIVOT v make_astronaut_blender.py
	const FVector AstroHip[2] = { FVector(0.f, -0.105f, 0.92f) * AstroK, FVector(0.f, 0.105f, 0.92f) * AstroK };
	const FVector AstroKnee[2] = { FVector(0.03f, -0.005f, -0.42f) * AstroK, FVector(0.03f, 0.005f, -0.42f) * AstroK };
	const FVector AstroShoulder[2] = { FVector(0.f, -0.285f, 1.47f) * AstroK, FVector(0.f, 0.285f, 1.47f) * AstroK };
	const FVector AstroHand = FVector(0.155f, -0.025f, -0.57f) * AstroK;   // dlaň vůči rameni (pravá: Y zrcadlit)
	UStaticMesh* AstroMesh(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), N, N)); }
}

ALunarAstroPuppet::ALunarAstroPuppet()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pelvis = CreateDefaultSubobject<USceneComponent>(TEXT("Pelvis")); Pelvis->SetupAttachment(RootComponent);
	auto Part = [&](const TCHAR* Name, USceneComponent* Parent, const FVector& At)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent); C->SetRelativeLocation(At); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Torso = Part(TEXT("Torso"), Pelvis, FVector::ZeroVector);
	static const TCHAR* const TN[2] = { TEXT("ThighL"), TEXT("ThighR") }, *SN[2] = { TEXT("ShinL"), TEXT("ShinR") }, *AN[2] = { TEXT("ArmL"), TEXT("ArmR") };
	for (int32 I = 0; I < 2; ++I)
	{
		Thigh[I] = Part(TN[I], Pelvis, AstroHip[I]);
		Shin[I] = Part(SN[I], Thigh[I], AstroKnee[I]);
		Arm[I] = Part(AN[I], Pelvis, AstroShoulder[I]);
	}
	Prop = Part(TEXT("Prop"), Arm[1], FVector(AstroHand.X, -AstroHand.Y, AstroHand.Z));
	SetActorScale3D(FVector(0.85f));   // jako tělo hráče
}

void ALunarAstroPuppet::SetProp(const TCHAR* MeshPath, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
{
	UStaticMesh* M = MeshPath && *MeshPath ? LoadObject<UStaticMesh>(nullptr, MeshPath) : nullptr;
	Prop->SetStaticMesh(M);
	Prop->SetRelativeLocationAndRotation(FVector(AstroHand.X, -AstroHand.Y, AstroHand.Z) + Loc, Rot); Prop->SetRelativeScale3D(Scale);
}

void ALunarAstroPuppet::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Torso->GetStaticMesh()) // modely až za běhu (konstruktor je v CDO, assety nemusí existovat)
	{
		Torso->SetStaticMesh(AstroMesh(TEXT("SM_Astro_Torso")));
		static const TCHAR* const TN[2] = { TEXT("SM_Astro_ThighL"), TEXT("SM_Astro_ThighR") }, *SN[2] = { TEXT("SM_Astro_ShinL"), TEXT("SM_Astro_ShinR") }, *AN[2] = { TEXT("SM_Astro_ArmL"), TEXT("SM_Astro_ArmR") };
		for (int32 I = 0; I < 2; ++I) { Thigh[I]->SetStaticMesh(AstroMesh(TN[I])); Shin[I]->SetStaticMesh(AstroMesh(SN[I])); Arm[I]->SetStaticMesh(AstroMesh(AN[I])); }
	}
	const float Stride = FMath::Lerp(150.f, 260.f, Run);                     // délka dvojkroku (cm)
	const float Old = Phase;
	Phase = FMath::Fmod(Phase + Speed * Dt / Stride * 2.f * PI, 2.f * PI);
	for (int32 I = 0; I < 2; ++I) // došlap: noha je nejvíc vpředu (fáze PI/2 posunutá o PI pro druhou nohu)
	{
		const float At = FMath::Fmod(PI * 0.5f + I * PI, 2.f * PI);
		const bool bCross = Old <= Phase ? (Old < At && Phase >= At) : (Old < At || Phase >= At);
		if (bCross && Speed > 1.f) { ++Steps[I]; }
	}
	const float Move = FMath::Clamp(Speed / 120.f, 0.f, 1.f);              // stojí = bez kmitání
	const float LegA = FMath::Lerp(24.f, 46.f, Run) * Move, KneeA = FMath::Lerp(35.f, 85.f, Run) * Move, ArmA = FMath::Lerp(20.f, 50.f, Run) * Move;
	for (int32 I = 0; I < 2; ++I)
	{
		const float P = Phase + I * PI;
		const float ThW = LegA * FMath::Sin(P) + Crouch * 55.f, ShW = -(4.f + KneeA * FMath::Max(0.f, FMath::Cos(P))) - Crouch * 95.f;   // koleno se ohne, když noha jde dopředu
		Thigh[I]->SetRelativeRotation(FRotator(FMath::Lerp(ThW, I ? 4.f : 84.f, Kneel), 0.f, 0.f));      // klek: levá noha vpředu (bérec svisle), pravé koleno na zemi
		Shin[I]->SetRelativeRotation(FRotator(FMath::Lerp(ShW, I ? -94.f : -84.f, Kneel), 0.f, 0.f));
		const float Fwd = Hold * 55.f;                                                                                   // držení nástroje: paže dopředu
		const float ArmW = Fwd - ArmA * (1.f - Hold * 0.7f) * FMath::Sin(P), ArmK = I ? 62.f + 14.f * FMath::Sin(ScrubT * 15.f) * Scrub : 34.f;
		Arm[I]->SetRelativeRotation(FRotator(FMath::Lerp(ArmW, ArmK, Kneel), 0.f, (I ? -1.f : 1.f) * (6.f + 6.f * Run)));
	}
	const float Bob = FMath::Abs(FMath::Cos(Phase)) * FMath::Lerp(2.5f, 7.f, Run) * Move;
	ScrubT += Dt;
	Pelvis->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Bob - FMath::Lerp(1.f, 6.f, Run) * Move - Crouch * 30.f - Kneel * 44.f), FRotator(-FMath::Lerp(2.f, 12.f, Run) * Move - Crouch * 18.f - Kneel * 24.f, 0.f, 2.f * FMath::Sin(Phase) * Move));
}

FVector ALunarAstroPuppet::FootPos(int32 I) const
{
	return Shin[I]->GetComponentTransform().TransformPosition(FVector(0.05f, 0.f, -0.48f) * AstroK);
}

// lunar.astrowalk: astronaut na plošině jde a pak běží s koštětem, kamera z boku (snímky astrowalk_*.png)
static FAutoConsoleCommandWithWorld GAstroWalk(TEXT("lunar.astrowalk"), TEXT("Walking astronaut puppet test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static float T = 0.f; static TWeakObjectPtr<ALunarAstroPuppet> A; static TWeakObjectPtr<ACameraActor> Cam; static int32 Shot = 0;
		T = 0.f; Shot = 0;
		ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
		if (!Pl) { return; }
		const FVector P0 = Pl->PoleTop() + FVector(0, 2200, 0);
		A = W->SpawnActor<ALunarAstroPuppet>(P0, FRotator::ZeroRotator);
		Cam = W->SpawnActor<ACameraActor>(P0, FRotator::ZeroRotator);
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W, Pl]()
		{
			const float Dt = 1.f / 30.f; T += Dt;
			ALunarAstroPuppet* Ap = A.Get(); ACameraActor* C = Cam.Get();
			if (!Ap || !C) { return; }
			const bool bRun = T > 4.f;
			if (T > 4.f && T < 4.1f) { Ap->SetProp(TEXT("/Game/Art/Meshes/SM_Tool_Broom.SM_Tool_Broom"), FVector(0, 0, 0), FRotator(-60.f, 0, 0)); Ap->Hold = 0.6f; }
			const float Sp = bRun ? 420.f : 140.f;
			Ap->SetGait(Sp, bRun ? 1.f : 0.f);
			const FVector Pos = Ap->GetActorLocation() + FVector(Sp * Dt, 0, 0);
			Ap->SetActorLocation(Pl->SurfacePoint((Pos - Pl->Center()).GetSafeNormal()));
			const FVector Eye = Ap->GetActorLocation() + FVector(60, -420, 120);
			C->SetActorLocationAndRotation(Eye, (Ap->GetActorLocation() + FVector(0, 0, 90) - Eye).Rotation());
			W->GetFirstPlayerController()->SetViewTargetWithBlend(C, 0.f);
			static const float At[4] = { 2.0f, 2.25f, 6.0f, 6.15f };
			if (Shot < 4 && T >= At[Shot]) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/astrowalk_%d.png"), Shot), false, false); ++Shot; }
			if (T > 7.f) { GEngine->Exec(W, TEXT("quit")); }
		}), 1.f / 30.f, true, 1.f);
	}));
