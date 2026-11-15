#include "Lunar/LunarTrailer.h"
#include "Lunar/LunarAstroPuppet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarLeviathan.h"
#include "Lunar/LunarSettings.h"
#include "Lunar/LunarFx.h"
#include "Lunar/LunarVisual.h"
#include "Engine/StaticMeshActor.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/DayNightDirector.h"
#include "MyProjectCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

namespace
{
	// záběry: začátek (s) a titulek (prázdný = bez titulku)
	const float TrShotAt[9] = { 0.f, 5.f, 10.f, 14.f, 21.f, 26.f, 32.f, 37.f, 44.f };
	const TCHAR* const TrTitle[8] = {
		TEXT("LUNAR DUST CO. hledá zametače."), TEXT("1 984 zón prachu. Jeden zametač."), TEXT("Každé kilo se počítá."), TEXT("Flexibilní pracovní doba."),
		TEXT("Noční směna je dobrovolná."), TEXT("Bezpečnost práce je naší prioritou."), TEXT(""), TEXT("") };
	const float TrTitleIn[8] = { 1.8f, 1.0f, 0.8f, 1.0f, 0.8f, 3.3f, 0.f, 0.f };
	ALunarPlanet* TrPlanet(const UWorld* W) { return TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr; }
	ALunarStation* TrHouse(const UWorld* W) { for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 3) { return S; } } return nullptr; }
	float TrEase(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

ALunarTrailer::ALunarTrailer() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostPhysics; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

ALunarTrailer* ALunarTrailer::Get(const UWorld* W) { return W && TActorIterator<ALunarTrailer>(W) ? *TActorIterator<ALunarTrailer>(W) : nullptr; }

FVector ALunarTrailer::Surf(const FVector& P) const { const ALunarPlanet* Pl = TrPlanet(GetWorld()); return Pl ? Pl->SurfacePoint((P - Pl->Center()).GetSafeNormal()) : P; }

void ALunarTrailer::Place(const FVector& P, const FVector& Face)
{
	ALunarAstroPuppet* A = Astro.Get(); const ALunarPlanet* Pl = TrPlanet(GetWorld());
	if (!A || !Pl) { return; }
	const FVector G = Surf(P), U = (G - Pl->Center()).GetSafeNormal();
	FVector F = Face - U * FVector::DotProduct(Face, U); if (!F.Normalize()) { F = FVector::CrossProduct(U, FVector::RightVector).GetSafeNormal(); }
	A->SetActorLocationAndRotation(G, FRotationMatrix::MakeFromXZ(F, U).Rotator());
}

void ALunarTrailer::Look(const FVector& Eye, const FVector& At, float Fov)
{
	ACameraActor* C = Cam.Get(); const ALunarPlanet* Pl = TrPlanet(GetWorld());
	if (!C || !Pl) { return; }
	const FVector U = (Eye - Pl->Center()).GetSafeNormal();
	C->SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ((At - Eye).GetSafeNormal(), U).Rotator());
	C->GetCameraComponent()->SetFieldOfView(Fov);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetViewTargetWithBlend(C, 0.f); }
}

void ALunarTrailer::HidePlayerFar()
{
	const ALunarPlanet* Pl = TrPlanet(GetWorld());
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	if (Me && Pl) { Me->SetActorHiddenInGame(true); Me->SetActorLocation(Pl->SurfacePoint(FVector(0.3, 0.2, -1.0).GetSafeNormal()) + FVector(0, 0, -200), false, nullptr, ETeleportType::TeleportPhysics); }
}

void ALunarTrailer::PlayerAt(const FVector& P)
{
	APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	if (Me) { Me->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics); }
}

void ALunarTrailer::Begin(bool bInPreview, float From)
{
	bOn = true; bPreview = bInPreview; T = From; Frame = 0; Shot = -1;
	LunarSettings::Get().bRetro = true; LunarSettings::Get().Retro = 3; LunarSettings::Apply(GetWorld());
	Astro = GetWorld()->SpawnActor<ALunarAstroPuppet>(FVector::ZeroVector, FRotator::ZeroRotator);
	Cam = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (Cam.IsValid()) // retro filtr KRONIKA: stejný post-process jako kamera hráče
	{
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		if (APawn* Me = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr)
		{
			if (UCameraComponent* PCam = Me->FindComponentByClass<UCameraComponent>()) { Cam->GetCameraComponent()->PostProcessSettings = PCam->PostProcessSettings; Cam->GetCameraComponent()->PostProcessBlendWeight = 1.f; }
		}
	}
	Rock = NewObject<UStaticMeshComponent>(this); Rock->SetupAttachment(RootComponent); Rock->SetUsingAbsoluteLocation(true); Rock->SetUsingAbsoluteRotation(true); Rock->SetUsingAbsoluteScale(true);
	Rock->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Rock_01.SM_Rock_01"))); Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision); Rock->RegisterComponent(); Rock->SetVisibility(false);
	Bell = NewObject<UStaticMeshComponent>(this); Bell->SetupAttachment(RootComponent); Bell->SetUsingAbsoluteLocation(true); Bell->SetUsingAbsoluteRotation(true); Bell->SetUsingAbsoluteScale(true);
	Bell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Bell_Stand.SM_Bell_Stand"))); Bell->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bell->RegisterComponent(); Bell->SetVisibility(false);
	HidePlayerFar();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true); }
	UE_LOG(LogTemp, Display, TEXT("Lunar: trailer begin preview=%d from=%.1f"), bPreview ? 1 : 0, From);
}

void ALunarTrailer::StartShot(int32 S)
{
	Shot = S;
	UWorld* W = GetWorld();
	ALunarPlanet* Pl = TrPlanet(W); ALunarStation* House = TrHouse(W); ALunarAstroPuppet* A = Astro.Get();
	if (!Pl || !A) { return; }
	for (TWeakObjectPtr<AEnemyUnit>& E : Spiders) { if (E.IsValid()) { E->Destroy(); } }
	Spiders.Reset();
	Rock->SetVisibility(false); Bell->SetVisibility(false);
	if (Lamp) { Lamp->DestroyComponent(); Lamp = nullptr; }
	A->SetActorHiddenInGame(S == 6); A->SetProp(nullptr); A->Hold = 0.f; A->Crouch = 0.f; A->SetGait(0.f, 0.f);
	auto Basis = [&](const FVector& P, const FVector& Dir) { A0 = Surf(P); Up = (A0 - Pl->Center()).GetSafeNormal(); Fw = (Dir - Up * FVector::DotProduct(Dir, Up)).GetSafeNormal(); Rt = FVector::CrossProduct(Up, Fw); };
	auto SpawnSpider = [&](const FVector& P, float Spd) -> AEnemyUnit*
	{
		ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
		AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Surf(P), FRotator::ZeroRotator);
		if (E) { E->Init(DN, Pl->PoleTop(), 500.f, Spd, 0.0); E->InitSpider(Pl, ESpiderKind::Spider); E->bMarch = true; E->MarchTo = Surf(P + Fw * 6000.f); Spiders.Add(E); }
		return E;
	};
	switch (S)
	{
	case 0: // komora: vnější dveře se otevřou, astronaut vyjde ke kameře
		GEngine->Exec(W, TEXT("lunar.day"));
		if (House)
		{
			House->bDoorShut = true; House->AirP = 0.f; House->bOuterShut = true; House->AirCycle = 0;
			const FTransform Tf = House->GetActorTransform();
			Basis(Tf.TransformPosition(FVector(0, LunarBase::HallY + 160, 0)), Tf.TransformVector(FVector(0, 1, 0)));
			Place(A0, Fw);
		}
		break;
	case 1: // oddálení na celý Měsíc, leviatan
	{
		const FVector P = A->GetActorLocation();
		Basis(P, A->GetActorForwardVector());
		A->SetGait(100.f, 0.f);
		const FVector Eye = P + PullDir() * 56000.f, V = (Pl->Center() - Eye).GetSafeNormal(), Sd = FVector::CrossProduct(V, Up).GetSafeNormal(), U2 = FVector::CrossProduct(Sd, V);
		const FVector Far = Pl->Center() + V * 420000.f;   // za Měsícem, napříč záběrem
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerPath(Far - Sd * 320000.f + U2 * 40000.f, Far + U2 * 110000.f, Far + Sd * 320000.f + U2 * 70000.f, U2); }
		break;
	}
	case 2: // nášlap do prachu (mimo plošinu)
		Basis(Pl->PoleTop() + FVector(-5200, 1800, 0), FVector(1, 0.3f, 0));
		Place(A0, Fw); A->SetGait(95.f, 0.f); SeenSteps[0] = A->Steps[0]; SeenSteps[1] = A->Steps[1];
		break;
	case 3: // běh po obzoru (Scooby Doo): kamera nízko, astronaut ~9 m daleko běží zleva doprava
		Basis(Pl->PoleTop() + FVector(4200, -5200, 0), FVector(0, 1, 0));
		A->SetProp(TEXT("/Game/Art/Meshes/SM_Tool_Broom.SM_Tool_Broom"), FVector::ZeroVector, FRotator(-70.f, 0.f, 0.f)); A->Hold = 0.6f;
		break;
	case 4: // noc za balvanem s čelovkou, za balvanem hnízdo
	{
		GEngine->Exec(W, TEXT("lunar.night"));
		ALunarNest* Best = nullptr; double BD = 1e12;
		for (ALunarNest* N : TActorRange<ALunarNest>(W)) { const double D = FVector::Dist(N->Center(), Pl->PoleTop()); if (!N->bCleared && N->Tier >= 2 && D < BD) { BD = D; Best = N; } }
		const FVector NC = Best ? Best->Center() : Pl->PoleTop() + FVector(6000, 0, 0);
		const FVector NU = (NC - Pl->Center()).GetSafeNormal();
		const FVector Away = FVector::CrossProduct(NU, FVector::RightVector).GetSafeNormal();
		Basis(NC + Away * 2600.f, -Away);   // Fw míří k hnízdu
		Place(A0, Fw); A->Crouch = 0.7f;
		Rock->SetVisibility(true); Rock->SetWorldLocationAndRotation(Surf(A0 + Fw * 260.f) - Up * 40.f, FRotationMatrix::MakeFromXZ(Fw, Up).Rotator()); Rock->SetWorldScale3D(FVector(3.2f, 4.2f, 1.9f));
		Lamp = NewObject<USpotLightComponent>(this); Lamp->SetupAttachment(A->GetTorso()); Lamp->SetRelativeLocationAndRotation(FVector(14.f, 18.f, 196.f), FRotator(-8.f, 0.f, 0.f));
		Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(140.f); Lamp->SetAttenuationRadius(2600.f); Lamp->SetOuterConeAngle(24.f); Lamp->SetInnerConeAngle(10.f);
		Lamp->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f)); Lamp->SetCastShadows(true); Lamp->RegisterComponent();
		break;
	}
	case 5: // honička: astronaut s páčidlem za pavoukem, střih ve 3 s: pět pavouků za astronautem
		Basis(Pl->PoleTop() + FVector(-3000, -6200, 0), FVector(1, 0, 0));
		Place(A0, Fw); A->SetProp(TEXT("/Game/Art/Meshes/SM_Wpn_Crowbar.SM_Wpn_Crowbar"), FVector::ZeroVector, FRotator(80.f, 0.f, 0.f)); A->Hold = 0.4f;
		SpawnSpider(A0 + Fw * 450.f, 330.f);
		break;
	case 6: // skříňka: štěrbinami prochází Bellwether (hala v noci)
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();
			Basis(Tf.TransformPosition(FVector(-650, 0, 0)), Tf.TransformVector(FVector(1, 0, 0)));
			Bell->SetVisibility(true); Bell->SetWorldScale3D(FVector(1.f));
		}
		break;
	case 7: // logo: silueta astronauta s koštětem na obzoru, nad ním leviatan
	{
		Basis(Pl->PoleTop() + FVector(-3000, -6200, 0), FVector(1, 0, 0));   // směrem k Zemi (viz honička)
		Place(A0 + Fw * 880.f + Rt * 170.f, -Rt);
		A->SetProp(TEXT("/Game/Art/Meshes/SM_Tool_Broom.SM_Tool_Broom"), FVector::ZeroVector, FRotator(-15.f, 0.f, 0.f)); A->Hold = 0.15f;
		const FVector Far = A0 + Fw * 650000.f;
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerPath(Far - Rt * 420000.f + Up * 150000.f, Far + Up * 260000.f, Far + Rt * 420000.f + Up * 190000.f, Up); }
		break;
	}
	default: break;
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: trailer shot %d at %.1f"), S, T);
}

void ALunarTrailer::TickShot(float Ts)
{
	UWorld* W = GetWorld();
	ALunarAstroPuppet* A = Astro.Get(); ALunarStation* House = TrHouse(W); ALunarPlanet* Pl = TrPlanet(W);
	if (!A || !Pl) { return; }
	const float Len = TrShotAt[Shot + 1] - TrShotAt[Shot], K = Ts / Len;
	switch (Shot)
	{
	case 0:
	{
		if (House && Ts > 0.6f && House->bOuterShut) { House->bOuterShut = false; LunarFx::Burst(W, House->GetActorTransform().TransformPosition(FVector(0, LunarBase::HallY + 330, 120)), FLinearColor(0.8f, 0.8f, 0.8f), 18); }
		const float Walk = FMath::Max(0.f, Ts - 1.6f);
		A->SetGait(Walk > 0.f ? 140.f : 0.f, 0.f);
		Place(A0 + Fw * (140.f * Walk), Fw);
		Look(A0 + Fw * (980.f - 25.f * Ts) + Rt * 150.f + Up * 150.f, A0 + Fw * (120.f + 140.f * Walk * 0.5f) + Up * 120.f, 55.f);
		break;
	}
	case 1:
	{
		const float E = TrEase(K), D = 350.f * FMath::Pow(160.f, E);    // 3,5 m -> 560 m
		Place(A0 + Fw * (100.f * Ts), Fw);
		const FVector Dir = FMath::Lerp((Up * 0.35f + Fw * 0.9f + Rt * 0.3f).GetSafeNormal(), PullDir(), E).GetSafeNormal();   // od základny pryč (dřív kamera prolétla budovou)
		const FVector At = FMath::Lerp(A->GetActorLocation() + Up * 100.f, Pl->Center(), TrEase(K * 1.2f));
		Look(A->GetActorLocation() + Dir * D, At, 60.f);
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerAt(FMath::Lerp(22.f, 50.f, K)); }
		break;
	}
	case 2:
	{
		Place(A0 + Fw * (95.f * Ts), Fw);
		for (int32 I = 0; I < 2; ++I) { if (A->Steps[I] != SeenSteps[I]) { SeenSteps[I] = A->Steps[I]; Dust(A->FootPos(I)); } }
		const FVector Foot = A->GetActorLocation() + Fw * 20.f;
		Look(Foot + Rt * 115.f + Fw * 70.f + Up * 14.f, Foot + Up * 12.f, 42.f);
		break;
	}
	case 3:
	{
		const bool bB = Ts > 3.5f;   // druhý průběh: s vysavačem a rychleji
		const float Tp = bB ? Ts - 3.5f : Ts, Sp = bB ? 620.f : 430.f;
		if (bB && A->Hold < 0.9f) { A->SetProp(TEXT("/Game/Art/Meshes/SM_Vacuum.SM_Vacuum"), FVector(10.f, 0.f, -10.f), FRotator(0.f, 0.f, 0.f), FVector(1.f)); A->Hold = 0.95f; }
		A->SetGait(Sp, 1.f);
		const FVector P = A0 + Fw * 900.f + Rt * (-850.f + Sp * Tp);
		Place(P, Rt);
		Look(A0 + Up * 22.f + Rt * (P - A0 | Rt) * 0.35f, P + Up * 95.f, 44.f);   // kamera běžce sleduje (pan)
		break;
	}
	case 4:
	{
		A->SetGait(0.f, 0.f);
		const FVector Eye = A0 - Fw * (330.f - 60.f * K) + Rt * 70.f + Up * 175.f;
		Look(Eye, A0 + Fw * 2600.f + Up * 80.f, 48.f);
		break;
	}
	case 5:
	{
		if (Ts < 3.f) // astronaut honí pavouka
		{
			A->SetGait(400.f, 1.f);
			Place(A0 + Fw * (400.f * Ts), Fw);
			Look(A->GetActorLocation() + Fw * 260.f + Rt * 820.f + Up * 150.f, A->GetActorLocation() + Fw * 260.f + Up * 90.f, 55.f);   // z boku: pavouk vpředu, astronaut za ním
		}
		else
		{
			if (Spiders.Num() < 5) // střih: pět pavouků za astronautem, běží zpátky ke kameře
			{
				for (TWeakObjectPtr<AEnemyUnit>& E : Spiders) { if (E.IsValid()) { E->Destroy(); } }
				Spiders.Reset();
				A0 = A->GetActorLocation(); Fw = -Fw; Rt = -Rt;
				for (int32 I = 0; I < 5; ++I)
				{
					ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
					if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Surf(A0 - Fw * (380.f + 110.f * I) + Rt * ((I % 2 ? 1.f : -1.f) * (90.f + 60.f * I))), FRotator::ZeroRotator))
					{
						E->Init(DN, Pl->PoleTop(), 500.f, 455.f, 0.0); E->InitSpider(Pl, ESpiderKind::Spider); E->bMarch = true; E->MarchTo = Surf(A0 + Fw * 8000.f); Spiders.Add(E);
					}
				}
			}
			const float Tb = Ts - 3.f;
			A->SetGait(470.f, 1.f);
			Place(A0 + Fw * (470.f * Tb), Fw);
			Look(A->GetActorLocation() + Fw * 620.f + Rt * 160.f + Up * 130.f, A->GetActorLocation() - Fw * 300.f + Up * 70.f, 62.f);
		}
		break;
	}
	case 6:
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();
			const FVector P = Tf.TransformPosition(FVector(-470.f, -480.f + 230.f * Ts, 0.f));
			Bell->SetWorldLocationAndRotation(P + FVector(0, 0, 4.f * FMath::Sin(Ts * 5.f)), (Tf.TransformVector(FVector(0, 1, 0))).Rotation());
			Look(Tf.TransformPosition(FVector(-770.f, 0.f, 160.f)), Tf.TransformPosition(FVector(-450.f, 0.f, 190.f)), 72.f);
		}
		break;
	case 7:
	{
		A->SetGait(0.f, 0.f);
		Look(A0 + Up * 18.f + Rt * (40.f * K), A0 + Fw * 900.f + Up * 260.f, 48.f);
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerAt(FMath::Lerp(30.f, 48.f, K)); }
		break;
	}
	default: break;
	}
}

void ALunarTrailer::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bOn) { return; }
	int32 S = 0; while (S < 7 && T >= TrShotAt[S + 1]) { ++S; }
	if (S != Shot) { StartShot(S); }
	TickShot(T - TrShotAt[S]);
	const bool bSave = !bPreview || Frame % 10 == 0;
	if (bSave) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Trailer/f_%05d.png"), FMath::RoundToInt(T * 30.f)), false, false); }
	++Frame; T += 1.f / 30.f;
	if (T >= End) { bOn = false; UE_LOG(LogTemp, Display, TEXT("Lunar: trailer done frames=%d"), Frame); GEngine->Exec(GetWorld(), TEXT("quit")); }
}

void ALunarTrailer::Dust(const FVector& At)
{
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Sph) { return; }
	for (int32 I = 0; I < 26; ++I)
	{
		AStaticMeshActor* D = GetWorld()->SpawnActor<AStaticMeshActor>(At + FMath::VRand() * 4.f, FRotator::ZeroRotator);
		if (!D) { continue; }
		UStaticMeshComponent* C = D->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Sph); D->SetActorScale3D(FVector(FMath::FRandRange(0.025f, 0.06f)));
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		C->SetSimulatePhysics(true); C->SetEnableGravity(false); C->SetLinearDamping(2.2f); C->SetCastShadow(false);
		LunarVisual::Tint(C, FLinearColor(0.5f, 0.48f, 0.45f) * FMath::FRandRange(0.7f, 1.1f));
		const FVector V = (Rt * FMath::FRandRange(-1.f, 1.f) + Fw * FMath::FRandRange(-1.f, 1.f) + Up * FMath::FRandRange(0.4f, 1.3f)).GetSafeNormal();
		C->SetPhysicsLinearVelocity(V * FMath::FRandRange(40.f, 160.f));
		D->SetLifeSpan(2.2f);
	}
}

bool ALunarTrailer::Draw(ALunarHUD* H)
{
	if (!H || !H->GetCv()) { return false; }
	if (!bOn) { if (Frame > 0) { H->DrawRect(FLinearColor::Black, 0.f, 0.f, H->GetCv()->SizeX, H->GetCv()->SizeY); return true; } return false; }   // po konci: černo, žádný HUD
	UCanvas* C = H->GetCv();
	const float S = C->SizeY / 720.f, SW = C->SizeX / S, Ts = T - TrShotAt[FMath::Max(Shot, 0)];
	const FLinearColor Bone(0.88f, 0.82f, 0.68f);
	auto R = [&](const FLinearColor& Cl, float X, float Y, float Wd, float Hh) { H->DrawRect(Cl, X * S, Y * S, Wd * S, Hh * S); };
	if (Shot == 6) // pohled štěrbinami dvířek skříňky: černo, čtyři vodorovné průzory
	{
		const float Slits[4] = { 230.f, 292.f, 354.f, 416.f };
		float Y = 0.f;
		for (const float Sy : Slits) { R(FLinearColor::Black, 0.f, Y, SW, Sy - Y); Y = Sy + 38.f; }
		R(FLinearColor::Black, 0.f, Y, SW, 720.f - Y);
	}
	const FString Ti = Shot >= 0 && Shot < 8 ? FString(TrTitle[Shot]) : FString();
	if (!Ti.IsEmpty()) // titulek QD: kostěné písmo mezi linkami s kosočtverci, pomalu se rozsvítí a zhasne
	{
		const float Len = TrShotAt[Shot + 1] - TrShotAt[Shot];
		const float A = FMath::Clamp((Ts - TrTitleIn[Shot]) / 0.5f, 0.f, 1.f) * FMath::Clamp((Len - 0.25f - Ts) / 0.4f, 0.f, 1.f);
		if (A > 0.f)
		{
			const float Tw = H->HoloTextW(Ti, 0.85f), Y = 610.f, X = (SW - Tw) * 0.5f;
			R(FLinearColor(0.f, 0.f, 0.f, 0.45f * A), 0.f, Y - 16.f, SW, 60.f);
			const FLinearColor B(Bone.R, Bone.G, Bone.B, 0.8f * A);
			R(B, X - 70.f, Y - 6.f, Tw + 140.f, 1.f); R(B, X - 70.f, Y + 36.f, Tw + 140.f, 1.f);
			for (const float Dx : { X - 78.f, X + Tw + 72.f }) { for (int32 K = 0; K < 4; ++K) { R(B, Dx - K, Y + 15.f - 3.f + K, 2.f * K + 1.f, 1.f); R(B, Dx - K, Y + 15.f + 3.f - K, 2.f * K + 1.f, 1.f); } }
			H->HoloText(Ti, X, Y, FLinearColor(Bone.R, Bone.G, Bone.B, A), 0.85f);
		}
	}
	if (Shot == 7) // logo THE LAST SWEEP v kostěném rámu QD
	{
		const float A = FMath::Clamp((Ts - 1.2f) / 1.2f, 0.f, 1.f);
		const FString L = TEXT("THE LAST SWEEP"), Sub = TEXT("Lunar Dust Co. děkuje za vaši spolehlivost");
		const float Tw = H->HoloTextW(L, 3.4f), Pw = Tw + 140.f, X = (SW - Pw) * 0.5f, Y = 120.f, Ph = 178.f;
		R(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), X, Y, Pw, Ph);
		const FLinearColor B(Bone.R, Bone.G, Bone.B, 0.95f * A), Bd(Bone.R, Bone.G, Bone.B, 0.35f * A);
		R(B, X, Y, Pw, 2.f); R(B, X, Y + Ph - 2.f, Pw, 2.f); R(B, X, Y, 2.f, Ph); R(B, X + Pw - 2.f, Y, 2.f, Ph);
		R(Bd, X + 6.f, Y + 6.f, Pw - 12.f, 1.f); R(Bd, X + 6.f, Y + Ph - 7.f, Pw - 12.f, 1.f); R(Bd, X + 6.f, Y + 6.f, 1.f, Ph - 12.f); R(Bd, X + Pw - 7.f, Y + 6.f, 1.f, Ph - 12.f);
		for (int32 Cn = 0; Cn < 4; ++Cn) { const float Cx = Cn % 2 ? X + Pw - 9.f : X - 3.f, Cy = Cn / 2 ? Y + Ph - 9.f : Y - 3.f; R(B, Cx, Cy, 12.f, 12.f); R(FLinearColor(0.f, 0.f, 0.f, A), Cx + 4.f, Cy + 4.f, 4.f, 4.f); }
		const float Mx = X + Pw * 0.5f;
		for (int32 K = 0; K < 6; ++K) { R(B, Mx - K, Y - 6.f + K, 2.f * K + 1.f, 1.f); R(B, Mx - K, Y + 6.f - K, 2.f * K + 1.f, 1.f); }
		H->HoloText(L, X + 70.f, Y + 18.f, FLinearColor(Bone.R, Bone.G, Bone.B, A), 3.4f);
		R(Bd, X + 40.f, Y + Ph - 50.f, Pw - 80.f, 1.f);   // linka nad podtitulem
		const float A2 = FMath::Clamp((Ts - 2.4f) / 1.f, 0.f, 1.f);
		const float Sw = H->HoloTextW(Sub, 0.6f);
		H->HoloText(Sub, (SW - Sw) * 0.5f, Y + Ph - 38.f, FLinearColor(Bone.R * 0.8f, Bone.G * 0.8f, Bone.B * 0.8f, A2), 0.6f);
		if (Ts > 6.4f) { R(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp((Ts - 6.4f) / 0.6f, 0.f, 1.f)), 0.f, 0.f, SW, 720.f); }
	}
	// zatmívačky: začátek a krátce mezi záběry
	const float Fin = Shot == 0 ? 1.f - FMath::Clamp(Ts / 0.8f, 0.f, 1.f) : (Shot == 4 || Shot == 6 || Shot == 7) ? 1.f - FMath::Clamp(Ts / 0.35f, 0.f, 1.f) : 0.f;
	if (Fin > 0.f) { R(FLinearColor(0.f, 0.f, 0.f, Fin), 0.f, 0.f, SW, 720.f); }
	return true;
}

static FAutoConsoleCommandWithWorldAndArgs GTrailer(TEXT("lunar.trailer"), TEXT("lunar.trailer [preview] [from <s>]: render the trailer frames to Saved/Trailer"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		float From = 0.f;
		for (int32 I = 0; I + 1 < Args.Num(); ++I) { if (Args[I] == TEXT("from")) { From = FCString::Atof(*Args[I + 1]); } }
		ALunarTrailer* Tr = ALunarTrailer::Get(W);
		if (!Tr) { Tr = W->SpawnActor<ALunarTrailer>(FVector::ZeroVector, FRotator::ZeroRotator); }
		if (Tr) { Tr->Begin(Args.Contains(TEXT("preview")), From); }
	}));
