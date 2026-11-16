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
#include "Materials/MaterialInstanceDynamic.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarBelts.h"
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
	// pořadí záběrů (id) a časy začátků. Klidný úvod -> pracovní montáž (rychlé střihy) -> noc a útok -> ticho -> logo.
	// id: 8 dílna s kuželem, 9 ruce u ponku (kartáček), 0 komora, 1 oddálení, 2 kotník + kartáček, 10 sběrač s brázdou, 11 roboti,
	//     12 pás s kanystry do základny, 3 běh po obzoru, 4 noc u hnízda, 13 reflektor + věž střílí, 5 honička, 6 skříňka, 7 logo
	const int32 TrN = 14;
	const int32 TrOrder[TrN] = { 8, 9, 0, 1, 2, 10, 11, 12, 3, 4, 13, 5, 6, 7 };
	const float TrAt[TrN + 1] = { 0.f, 2.6f, 4.6f, 7.4f, 12.f, 15.2f, 18.f, 19.9f, 22.1f, 24.6f, 27.8f, 30.6f, 34.f, 37.f, 43.5f };
	const TCHAR* const TrTitle[TrN] = {
		TEXT("LUNAR DUST CO. hledá zametače."), TEXT("1 984 zón prachu. Jeden zametač."), TEXT("Každé kilo se počítá."), TEXT("Flexibilní pracovní doba."),
		TEXT("Noční směna je dobrovolná."), TEXT("Bezpečnost práce je naší prioritou."), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT(""), TEXT("") };
	const float TrTitleIn[TrN] = { 0.5f, 0.8f, 1.5f, 0.4f, 0.5f, 1.85f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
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
	FVector E = Eye;   // kamera nikdy pod povrchem (jinak planeta zmizí - zezadu se nekreslí)
	const double Min = (Surf(E) - Pl->Center()).Size() + 30.0;
	if ((E - Pl->Center()).Size() < Min) { E = Pl->Center() + (E - Pl->Center()).GetSafeNormal() * Min; }
	const FVector U = (E - Pl->Center()).GetSafeNormal();
	C->SetActorLocationAndRotation(E, FRotationMatrix::MakeFromXZ((At - E).GetSafeNormal(), U).Rotator());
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

void ALunarTrailer::Begin(bool bInPreview, float From, bool bInStill)
{
	bOn = true; bPreview = bInPreview; bStill = bInStill; T = From; Frame = 0; Shot = -1;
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
	RefillMoon();
	SetupBelt();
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
	A->SetActorHiddenInGame(S == 6); A->SetProp(nullptr); A->Hold = 0.f; A->Crouch = 0.f; A->Kneel = 0.f; A->Scrub = 0.f; A->SetGait(0.f, 0.f); bKneel = false;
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
	case 8: // úvod: dílna u VYLEPŠENÍ, z větrání ve stropě padá kužel světla, astronaut u ponku
		GEngine->Exec(W, TEXT("lunar.day"));
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();
			Basis(Tf.TransformPosition(FVector(2650, 250, 0)), Tf.TransformVector(FVector(1, 0, 0)));
			Place(A0, Fw); A->Hold = 0.55f;
			const FVector Top = Tf.TransformPosition(FVector(LunarBase::HexX, 0, 690)), Bot = Tf.TransformPosition(FVector(LunarBase::HexX + 60.0, 40.0, 0));
			if (UMaterialInterface* ShaftM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_LightShaft.M_LightShaft"))) // zesílený kužel z kopule (ve hře je slabý)
			{
				const FVector Dv = Top - Bot;
				if (AStaticMeshActor* D = W->SpawnActor<AStaticMeshActor>((Top + Bot) * 0.5f, FRotationMatrix::MakeFromZ(Dv).Rotator()))
				{
					UStaticMeshComponent* C = D->GetStaticMeshComponent();
					C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"))); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
					D->SetActorScale3D(FVector(5.4f, 5.4f, Dv.Size() / 100.f));
					UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(ShaftM, C); C->SetMaterial(0, M);
					M->SetScalarParameterValue(TEXT("Strength"), 0.5f); M->SetScalarParameterValue(TEXT("Top"), Top.Z); M->SetScalarParameterValue(TEXT("Bottom"), Bot.Z - 40.f);
				}
			}
			UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			for (int32 I = 0; I < 70 && Sph; ++I) // prach poletující v kuželu
			{
				const float H = FMath::FRand();
				const FVector P = FMath::Lerp(Bot, Top, H) + FMath::VRand() * FMath::FRand() * 240.f * (1.f - H * 0.6f);
				if (AStaticMeshActor* D = W->SpawnActor<AStaticMeshActor>(P, FRotator::ZeroRotator))
				{
					UStaticMeshComponent* C = D->GetStaticMeshComponent();
					C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Sph); C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCastShadow(false);
					D->SetActorScale3D(FVector(FMath::FRandRange(0.008f, 0.018f)));
					LunarVisual::Tint(C, FLinearColor(1.f, 0.85f, 0.6f), 3.f);
					C->SetSimulatePhysics(true); C->SetEnableGravity(false); C->SetLinearDamping(0.f); C->SetPhysicsLinearVelocity(FMath::VRand() * FMath::FRandRange(2.f, 9.f));
					D->SetLifeSpan(6.f);
				}
			}
		}
		break;
	case 9: // ruce u ponku zblízka: vytáhne zubní kartáček
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();
			Basis(Tf.TransformPosition(FVector(2650, 250, 0)), Tf.TransformVector(FVector(1, 0, 0)));
			Place(A0, Fw); A->Hold = 0.95f;
		}
		break;
	case 10: // sběrač TS-9 vysává pruh: za ním zůstává tmavá brázda
	{
		GEngine->Exec(W, TEXT("lunar.day"));
		Basis(FlatNear(Pl->PoleTop() + FVector(-8000, 2500, 0), FVector(0, 1, 0), 700.0), FVector(0, 1, 0));
		A->SetActorHiddenInGame(true);
		if (!Veh.IsValid())
		{
			Veh = W->SpawnActor<AStaticMeshActor>(A0, FRotator::ZeroRotator);
			if (Veh.IsValid())
			{
				UStaticMeshComponent* B = Veh->GetStaticMeshComponent(); B->SetMobility(EComponentMobility::Movable);
				B->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Harvester.SM_Harvester"))); B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Drum = NewObject<UStaticMeshComponent>(Veh.Get()); Drum->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Harvester_Drum.SM_Harvester_Drum")));
				Drum->SetupAttachment(B); Drum->SetRelativeLocation(FVector(275.f, 0.f, 45.f)); Drum->SetCollisionEnabled(ECollisionEnabled::NoCollision); Drum->RegisterComponent();
			}
		}
		bHasFront = false; VehCarry = 0.0;
		for (float D = -1400.f; D < 800.f; D += 100.f) // brázda už za vozem (jel sem zdálky)
		{
			double Got = 0.0; const FVector Q = Surf(A0 + Fw * D);
			Pl->VacuumStroke(Q, Surf(A0 + Fw * (D + 100.f)), Rt, 300.0, 35.0, 1e6, Got, VehCarry);
		}
		break;
	}
	case 11: // roboti vysávají kolem kontejneru
		A->SetActorHiddenInGame(true);
		break;
	case 12: // pás: kanystry jedou do základny
		A->SetActorHiddenInGame(true);
		break;
	case 13: // noc: reflektor přejede kuželem přes věž, ta se otočí a střílí na něco za kamerou
	{
		GEngine->Exec(W, TEXT("lunar.night"));
		A->SetActorHiddenInGame(true);
		Basis(FlatNear(Pl->PoleTop() + FVector(-600, 5600, 0), FVector(0, 1, 0), 600.0), FVector(0, 1, 0));   // Fw = od věží ke kameře a dál za ni
		ALunarTower* Dep = ALunarTower::Spawn(W, ETowerKind::Depot, Pl, Surf(A0 - Fw * 380.f - Rt * 300.f), 0.f);
		ALunarTower* Ag = ALunarTower::Spawn(W, ETowerKind::Agile, Pl, Surf(A0), 0.f);
		ALunarTower* Li = ALunarTower::Spawn(W, ETowerKind::Light, Pl, Surf(A0 + Rt * 320.f - Fw * 60.f), 0.f);
		if (Dep) { Dep->AcceptDust(200.0); }
		if (Ag) { Ag->Ammo = LunarTowers::AgileMag; }
		ADayNightDirector* DN = TActorIterator<ADayNightDirector>(W) ? *TActorIterator<ADayNightDirector>(W) : nullptr;
		for (int32 K = 0; K < 3; ++K)
		{
			if (AEnemyUnit* E = W->SpawnActor<AEnemyUnit>(Surf(A0 + Fw * (2550.f + 260.f * K) + Rt * (K - 1) * 300.f), FRotator::ZeroRotator))
			{
				E->Init(DN, Pl->PoleTop(), 500.f, 430.f, 0.0); E->InitSpider(Pl, ESpiderKind::Spider); E->bMarch = true; E->MarchTo = Surf(A0 - Fw * 3000.f); Spiders.Add(E);
			}
		}
		break;
	}
	case 14: // pozadí menu: zametač s koštětem na obzoru se dívá na Zemi, u nohou kanystry a teplá lucerna, vysoko leviatan
	{
		GEngine->Exec(W, TEXT("lunar.day"));
		Basis(Pl->PoleTop() + FVector(-3000, -6200, 0), FVector(1, 0, 0));
		Place(A0, Fw - Rt * 0.45f);   // k Zemi (v honičce byla vlevo před kamerou mířící po +Fw)
		A->SetProp(TEXT("/Game/Art/Meshes/SM_Tool_Broom.SM_Tool_Broom"), FVector::ZeroVector, FRotator(-12.f, 0.f, 0.f)); A->Hold = 0.12f;
		UStaticMesh* CanM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Canister.SM_Canister"));
		const FVector Cans[4] = { Rt * 110.f - Fw * 20.f, Rt * 165.f + Fw * 25.f, Rt * 150.f - Fw * 60.f, Rt * 140.f - Fw * 15.f };
		for (int32 K = 0; K < 4 && CanM; ++K)
		{
			const FVector G = Surf(A0 + Cans[K]), U = (G - Pl->Center()).GetSafeNormal();
			if (AStaticMeshActor* D = W->SpawnActor<AStaticMeshActor>(G + U * (K == 3 ? 105.f : 36.f), FRotationMatrix::MakeFromZ(U).Rotator() + FRotator(0.f, K * 40.f, K == 3 ? 4.f : 0.f)))
			{
				D->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); D->GetStaticMeshComponent()->SetStaticMesh(CanM); D->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		Lamp = NewObject<USpotLightComponent>(this); Lamp->SetupAttachment(RootComponent); Lamp->SetUsingAbsoluteLocation(true); Lamp->SetUsingAbsoluteRotation(true);   // teplá lucerna u nohou
		Lamp->SetWorldLocationAndRotation(A0 - Fw * 80.f + Rt * 90.f + Up * 30.f, (A0 + Up * 120.f - (A0 - Fw * 80.f + Rt * 90.f + Up * 30.f)).Rotation());
		Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(260.f); Lamp->SetAttenuationRadius(900.f); Lamp->SetOuterConeAngle(70.f); Lamp->SetInnerConeAngle(30.f);
		Lamp->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f)); Lamp->SetCastShadows(true); Lamp->RegisterComponent();
		const FVector Far = A0 + Fw * 180000.f;
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerPath(Far + Rt * 160000.f + Up * 70000.f, Far + Up * 95000.f, Far - Rt * 160000.f + Up * 80000.f, Up); Lv->TrailerAt(36.f); ALunarLeviathan::SunShade = 1.f; }
		break;
	}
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
		GEngine->Exec(W, TEXT("lunar.day"));   // v noci je povrch černý a planeta „zmizí“
		Basis(Pl->PoleTop() + FVector(-3000, -6200, 0), FVector(1, 0, 0));
		Place(A0, Fw); A->SetProp(TEXT("/Game/Art/Meshes/SM_Wpn_Crowbar.SM_Wpn_Crowbar"), FVector::ZeroVector, FRotator(80.f, 0.f, 0.f)); A->Hold = 0.4f;
		SpawnSpider(A0 + Fw * 450.f, 330.f);
		break;
	case 6: // skříňka: štěrbinami prochází Bellwether (hala v noci)
		GEngine->Exec(W, TEXT("lunar.night"));
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();
			Basis(Tf.TransformPosition(FVector(-650, 0, 0)), Tf.TransformVector(FVector(1, 0, 0)));
			Bell->SetVisibility(true); Bell->SetWorldScale3D(FVector(1.f));
		}
		break;
	case 7: // logo: silueta astronauta s koštětem na obzoru, nad ním leviatan
	{
		GEngine->Exec(W, TEXT("lunar.day"));
		{   // směrem k Zemi (viz honička); vybere nejrovnější místo poblíž, jinak astronauta schová hřbet kopce
			FVector Best = Pl->PoleTop() + FVector(-3000, -6200, 0); double BestE = 1e9;
			for (int32 Ix = -3; Ix <= 3; ++Ix) for (int32 Iy = -3; Iy <= 3; ++Iy)
			{
				const FVector P = Pl->PoleTop() + FVector(-3000 + Ix * 900, -6200 + Iy * 900, 0);
				Basis(P, FVector(-0.4f, -1, 0));
				const double R0 = (A0 - Pl->Center()).Size(); double Er = 0.0;
				for (const float D : { -250.f, 250.f, 500.f, 750.f, 1000.f }) { Er = FMath::Max(Er, FMath::Abs((Surf(A0 + Fw * D) - Pl->Center()).Size() - (R0 - D * D / 30000.0))); }
				if (Er < BestE) { BestE = Er; Best = P; }
			}
			Basis(Best, FVector(-0.4f, -1, 0));
		}
		Place(A0 + Fw * 480.f, Fw);   // zády ke kameře, kouká na Zemi
		A->SetProp(TEXT("/Game/Art/Meshes/SM_Tool_Broom.SM_Tool_Broom"), FVector::ZeroVector, FRotator(-15.f, 0.f, 0.f)); A->Hold = 0.15f;
		Lamp = NewObject<USpotLightComponent>(this); Lamp->SetupAttachment(RootComponent); Lamp->SetUsingAbsoluteLocation(true); Lamp->SetUsingAbsoluteRotation(true);   // studené protisvětlo: obrys astronauta
		Lamp->SetWorldLocationAndRotation(A0 + Fw * 760.f + Up * 160.f, (A0 + Fw * 480.f + Up * 110.f - (A0 + Fw * 760.f + Up * 160.f)).Rotation());
		Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(900.f); Lamp->SetAttenuationRadius(1200.f); Lamp->SetOuterConeAngle(30.f); Lamp->SetInnerConeAngle(12.f);
		Lamp->SetLightColor(FLinearColor(0.7f, 0.82f, 1.f)); Lamp->SetCastShadows(false); Lamp->RegisterComponent();
		const FVector Far = A0 + Fw * 220000.f;
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerPath(Far + Rt * 160000.f + Up * 26000.f, Far + Up * 44000.f, Far - Rt * 160000.f + Up * 34000.f, Up); }
		UE_LOG(LogTemp, Display, TEXT("Lunar: trailer leviathan %s A0r=%.0f surfr=%.0f Up=%s Fw=%s astro=%s"), ALunarLeviathan::Get(W) ? TEXT("ok") : TEXT("MISSING"), (A0 - Pl->Center()).Size(), (Surf(A0 + Fw * 480.f) - Pl->Center()).Size(), *Up.ToString(), *Fw.ToString(), *A->GetActorLocation().ToString());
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
	const float Len = ShotLen, K = Ts / Len;
	switch (Shot)
	{
	case 0:
	{
		if (House && Ts > 0.25f && House->bOuterShut) { House->bOuterShut = false; LunarFx::Burst(W, House->GetActorTransform().TransformPosition(FVector(0, LunarBase::HallY + 330, 120)), FLinearColor(0.8f, 0.8f, 0.8f), 18); }
		const float Walk = FMath::Max(0.f, Ts - 0.7f);
		A->SetGait(Walk > 0.f ? 140.f : 0.f, 0.f);
		Place(A0 + Fw * (140.f * Walk), Fw);
		Look(A0 + Fw * (900.f - 60.f * Ts) + Rt * 150.f + Up * 150.f, A0 + Fw * (120.f + 140.f * Walk * 0.5f) + Up * 120.f, 55.f);
		break;
	}
	case 1:
	{
		const float E = TrEase(K), D = 400.f * FMath::Pow(140.f, E);    // 4 m -> 560 m, plynule (jeden směr, bez přeskoků)
		Place(A0 + Fw * (100.f * Ts), Fw);
		Steps(true, false);
		const FVector Dir = PullDir();
		const FVector At = FMath::Lerp(A->GetActorLocation() + Up * 100.f, Pl->Center(), E * E);
		Look(A->GetActorLocation() + Dir * D, At, 60.f);
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerAt(FMath::Lerp(22.f, 50.f, K)); ALunarLeviathan::SunShade = 1.f; }
		break;
	}
	case 2:
	{
		if (Ts < 1.4f) // kotník: krok do prachu, stopy zůstávají
		{
			Place(A0 + Fw * (95.f * Ts), Fw);
			Steps(true, true);
			const FVector Foot = A->GetActorLocation() + Fw * 20.f;
			Look(Foot + Rt * 115.f + Fw * 70.f + Up * 14.f, Foot + Up * 12.f, 42.f);
			break;
		}
		if (!bKneel) // klekne a drhne zem zubním kartáčkem
		{
			bKneel = true; KneelAt = A->GetActorLocation(); A->SetGait(0.f, 0.f); A->Kneel = 1.f; A->Scrub = 1.f; PuffT = 0.f;
			A->SetProp(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(8.f, 0.f, -6.f), FRotator(-80.f, 0.f, 0.f), FVector(0.3f, 0.025f, 0.02f));
			LunarVisual::Tint(A->GetProp(), FLinearColor(0.92f, 0.93f, 0.95f));
		}
		const float Tk = Ts - 1.4f;
		PuffT -= 1.f / 30.f;
		if (PuffT <= 0.f) { PuffT = 0.3f; Dust(Surf(KneelAt + Fw * 62.f + Rt * 14.f), 4, 0.25f); }
		Look(KneelAt + Rt * (430.f - 40.f * Tk) + Fw * 160.f + Up * 120.f, KneelAt + Fw * 30.f + Up * 50.f, 55.f);
		break;
	}
	case 3:
	{
		const float Sp = 200.f;   // pomalý běh přes obzor, pevná kamera z dálky (astronaut na linii obzoru proti hvězdám)
		A->SetGait(Sp, 0.85f);
		const FVector P = A0 + Fw * 1650.f + Rt * (-330.f + Sp * Ts);
		Place(P, Rt);
		const FVector Mid = Surf(A0 + Fw * 1650.f);
		Look(A0 + Up * 115.f, Mid + (Mid - Pl->Center()).GetSafeNormal() * 90.f, 26.f);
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
		if (Ts < 1.7f) // astronaut honí pavouka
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
			const float Tb = Ts - 1.7f;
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
		const float E = TrEase(K);   // pomalý jízdní nájezd zespodu a náklon vzhůru k obloze (logo nad Zemí)
		Look(A0 - Fw * (180.f - 110.f * E) + Up * (28.f + 40.f * E) + Rt * (70.f * (1.f - E)), A0 + Fw * 480.f + Up * (125.f + 60.f * E), FMath::Lerp(44.f, 40.f, E));
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(W)) { Lv->TrailerAt(FMath::Lerp(25.f, 55.f, K)); ALunarLeviathan::SunShade = 1.f; }   // jinak zastíní slunce a povrch zčerná
		break;
	}
	case 9:
	{
		const float E = TrEase(Ts / 1.3f);   // ruka v ponku, pak se stáhne s kartáčkem
		A->Hold = FMath::Lerp(0.98f, 0.45f, E);
		if (Ts > 0.55f && !A->GetProp()->GetStaticMesh())
		{
			A->SetProp(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(8.f, 0.f, -6.f), FRotator(-80.f, 0.f, 0.f), FVector(0.3f, 0.025f, 0.02f));
			LunarVisual::Tint(A->GetProp(), FLinearColor(0.92f, 0.93f, 0.95f));
		}
		Look(A0 + Fw * (30.f - 10.f * Ts) + Rt * 200.f + Up * 150.f, A0 + Fw * 70.f + Rt * 10.f + Up * 112.f, 50.f);   // přes rameno na ponk a ruce
		break;
	}
	case 10:
		if (AStaticMeshActor* V = Veh.Get())
		{
			const FVector P = Surf(A0 + Fw * (450.f * Ts + 500.f)), U = (P - Pl->Center()).GetSafeNormal();
			FVector F = Fw - U * FVector::DotProduct(Fw, U); F.Normalize();
			V->SetActorLocationAndRotation(P, FRotationMatrix::MakeFromXZ(F, U).Rotator());
			if (Drum) { Drum->SetRelativeRotation(FRotator(-Ts * 900.f, 0.f, 0.f)); }
			const FVector Front = P + F * 300.f;
			double Got = 0.0;
			if (bHasFront) { Pl->VacuumStroke(VehFront, Front, FVector::CrossProduct(U, F), 300.0, 35.0, 1e6, Got, VehCarry); }
			VehFront = Front; bHasFront = true;
			if (FMath::Fmod(Ts, 0.2f) < 1.f / 30.f) { Dust(Front + U * 40.f + FVector::CrossProduct(U, F) * FMath::FRandRange(-120.f, 120.f), 8, 1.4f); }
			Look(P - F * (1100.f - 120.f * Ts) + FVector::CrossProduct(U, F) * 650.f + U * 620.f, P + U * 60.f, 55.f);   // zezadu z boku a shora: vysátá brázda vede k vozu
		}
		break;
	case 11:
		if (ALunarRobots* Rb = TActorIterator<ALunarRobots>(W) ? *TActorIterator<ALunarRobots>(W) : nullptr; Rb && Rb->Count() > 0)
		{
			const FVector B = Rb->BotPos(0), U = (B - Pl->Center()).GetSafeNormal();
			const FVector Sd = FVector::CrossProduct(U, (BeltCt - B).GetSafeNormal()).GetSafeNormal();
			const FVector Dc = (BeltCt - B).GetSafeNormal();
			Look(B - Dc * 200.f + Sd * (170.f - 25.f * Ts) + U * 75.f, B + U * 20.f + Dc * 60.f, 50.f);   // nízko u robota, za ním kontejner
		}
		break;
	case 12: // nízko u pásu, kanystry jedou kolem kamery k přijímači
		Look(BeltCam + BeltDir * (-60.f * Ts), BeltCam + BeltDir * 700.f - BeltUp * 40.f, 55.f);
		break;
	case 13:
		if (!Lamp) // slabé světlo od kamery, ať jsou věže vidět ve tmě
		{
			Lamp = NewObject<USpotLightComponent>(this); Lamp->SetupAttachment(RootComponent); Lamp->SetUsingAbsoluteLocation(true); Lamp->SetUsingAbsoluteRotation(true);
			Lamp->SetWorldLocationAndRotation(A0 + Fw * 700.f + Up * 260.f, (A0 + Rt * 150.f + Up * 100.f - (A0 + Fw * 700.f + Up * 260.f)).Rotation());
			Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(160.f); Lamp->SetAttenuationRadius(1600.f); Lamp->SetOuterConeAngle(40.f); Lamp->SetLightColor(FLinearColor(0.6f, 0.7f, 1.f)); Lamp->SetCastShadows(false); Lamp->RegisterComponent();
		}
		Look(A0 + Fw * (560.f + 40.f * Ts) + Rt * 60.f + Up * 90.f, A0 + Rt * 160.f + Up * 190.f, 58.f);
		break;
	case 8:
		if (House)
		{
			const FTransform Tf = House->GetActorTransform();   // kužel z kopule (HexX, 0) mezi kamerou a ponkem, pomalý nájezd
			A->Hold = 0.55f + 0.08f * FMath::Sin(Ts * 3.f);
			Look(Tf.TransformPosition(FVector(980.f + 160.f * K, -560.f + 70.f * K, 110.f + 20.f * K)), Tf.TransformPosition(FVector(2250.f, 120.f, 210.f)), 46.f);
		}
		break;
	default: break;
	}
}

void ALunarTrailer::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bOn) { return; }
	if (bStill) // pozadí menu: 40 snímků na usazení světla, jeden snímek a konec
	{
		if (Shot != 14) { StartShot(14); }
		Look(A0 - Fw * 430.f + Rt * 170.f + Up * 165.f, A0 + Fw * 400.f - Rt * 330.f + Up * 150.f, 55.f);   // za zády, zametač v pravé třetině
		if (ALunarLeviathan* Lv = ALunarLeviathan::Get(GetWorld())) { Lv->TrailerAt(36.f); ALunarLeviathan::SunShade = 1.f; }
		if (Frame == 40) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Trailer/menubg.png"), false, false); }
		if (++Frame > 48) { bOn = false; GEngine->Exec(GetWorld(), TEXT("quit")); }
		return;
	}
	int32 Pi = 0; while (Pi < TrN - 1 && T >= TrAt[Pi + 1]) { ++Pi; }
	ShotT0 = TrAt[Pi]; ShotLen = TrAt[Pi + 1] - TrAt[Pi];
	if (TrOrder[Pi] != Shot) { StartShot(TrOrder[Pi]); }
	TickShot(T - ShotT0);
	const bool bSave = !bPreview || Frame % 10 == 0;
	if (bSave) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Trailer/f_%05d.png"), FMath::RoundToInt(T * 30.f)), false, false); }
	++Frame; T += 1.f / 30.f;
	if (T >= End) { bOn = false; UE_LOG(LogTemp, Display, TEXT("Lunar: trailer done frames=%d"), Frame); GEngine->Exec(GetWorld(), TEXT("quit")); }
}

FVector ALunarTrailer::FlatNear(const FVector& P0, const FVector& Dir, double Step) const
{
	const ALunarPlanet* Pl = TrPlanet(GetWorld());
	if (!Pl) { return P0; }
	FVector Best = P0; double BestE = 1e9;
	for (int32 Ix = -3; Ix <= 3; ++Ix) for (int32 Iy = -3; Iy <= 3; ++Iy)
	{
		const FVector P = P0 + FVector(Ix * Step, Iy * Step, 0.0), G = Surf(P), U = (G - Pl->Center()).GetSafeNormal();
		if (Pl->IsOnPad(G) || Pl->IsInBase(G)) { continue; }
		const FVector F = (Dir - U * FVector::DotProduct(Dir, U)).GetSafeNormal(), R = FVector::CrossProduct(U, F);
		const double R0 = (G - Pl->Center()).Size(); double Er = 0.0;
		for (const float D : { -400.f, 400.f, 900.f, 1400.f }) { for (const float Sx : { -300.f, 300.f }) { const double D2 = D * D + Sx * Sx; Er = FMath::Max(Er, FMath::Abs((Surf(G + F * D + R * Sx) - Pl->Center()).Size() - (R0 - D2 / 30000.0))); } }
		if (Er < BestE) { BestE = Er; Best = P; }
	}
	return Best;
}

void ALunarTrailer::RefillMoon()
{
	ALunarPlanet* Pl = TrPlanet(GetWorld());
	if (!Pl) { return; }
	const double R = (Pl->PoleTop() - Pl->Center()).Size();
	for (const FVector D : { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0), FVector(0, 0, 1), FVector(0, 0, -1) }) { Pl->TestRefill(Pl->Center() + D * R, R * 1.15); }
}

void ALunarTrailer::SetupBelt()
{
	UWorld* W = GetWorld();
	ALunarBelts* B = TActorIterator<ALunarBelts>(W) ? *TActorIterator<ALunarBelts>(W) : nullptr;
	ALunarStation* St = nullptr;
	for (ALunarStation* S : TActorRange<ALunarStation>(W)) { if (S->Kind == 2) { St = S; } }
	if (!B || !St) { UE_LOG(LogTemp, Display, TEXT("Lunar: trailer belt missing")); return; }
	B->Clear();
	const FVector Out = -St->GetActorForwardVector(), Mouth = St->GetActorLocation() + Out * 230.0;
	for (int32 K = 11; K >= 0; --K) { B->AddSeg(Mouth + Out * (50.0 + 100.0 * K), -Out); }
	const int32 Ct = B->AddSeg(Mouth + Out * 1250.0, -Out, 3);
	B->ContainerAdd(Ct, 400.0);
	BeltCt = B->ContainerPos(Ct); BeltUp = B->ContainerUp(Ct); BeltDir = -Out;
	const FVector Sd = FVector::CrossProduct(BeltUp, BeltDir).GetSafeNormal();
	BeltCam = Mouth + Out * 1000.0 + Sd * 95.0 + BeltUp * 70.0;
	if (ALunarRobots* Rb = TActorIterator<ALunarRobots>(W) ? *TActorIterator<ALunarRobots>(W) : nullptr) { for (int32 K = 0; K < 3; ++K) { Rb->Add(BeltCt, 7.f * K); } }
	UE_LOG(LogTemp, Display, TEXT("Lunar: trailer belt container=%d robots ok"), Ct);
}

void ALunarTrailer::Steps(bool bPrints, bool bPuff)
{
	ALunarAstroPuppet* A = Astro.Get();
	if (!A) { return; }
	for (int32 I = 0; I < 2; ++I)
	{
		if (A->Steps[I] == SeenSteps[I]) { continue; }
		SeenSteps[I] = A->Steps[I];
		if (bPrints) { Print(A->FootPos(I)); }
		if (bPuff) { Dust(A->FootPos(I), 18); }
	}
}

void ALunarTrailer::Print(const FVector& Foot)
{
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ALunarAstroPuppet* A = Astro.Get();
	if (!Sph || !A) { return; }
	const FVector U = A->GetActorUpVector(), G = A->GetActorLocation() + U * 0.6f + (Foot - A->GetActorLocation()) - U * FVector::DotProduct(Foot - A->GetActorLocation(), U);
	if (AStaticMeshActor* D = GetWorld()->SpawnActor<AStaticMeshActor>(G, FRotationMatrix::MakeFromXZ(A->GetActorForwardVector(), U).Rotator()))
	{
		UStaticMeshComponent* C = D->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Sph); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		D->SetActorScale3D(FVector(0.3f, 0.13f, 0.012f));
		LunarVisual::Tint(C, FLinearColor(0.13f, 0.125f, 0.12f));
	}
}

void ALunarTrailer::DustLayer(const FVector& P, float R)
{
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cyl) { return; }
	const FVector G = Surf(P), U = (G - TrPlanet(GetWorld())->Center()).GetSafeNormal();
	for (int32 I = 0; I < 4; ++I) // pár překrytých disků různé barvy, aby okraj nebyl jeden ostrý kruh
	{
		const FVector Off = (Rt * FMath::Sin(I * 2.1f) + Fw * FMath::Cos(I * 2.1f)) * (I ? R * 0.35f : 0.f);
		if (AStaticMeshActor* D = GetWorld()->SpawnActor<AStaticMeshActor>(G + Off + U * (0.2f + 0.08f * I), FRotationMatrix::MakeFromZ(U).Rotator()))
		{
			UStaticMeshComponent* C = D->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Cyl); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
			const float Rr = I ? R * 0.6f : R;
			D->SetActorScale3D(FVector(Rr / 50.f, Rr / 50.f, 0.004f));
			LunarVisual::Tint(C, FLinearColor(0.4f, 0.385f, 0.36f) * (0.92f + 0.05f * I));
		}
	}
}

void ALunarTrailer::Dust(const FVector& At, int32 Count, float Speed)
{
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Sph) { return; }
	for (int32 I = 0; I < Count; ++I)
	{
		AStaticMeshActor* D = GetWorld()->SpawnActor<AStaticMeshActor>(At + FMath::VRand() * 4.f, FRotator::ZeroRotator);
		if (!D) { continue; }
		UStaticMeshComponent* C = D->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Sph); D->SetActorScale3D(FVector(FMath::FRandRange(0.012f, 0.035f)));
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		C->SetSimulatePhysics(true); C->SetEnableGravity(false); C->SetLinearDamping(2.2f); C->SetCastShadow(false);
		LunarVisual::Tint(C, FLinearColor(0.7f, 0.67f, 0.62f) * FMath::FRandRange(0.8f, 1.1f), 0.15f);
		const FVector V = (Rt * FMath::FRandRange(-1.f, 1.f) + Fw * FMath::FRandRange(-1.f, 1.f) + Up * FMath::FRandRange(0.4f, 1.3f)).GetSafeNormal();
		C->SetPhysicsLinearVelocity(V * FMath::FRandRange(40.f, 160.f) * Speed);
		D->SetLifeSpan(2.2f);
	}
}

bool ALunarTrailer::Draw(ALunarHUD* H)
{
	if (!H || !H->GetCv()) { return false; }
	if (!bOn) { if (Frame > 0) { H->DrawRect(FLinearColor::Black, 0.f, 0.f, H->GetCv()->SizeX, H->GetCv()->SizeY); return true; } return false; }   // po konci: černo, žádný HUD
	UCanvas* C = H->GetCv();
	const float S = C->SizeY / 720.f, SW = C->SizeX / S, Ts = T - ShotT0;
	const FLinearColor Bone(0.88f, 0.82f, 0.68f);
	auto R = [&](const FLinearColor& Cl, float X, float Y, float Wd, float Hh) { H->DrawRect(Cl, X * S, Y * S, Wd * S, Hh * S); };
	if (Shot == 6) // pohled štěrbinami dvířek skříňky: černo, čtyři vodorovné průzory
	{
		const float Slits[4] = { 230.f, 292.f, 354.f, 416.f };
		float Y = 0.f;
		for (const float Sy : Slits) { R(FLinearColor::Black, 0.f, Y, SW, Sy - Y); Y = Sy + 38.f; }
		R(FLinearColor::Black, 0.f, Y, SW, 720.f - Y);
	}
	const FString Ti = Shot >= 0 && Shot < TrN ? FString(TrTitle[Shot]) : FString();
	if (!Ti.IsEmpty()) // titulek QD: kostěné písmo mezi linkami s kosočtverci, pomalu se rozsvítí a zhasne
	{
		const float Len = ShotLen;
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
		const float Bar = 92.f * TrEase(Ts / 1.5f);   // širokoúhlé pruhy (2,39:1)
		R(FLinearColor::Black, 0.f, 0.f, SW, Bar); R(FLinearColor::Black, 0.f, 720.f - Bar, SW, Bar);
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
		if (Ts > 5.7f) { R(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp((Ts - 5.7f) / 0.8f, 0.f, 1.f)), 0.f, 0.f, SW, 720.f); }
	}
	// zatmívačky: začátek a krátce mezi záběry
	const float Fin = Shot == 8 ? 1.f - FMath::Clamp(Ts / 0.7f, 0.f, 1.f) : (Shot == 6 || Shot == 7) ? 1.f - FMath::Clamp(Ts / 0.35f, 0.f, 1.f) : 0.f;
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
		if (Tr) { Tr->Begin(Args.Contains(TEXT("preview")), From, Args.Contains(TEXT("menubg"))); }
	}));
