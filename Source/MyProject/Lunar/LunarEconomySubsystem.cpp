#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarSupply.h"
#include "Lunar/LunarVault.h"
#include "Lunar/LunarFault.h"
#include "Lunar/LunarHorde.h"
#include "Lunar/LunarHomeDust.h"
#include "Lunar/LunarGod.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarContract.h"
#include "Lunar/LunarSuit.h"
#include "Lunar/LunarLeviathan.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Lunar/LunarTower.h"
#include "Lunar/LunarNest.h"
#include "Lunar/LunarEconomySettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarVisual.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Lunar/AutomationUnit.h"
#include "Lunar/DustDepot.h"
#include "Lunar/LunarTerrain.h"
#include "Lunar/QuestGiver.h"
#include "Lunar/LunarSaveGame.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarBelts.h"
#include "Lunar/LunarRobots.h"
#include "Lunar/LunarFinale.h"
#include "Lunar/LunarSettings.h"
#include "Lunar/LunarBasement.h"
#include "Lunar/LunarBellwether.h"
#include "Lunar/LunarArmory.h"
#include "Lunar/LunarMycelium.h"
#include "Lunar/LunarDiary.h"
#include "Lunar/LunarIntro.h"
#include "Lunar/LunarHideSpot.h"
#include "Lunar/LunarRadio.h"
#include "Lunar/LunarVending.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/LunarScribe.h"
#include "Lunar/LunarTerminal.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarDig.h"
#include "Lunar/LunarAmbience.h"
#include "Lunar/LunarVehicle.h"
#include "MyProjectCharacter.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/EventDirector.h"
#include "Lunar/DayNightDirector.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/App.h"
#include "Lunar/DroneTerminal.h"
#include "Lunar/LunarSky.h"
#include "Lunar/LunarFactory.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ULunarEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ZoneCapacity = 0.0; // base supply only via console; the start area is a real ADustZone
}

void ULunarEconomySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages"))) { V->Set(0); } // žlutá hláška o přetečení VSM
	// výkon: bez Lumenu (GI, odrazy) a bez virtuálních stínů - PS1 styl vypadá stejně a hra běží několikrát rychleji (hlavně na noteboocích)
	for (const TCHAR* C : { TEXT("r.DynamicGlobalIlluminationMethod 0"), TEXT("r.ReflectionMethod 2"), TEXT("r.Shadow.Virtual.Enable 0"), TEXT("r.Lumen.DiffuseIndirect.Allow 0"), TEXT("r.Lumen.Reflections.Allow 0") })
	{
		FString Name, Val; FString(C).Split(TEXT(" "), &Name, &Val);
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(*Name)) { V->Set(*Val, ECVF_SetByGameSetting); }
	}
	bMenu = InWorld.IsGameWorld() && FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(), TEXT("nomenu"));
	bSkipSave = InWorld.IsGameWorld() && !bMenu; // test runs (-nomenu, no rendering) read slot 1 but never write it
	if (InWorld.IsGameWorld() && bMenu && PendingSlot() > 0) { Slot = PendingSlot(); PendingSlot() = 0; bMenu = false; } // Načíst hru z pauzy: rovnou do zvolené pozice
	LunarSettings::Load(); LunarSettings::Apply(&InWorld);
	RefreshSlots();
	if (!InWorld.IsGameWorld())
	{
		return;
	}
	// The template level streams in (World Partition) and its floor is dished, so build our own world far above it and
	// move the player there (Tick). ponytail: fixed origin, replace with the real Blender level.
	const FVector Floor = LunarArena::Floor;
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		auto Box = [&](FVector Center, FVector Scale, FLinearColor Color, FRotator Rot = FRotator::ZeroRotator)
		{
			if (AStaticMeshActor* A = InWorld.SpawnActor<AStaticMeshActor>(Center, Rot))
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(Cube);
				A->SetActorScale3D(Scale);
				LunarVisual::Tint(A->GetStaticMeshComponent(), Color);
			}
		};
		// Crater (location 3): low poly terrain from Blender (Tools/make_crater_blender.py) - a big crater with a flat floor
		// (the voxel ground with dust and the dig spot shows through), rim, hills and small craters; an old lander on the floor.
		const FVector CraterC = Floor + FVector(15000, -270, 0);
		auto Prop = [&](const TCHAR* Name, const FVector& Pos, const FRotator& Rot, double Scale = 1.0) -> AStaticMeshActor*
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Name, Name));
			AStaticMeshActor* A = M ? InWorld.SpawnActor<AStaticMeshActor>(Pos, Rot) : nullptr;
			if (A)
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(M);
				A->SetActorScale3D(FVector(Scale));
			}
			return A;
		};
		if (!Prop(TEXT("SM_CraterTerrain"), CraterC, FRotator::ZeroRotator))
		{
			for (int32 k = 0; k < 16; ++k) // fallback when the asset is missing: the old ring of boxes
			{
				const double Rad = FMath::DegreesToRadians(k * 22.5);
				Box(CraterC + FVector(900 * FMath::Cos(Rad), 900 * FMath::Sin(Rad), 70), FVector(3.8, 1.5, 1.4), FLinearColor(0.38f, 0.36f, 0.34f), FRotator(0, k * 22.5 + 90, 0));
			}
		}
		Prop(TEXT("SM_Lander"), CraterC + FVector(650, 750, 0), FRotator(0, 200, 0));
		// Boulders on the slopes: dropped onto the terrain a moment later (its collision has to be in the physics scene first).
		FTimerHandle RockTimer;
		TWeakObjectPtr<UWorld> WeakWorld(&InWorld);
		InWorld.GetTimerManager().SetTimer(RockTimer, FTimerDelegate::CreateLambda([WeakWorld, CraterC]()
		{
			UWorld* W = WeakWorld.Get();
			if (!W) { return; }
			FRandomStream R(7);
			for (int32 k = 0; k < 45; ++k)
			{
				const FVector P = CraterC + FVector(R.FRandRange(-6500.0, 6800.0), R.FRandRange(-5500.0, 5900.0), 0.0);
				if (FVector::Dist2D(P, CraterC) < 1700.0) { continue; } // keep the floor (dig spot, lander) clear
				FHitResult Hit;
				if (!W->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 3000), P - FVector(0, 0, 100), ECC_Visibility)) { continue; }
				UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/SM_Rock_0%d.SM_Rock_0%d"), 1 + k % 4, 1 + k % 4));
				if (AStaticMeshActor* A = M ? W->SpawnActor<AStaticMeshActor>(Hit.ImpactPoint - FVector(0, 0, 15), FRotator(R.FRandRange(-10.f, 10.f), R.FRandRange(0.f, 360.f), 0)) : nullptr)
				{
					A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
					A->GetStaticMeshComponent()->SetStaticMesh(M);
					A->SetActorScale3D(FVector(R.FRandRange(0.5, 2.4)));
				}
			}
		}), 0.5f, false);	}
	// The diggable ground under the dig zones and under the slab.
	if (!TActorIterator<ALunarTerrain>(&InWorld))
	{
		InWorld.SpawnActor<ALunarTerrain>(FVector(LunarArena::WorldMinX, LunarArena::WorldMinY, Floor.Z), FRotator::ZeroRotator);
	}
	if (!TActorIterator<ALunarSky>(&InWorld)) { InWorld.SpawnActor<ALunarSky>(); }
	if (!TActorIterator<ALunarFactory>(&InWorld)) { InWorld.SpawnActor<ALunarFactory>(); } // belts, presses, sell pads (hotbar slots 4-6) // stars, Milky Way and Earth instead of a blue sky
	// The three dig spots (5 x 5 m, one per location), the only way through the crust: an orange frame on the ground.
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		for (const FVector2D& Spot : LunarArena::ZoneCenter)
		{
			for (int32 I = 0; I < 4; ++I)
			{
				const bool bAlongY = I < 2;
				const double S = (I % 2) ? 255.0 : -255.0;
				const FVector Pos = FVector(Spot.X, Spot.Y, Floor.Z + 15.0) + (bAlongY ? FVector(S, 0, 0) : FVector(0, S, 0));
				if (AStaticMeshActor* A = InWorld.SpawnActor<AStaticMeshActor>(Pos, FRotator::ZeroRotator))
				{
					A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
					A->GetStaticMeshComponent()->SetStaticMesh(Cube);
					A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					A->SetActorScale3D(bAlongY ? FVector(0.1, 5.2, 0.3) : FVector(5.2, 0.1, 0.3));
					LunarVisual::Tint(A->GetStaticMeshComponent(), FLinearColor(1.f, 0.55f, 0.1f));
				}
			}
		}
	}

	// Decoration from the Blender models in /Game/Art/Meshes. The old line-shaped layout is moved into the three locations by X:
	// base group -> location 1, middle -> location 2, far -> location 3. ponytail: hardcoded spots, move to a data table when the level is designed.
	double RoofZ = 462.0, CorridorZ = 330.0; // measured from the real meshes below, so nothing floats
	{
		struct FProp { const TCHAR* Mesh; FVector Pos; double Yaw; double Scale; };
		const FProp Props[] = {
			{ TEXT("SM_Base_Module"), FVector(-1200, 0, 0), 0, 1 },
			{ TEXT("SM_Base_Corridor"), FVector(-592.5, 0, 0), 90, 1 },
			{ TEXT("SM_Prop_Antenna"), FVector(-1200, 0, 452), 0, 0.6 }, // the dish on the module roof (4.62 m)
			{ TEXT("SM_Prop_Container"), FVector(-1670, 0, 0), 0, 1 },
			{ TEXT("SM_Prop_SolarPanel"), FVector(-1330, -120, 462), 90, 1 },
			{ TEXT("SM_Prop_SolarPanel"), FVector(-1070, 140, 462), 90, 1 },
			// machinery yard north of the base (tank, gas rack, fan, generator, pipe run), a vent unit by the container
			// on the north wall of the module (y = +306): pipe run, vent unit, fan
			{ TEXT("SM_Prop_Pipes"), FVector(-1200, 326, 0), 0, 1 },
			{ TEXT("SM_Prop_Vent"), FVector(-1000, 351, 0), 90, 1 },
			{ TEXT("SM_Prop_Fan"), FVector(-1380, 331, 120), 90, 1 },
			{ TEXT("SM_Prop_Tank"), FVector(-1500, 390, 0), 0, 1 },
			{ TEXT("SM_Prop_BottleRack"), FVector(-800, 380, 0), 0, 1 },
			{ TEXT("SM_Prop_Generator"), FVector(700, 1100, 0), -90, 1 },
			{ TEXT("SM_Crater"), FVector(3000, 2900, 2), 0, 1 },
			{ TEXT("SM_Rock_01"), FVector(800, 1700, 0), 30, 1 },
			{ TEXT("SM_Rock_01"), FVector(5300, -1700, 0), 200, 1.3 },
			{ TEXT("SM_Rock_02"), FVector(1700, 2000, 0), 120, 1 },
			{ TEXT("SM_Rock_02"), FVector(4400, -2100, 0), 300, 1.2 },
			{ TEXT("SM_Rock_03"), FVector(900, -2200, 0), 60, 1 },
			{ TEXT("SM_Rock_03"), FVector(4000, 1900, 0), 250, 1 },
			{ TEXT("SM_Rock_04"), FVector(5600, 2500, 0), 10, 1 },
			{ TEXT("SM_Rock_04"), FVector(2500, -3200, 0), 140, 1.2 },
			{ TEXT("SM_Rock_04"), FVector(-300, 2300, 0), 80, 1 },
			{ TEXT("SM_Rock_02"), FVector(6000, -2500, 0), 70, 1.4 },
			{ TEXT("SM_Rock_04"), FVector(7300, 1200, 0), 200, 1.4 },
		};
		for (const FProp& P : Props)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), P.Mesh, P.Mesh));
			const FVector Shift = P.Pos.X < 1500 ? LunarArena::S1 : (P.Pos.X < 5000 ? LunarArena::S2 : LunarArena::S3);
			AStaticMeshActor* A = M ? InWorld.SpawnActor<AStaticMeshActor>(Floor + Shift + P.Pos, FRotator(0, P.Yaw, 0)) : nullptr;
			UE_LOG(LogTemp, Display, TEXT("Lunar: prop %s mesh=%d spawned=%d at %s"), P.Mesh, M != nullptr, A != nullptr, *(Floor + Shift + P.Pos).ToString());
			if (A)
			{
				if (P.Pos.X < 1500) { A->Tags.Add(TEXT("PlanetBase")); } // základna se přesune na plošinu planety
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				if (FString(P.Mesh).StartsWith(TEXT("SM_Base"))) // the hollow base: a convex hull would close the doors, so use the real triangles
				{
					if (UBodySetup* BS = M->GetBodySetup()) { BS->CollisionTraceFlag = CTF_UseComplexAsSimple; BS->InvalidatePhysicsData(); BS->CreatePhysicsMeshes(); }
				}
				A->GetStaticMeshComponent()->SetStaticMesh(M);
				A->SetActorScale3D(FVector(P.Scale));
				if (FString(P.Mesh) == TEXT("SM_Base_Module")) { RoofZ = M->GetBoundingBox().Max.Z; }
				if (FString(P.Mesh) == TEXT("SM_Base_Corridor")) { CorridorZ = M->GetBoundingBox().Max.Z; }
				if (P.Pos.Z >= 400.0) { A->SetActorLocation(Floor + Shift + FVector(P.Pos.X, P.Pos.Y, RoofZ)); } // antenna and panels stand on the module roof
			}
		}
	}
	if (!TActorIterator<ADustDepot>(&InWorld))
	{
		if (ADustDepot* Dp = InWorld.SpawnActor<ADustDepot>(Floor + LunarArena::S1 + FVector(350, -350, 50), FRotator::ZeroRotator)) { Dp->Tags.Add(TEXT("PlanetBase")); } // ponytail: fixed spot, place by hand when the level is designed
	}
	// The three quest givers, one per location.
	if (!TActorIterator<AQuestGiver>(&InWorld))
	{
		// 0 Pavel: comm terminal just outside the base entrance; 1 the ghost: the crashed module (window toward the base); 2 the alien
		const FVector Spots[] = { FVector(1080, -6330, 0), FVector(-55, 5330, 10), FVector(13600, -1100, 90) }; // the alien waits on the crater floor
		const FRotator Rots[] = { FRotator::ZeroRotator, FRotator(3, 195, 0), FRotator::ZeroRotator };
		for (int32 i = 0; i < 3; ++i)
		{
			if (AQuestGiver* G = InWorld.SpawnActor<AQuestGiver>(Floor + Spots[i], Rots[i])) { G->QuestIndex = i; if (i == 0) { G->Tags.Add(TEXT("PlanetBase")); } }
		}
		// Starlink-style dish on the corridor roof by the entrance (Pavel's link)
		if (UStaticMesh* Dish = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Starlink.SM_Starlink")))
		{
			if (AStaticMeshActor* A = InWorld.SpawnActor<AStaticMeshActor>(Floor + LunarArena::S1 + FVector(-592.5, -100, CorridorZ), FRotator(0, 20, 0)))
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(Dish);
				A->Tags.Add(TEXT("PlanetBase"));
			}
		}
	}
	if (TActorIterator<ADustZone>(&InWorld))
	{
		return; // zones were placed by hand
	}

	// ponytail: hardcoded draft zones (name, offset, capacity, cost); move to settings when balancing starts
	struct FDraft { const TCHAR* Name; FVector Offset; double Capacity; double Cost; };
	const FDraft Drafts[] = {
		{ TEXT("Start"), FVector(350, 0, 0), GetDefault<ULunarEconomySettings>()->StartCapacity, 0.0 },
		// one hidden anchor per location: buying it opens the whole location (ALunarTerrain::RegionOf)
		{ TEXT("Okol\u00ed"), FVector(4000, 0, 0), 150.0, 1000.0 },
		{ TEXT("Kr\u00e1ter"), FVector(5800, 0, 0), 600.0, 10000.0 },
	};
	for (const FDraft& D : Drafts)
	{
		const FVector Shift = D.Offset.X < 1500 ? LunarArena::S1 : (D.Offset.X < 5000 ? LunarArena::S2 : LunarArena::S3);
		if (ADustZone* Z = InWorld.SpawnActor<ADustZone>(Floor + Shift + D.Offset + FVector(0, 0, 5), FRotator::ZeroRotator))
		{
			Z->ZoneName = D.Name;
			Z->Capacity = D.Capacity;
			Z->UnlockCost = D.Cost;
			if (D.Cost <= 0.0) { Z->TryUnlock(); } // free start area
			Z->SetActorHiddenInGame(true); // ponytail: invisible anchor; drones still fly to it until they get the ground as target
		}
	}

	// Events: use the Blueprint child set in Project Settings (BP_EventDirector) if there is one, else the plain C++ class.
	TSubclassOf<AEventDirector> DirectorClass = GetDefault<ULunarEconomySettings>()->EventDirectorClass.LoadSynchronous();
	InWorld.SpawnActor<AEventDirector>(DirectorClass ? DirectorClass.Get() : AEventDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);

	// Day and night with waves of enemies: Blueprint child BP_DayNight if it exists.
	TSubclassOf<ADayNightDirector> NightClass = GetDefault<ULunarEconomySettings>()->DayNightDirectorClass.LoadSynchronous();
	InWorld.SpawnActor<ADayNightDirector>(NightClass ? NightClass.Get() : ADayNightDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
}
void ULunarEconomySubsystem::ShowMessage(const FText& Text, float Seconds, FName Voice)
{
	EventMessage = Text;
	MessageStart = GetWorld()->GetTimeSeconds();
	MessageUntil = MessageStart + Seconds;
	MessageVoice = Voice;
	BlipChar = 0;
}

int32 ULunarEconomySubsystem::GetShownChars() const
{
	return GetWorld() ? static_cast<int32>((GetWorld()->GetTimeSeconds() - MessageStart) * 35.0) : 0;
}

bool ULunarEconomySubsystem::GetActiveMessage(FText& OutText) const
{
	if (GetWorld() && GetWorld()->GetTimeSeconds() < MessageUntil) { OutText = EventMessage; return true; }
	return false;
}

bool ULunarEconomySubsystem::IsTickable() const
{
	return !IsTemplate() && GetWorld() && GetWorld()->IsGameWorld();
}

TStatId ULunarEconomySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULunarEconomySubsystem, STATGROUP_Tickables);
}

// Base supply (start area + console bonus; never runs dry, ponytail: give it a dust stock too if it feels too easy)
// plus every unlocked zone that still has dust.
double ULunarEconomySubsystem::GetZoneCapacity() const
{
	double Cap = ZoneCapacity;
	for (const TWeakObjectPtr<ADustZone>& Z : Zones)
	{
		if (Z.IsValid() && Z->Dust > 0.0) { Cap += Z->Capacity; }
	}
	return Cap;
}

void ULunarEconomySubsystem::GetGross(double& Manual, double& Auto) const
{
	const ULunarEconomySettings* S = GetDefault<ULunarEconomySettings>();
	Manual = S->BaseManualPower;
	Auto = 0.0;
	double Mult = 1.0;
	for (const FLunarUpgradeDef& U : S->Upgrades)
	{
		const double Add = U.EffectPerLevel * GetLevel(U.Id);
		switch (U.Effect)
		{
		case ELunarUpgradeEffect::ManualPower: Manual += Add; break;
		case ELunarUpgradeEffect::AutoIncome: Auto += Add; break;
		case ELunarUpgradeEffect::Multiplier: Mult += Add; break;
		case ELunarUpgradeEffect::Capacity: break; // handled by GetInventoryCapacity
		case ELunarUpgradeEffect::TurretCount:
		case ELunarUpgradeEffect::TurretDamage:
		case ELunarUpgradeEffect::BaseHealth:
		case ELunarUpgradeEffect::DrillSize: break; // used by the day/night director and the turrets
		}
	}
	Manual = (bVacuuming && HasVacuumTarget() && Inventory < GetInventoryCapacity()) ? Manual * Mult : 0.0;
	Auto *= Mult * AutoScale;
}

double ULunarEconomySubsystem::GetIncomePerSecond() const
{
	double Manual = 0.0, Auto = 0.0;
	GetGross(Manual, Auto);
	return LunarEconomy::CapIncome(Manual + Auto, GetZoneCapacity());
}

double ULunarEconomySubsystem::GetManualRate() const
{
	const ULunarEconomySettings* S = GetDefault<ULunarEconomySettings>();
	double Manual = S->BaseManualPower, Mult = 1.0;
	for (const FLunarUpgradeDef& U : S->Upgrades)
	{
		if (U.Effect == ELunarUpgradeEffect::ManualPower) { Manual += U.EffectPerLevel * GetLevel(U.Id); }
		else if (U.Effect == ELunarUpgradeEffect::Multiplier) { Mult += U.EffectPerLevel * GetLevel(U.Id); }
	}
	return Manual * Mult;
}

bool ULunarEconomySubsystem::HasVacuumTarget() const
{
	if (TActorIterator<ALunarPlanet>(GetWorld())) { return false; } // on the planet the dust comes from the surface grid, not from zones
	return VacuumZone.IsValid() && VacuumZone->Dust > 0.0;
}

double ULunarEconomySubsystem::GetInventoryCapacity() const
{
	if (bPlanetTools) { return bDriving ? VehicleCapacity() : ToolCapacity(ActiveTool); }
	const ULunarEconomySettings* S = GetDefault<ULunarEconomySettings>();
	double Cap = S->BackpackCapacity;
	for (const FLunarUpgradeDef& U : S->Upgrades)
	{
		if (U.Effect == ELunarUpgradeEffect::Capacity) { Cap += U.EffectPerLevel * GetLevel(U.Id); }
	}
	return Cap;
}

void ULunarEconomySubsystem::RecordIncome(double Amount)
{
	if (Amount > 0.0 && GetWorld()) { IncomeLog.Add({ GetWorld()->GetTimeSeconds(), static_cast<float>(Amount) }); }
}

double ULunarEconomySubsystem::GetAverageIncome() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	double Sum = 0.0;
	for (const TPair<double, float>& E : IncomeLog) { if (Now - E.Key <= 60.0) { Sum += E.Value; } }
	return Sum / FMath::Clamp(Now, 10.0, 60.0); // ponytail: the first minute is divided by the elapsed time
}

void ULunarEconomySubsystem::SelectTool(int32 I)
{
	if (I < 0 || I >= LunarTools::Count || !ToolOwned[I] || I == ActiveTool || bDriving) { return; }
	ToolKg[ActiveTool] = Inventory;
	ActiveTool = I;
	Inventory = ToolKg[I];
}

bool ULunarEconomySubsystem::BuyTool(int32 I)
{
	if (I < 0 || I >= LunarTools::Count || ToolOwned[I] || Credits < LunarTools::Defs[I].Price) { return false; }
	Credits -= LunarTools::Defs[I].Price;
	ToolOwned[I] = true;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Buy"));
	AssignSlot(1, I); // nový nástroj jde do slotu 2 (ten předchozí zůstane ve stanici i s prachem)
	return true;
}

void ULunarEconomySubsystem::AssignSlot(int32 S, int32 Tool)
{
	if (S < 0 || S > 1 || Tool < 0 || Tool >= LunarTools::Count || !ToolOwned[Tool]) { return; }
	if (Slots[1 - S] == Tool) { Slots[1 - S] = Slots[S]; } // už je v druhém slotu: prohodit
	Slots[S] = Tool;
	if (!IsCarried(ActiveTool)) { SelectTool(Tool); }
}

double ULunarEconomySubsystem::PourUpTo(double Max)
{
	double Took = 0.0;
	auto Take = [&](double& Src) { const double T = FMath::Clamp(FMath::Min(Src, Max - Took), 0.0, Src); Src -= T; Took += T; };
	Take(Inventory);
	for (const int32 S : Slots) { if (S >= 0 && (bDriving || S != ActiveTool)) { Take(ToolKg[S]); } }
	return Took;
}

bool ULunarEconomySubsystem::BuyVehicle(int32 T)
{
	if (T < 0 || T >= LunarVehicles::Count || OwnsVehicle(T) || Credits < LunarVehicles::Defs[T].Price) { return false; }
	Credits -= LunarVehicles::Defs[T].Price;
	(T == 0 ? bVehicleOwned : bVeh2Owned) = true;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Buy"));
	SwitchVehicle(T); // nové vozidlo vyjede před garáž
	return true;
}

bool ULunarEconomySubsystem::SwitchVehicle(int32 T)
{
	if (T < 0 || T >= LunarVehicles::Count || !OwnsVehicle(T) || bDriving) { return false; }
	const bool bChange = T != VehType || !TActorIterator<ALunarVehicle>(GetWorld());
	if (!bChange) { return false; }
	VehType = T;
	for (ALunarVehicle* V : TActorRange<ALunarVehicle>(GetWorld())) { V->Destroy(); } // to staré zajede do garáže (Tick postaví nové před vraty)
	bVehPlaced = false;
	VehicleKg = FMath::Min(VehicleKg, VehicleCapacity());
	return true;
}

bool ULunarEconomySubsystem::UpgradeVehicle(int32 Up)
{
	if (!(bVehicleOwned || bVeh2Owned) || Up < 0 || Up >= LunarVehicles::Ups || VehLevel[Up] >= LunarVehicles::MaxLevel) { return false; }
	const int32 Cost = LunarVehicles::UpCost(Up, VehLevel[Up]);
	if (Credits < Cost) { return false; }
	Credits -= Cost;
	++VehLevel[Up];
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Upgrade"));
	return true;
}

bool ULunarEconomySubsystem::UpgradeCap()
{
	if (CapLevel >= LunarTools::CapMax) { return false; }
	const int32 Cost = LunarTools::CapCost(CapLevel);
	if (Credits < Cost) { return false; }
	Credits -= Cost;
	++CapLevel;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Upgrade"));
	return true;
}

bool ULunarEconomySubsystem::UpgradeRobotReach()
{
	if (RobotReachLevel >= LunarRobot::ReachMax) { return false; }
	const int32 Cost = LunarRobot::ReachCost(RobotReachLevel);
	if (Credits < Cost) { return false; }
	Credits -= Cost;
	++RobotReachLevel;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Upgrade"));
	return true;
}

bool ULunarEconomySubsystem::UpgradeTool(int32 I)
{
	if (I < 0 || I >= LunarTools::Count || !ToolOwned[I] || ToolLevel[I] >= LunarTools::MaxLevel) { return false; }
	const int32 Cost = LunarTools::UpgradeCost(I, ToolLevel[I]);
	if (Credits < Cost) { return false; }
	Credits -= Cost;
	++ToolLevel[I];
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Upgrade"));
	return true;
}

double ULunarEconomySubsystem::Pour(double Share)
{
	double Sum = Inventory;
	for (int32 I = 0; I < LunarTools::Count; ++I) { if (I != ActiveTool || bDriving) { Sum += ToolKg[I]; ToolKg[I] = 0.0; } } // ve vozidle je prach aktivního nástroje v ToolKg
	Inventory = 0.0;
	const double Total = Sum;
	double Iron = FMath::Min(IronKg, Sum), Glow = FMath::Min(GlowKg, Sum - Iron); IronKg = GlowKg = 0.0;
	PouredIronDay += Iron;
	// ENERGETIKA: svítící prach do reaktoru (když ho máš), nastavený podíl zbytku do rafinérie na kyslík, zbytek k prodeji
	if (GetLevel(TEXT("pw_reactor")) > 0 && GetLevel(TEXT("pw_noglow")) == 0) { ReactorKg += Glow; Sum -= Glow; Glow = 0.0; }
	const double F = FMath::Clamp(Share >= 0.0 ? Share : LunarPower::SplitPct[FMath::Clamp(GetLevel(TEXT("pw_split")), 0, 4)] / 100.0, 0.0, 1.0);
	RefineIronKg += Iron * F; RefineKg += (Sum - Iron) * F;
	Iron *= 1.0 - F; Sum *= 1.0 - F; Glow = FMath::Min(Glow, Sum);
	MachineKg += Sum;
	MachineBonus += Iron * 15.0 + Glow * 30.0; // železo +15 kr/kg, svítící prach +30 kr/kg
	if (Total >= 0.01) { LunarAudio::Play2D(GetWorld(), TEXT("SFX_Pour_Container")); } // vysypání do přijímače základny
	return Total;
}

double ULunarEconomySubsystem::SellMachine()
{
	const double Kg = MachineKg, Bonus = MachineBonus, Pay = Kg * LunarTools::KrPerKg + Bonus;
	MachineKg = 0.0; MachineBonus = 0.0;
	Credits += Pay;
	RecordIncome(Pay);
	DeliveredDust += Kg;
	if (Kg >= 0.01) { LunarAudio::Play2D(GetWorld(), TEXT("SFX_Sell")); ShowMessage(FText::FromString(Bonus >= 1.0 ? FString::Printf(TEXT("Prodáno %.1f kg prachu: +%.0f kr  (příplatek za železo a svítící prach %.0f kr)"), Kg, Pay, Bonus) : FString::Printf(TEXT("Prodáno %.1f kg prachu: +%.0f kr"), Kg, Pay)), 4.f); }
	return Pay;
}

double ULunarEconomySubsystem::SellInventory()
{
	if (bPlanetTools) { return 0.0; } // na planetě se prodává ve stanici
	const double Sold = Inventory;
	Credits += Sold;
	RecordIncome(Sold);
	DeliveredDust += Sold;
	Inventory = 0.0;
	if (Sold >= 1.0) { LunarAudio::Play2D(GetWorld(), TEXT("SFX_Sell")); ShowMessage(FText::FromString(FString::Printf(TEXT("Odesl\u00e1no dom\u016f na Zemi: +%.0f kr"), Sold)), 2.5f); }
	return Sold;
}
double ULunarEconomySubsystem::GetNextCost(FName Id) const
{
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		if (U.Id == Id)
		{
			return LunarEconomy::CostOfNextLevel(U.BaseCost, U.CostGrowth, GetLevel(Id));
		}
	}
	return -1.0;
}

static const FLunarUpgradeDef* FindUpgrade(FName Id)
{
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		if (U.Id == Id) { return &U; }
	}
	return nullptr;
}

bool ULunarEconomySubsystem::IsAvailable(FName Id) const
{
	const FLunarUpgradeDef* U = FindUpgrade(Id);
	return U && U->Tier <= UnlockedTier && (U->Requires.IsNone() || GetLevel(U->Requires) > 0);
}

bool ULunarEconomySubsystem::IsMaxed(FName Id) const
{
	const FLunarUpgradeDef* U = FindUpgrade(Id);
	return U && LunarEconomy::IsMaxed(U->MaxLevel, GetLevel(Id));
}

double ULunarEconomySubsystem::GetEffectSum(ELunarUpgradeEffect Effect) const
{
	double Sum = 0.0;
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		if (U.Effect == Effect) { Sum += U.EffectPerLevel * GetLevel(U.Id); }
	}
	return Sum;
}

const FLunarTierGate* ULunarEconomySubsystem::GetNextGate() const
{
	const TArray<FLunarTierGate>& Gates = GetDefault<ULunarEconomySettings>()->TierGates;
	return Gates.IsValidIndex(UnlockedTier) ? &Gates[UnlockedTier] : nullptr;
}

bool ULunarEconomySubsystem::CanUnlockNextTier() const
{
	const FLunarTierGate* G = GetNextGate();
	return G && Credits >= G->Credits && DeliveredDust >= G->DeliveredDust;
}

bool ULunarEconomySubsystem::UnlockNextTier()
{
	if (!CanUnlockNextTier()) { return false; }
	Credits -= GetNextGate()->Credits;
	++UnlockedTier;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Upgrade"));
	return true;
}

bool ULunarEconomySubsystem::BuyUpgrade(FName Id)
{
	const double Cost = GetNextCost(Id);
	if (Cost < 0.0 || !IsAvailable(Id) || IsMaxed(Id) || Credits < Cost)
	{
		return false;
	}
	Credits -= Cost;
	Levels.FindOrAdd(Id)++;
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Buy"));
	return true;
}

FString ULunarEconomySubsystem::GetStatusText() const
{
	FString Text = FString::Printf(TEXT("Credits: %.1f   Income: %.2f/s (cap %.1f)%s"),
		Credits, GetIncomePerSecond(), ZoneCapacity, bVacuuming ? TEXT("  [vacuuming]") : TEXT(""));
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		Text += FString::Printf(TEXT("\n  %s  lvl %d  next %.1f"), *U.Id.ToString(), GetLevel(U.Id), GetNextCost(U.Id));
	}
	return Text;
}

void ULunarEconomySubsystem::SyncUnits()
{
	Units.RemoveAll([](const TWeakObjectPtr<AAutomationUnit>& U) { return !U.IsValid(); });
	// Robots for the "robot" upgrade, flying drones for every other AutoIncome upgrade (cosmetic, capped: 12 drones, 6 robots).
	int32 WantedDrones = 0;
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		if (U.Effect == ELunarUpgradeEffect::AutoIncome && U.Id != FName(TEXT("robot"))) { WantedDrones += GetLevel(U.Id); }
	}
	WantedDrones = FMath::Min(WantedDrones, 12);
	const int32 WantedRobots = FMath::Min(GetLevel(FName(TEXT("robot"))), 6);
	int32 Drones = 0, Robots = 0;
	for (const TWeakObjectPtr<AAutomationUnit>& U : Units) { (U->IsGround() ? Robots : Drones)++; }
	const APawn* Player = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	while (Player && (Drones < WantedDrones || Robots < WantedRobots))
	{
		const bool bRobot = Drones >= WantedDrones;
		const ADustDepot* Depot = TActorIterator<ADustDepot>(GetWorld()) ? *TActorIterator<ADustDepot>(GetWorld()) : nullptr; // spawn at the depot: the player may not be inside a location yet
		AAutomationUnit* Unit = GetWorld()->SpawnActor<AAutomationUnit>((Depot ? Depot->GetActorLocation() : Player->GetActorLocation()) + FVector(0, 0, 200), FRotator::ZeroRotator);
		if (!Unit) { break; }
		if (bRobot) { Unit->MakeGround(); Robots++; } else { Drones++; }
		Units.Add(Unit);
	}
}
void ULunarEconomySubsystem::Tick(float DeltaTime)
{
	// Mumble: one blip per two typed letters (not for spaces/punctuation), random pitch. ponytail: sound per voice, no real speech.
	if (GetWorld()->GetTimeSeconds() < MessageUntil)
	{
		const FString Msg = EventMessage.ToString();
		const int32 Shown = FMath::Min(GetShownChars(), Msg.Len());
		for (; BlipChar < Shown; ++BlipChar)
		{
			if (BlipChar % 2 == 0 && FChar::IsAlnum(Msg[BlipChar]))
			{
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), *MessageVoice.ToString(), *MessageVoice.ToString())))
				{
					UGameplayStatics::PlaySound2D(this, S, 0.5f, FMath::FRandRange(0.8f, 1.25f));
				}
			}
		}
	}
	if (!bLoaded && !bMenu) { LoadFromSlot(); } // zones exist since OnWorldBeginPlay; with the menu the chosen slot loads it
	if (!bWon)
	{
		for (const TWeakObjectPtr<ADustZone>& Z : Zones)
		{
			if (Z.IsValid() && Z->ZoneName == TEXT("Kr\u00e1ter") && Z->bUnlocked)
			{
				bWon = true; // goal reached, the game just keeps going (ponytail: no end screen)
				ShowMessage(FText::FromString(TEXT("Gratuluji! Odemkl jsi Kr\u00e1ter, cel\u00fd m\u011bs\u00ed\u010dn\u00ed prach je tv\u016fj.")), 12.f);
			}
		}
	}
	for (int32 I = IncomeLog.Num() - 1; I >= 0; --I) { if (GetWorld()->GetTimeSeconds() - IncomeLog[I].Key > 60.0) { IncomeLog.RemoveAt(0, I + 1); break; } }
	SaveTimer += DeltaTime;
	if (SaveTimer > 30.f) { SaveTimer = 0.f; SaveToSlot(); }
	SyncUnits();
	if (!bTeleported)
	{
		if (AMyProjectCharacter* C = Cast<AMyProjectCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)); C && !C->IsOnPlanet())
		{
			// ponytail: the planet is the default start while the round Moon is being built (lunar.flat 1 = old flat arena)
			static TAutoConsoleVariable<int32> CFlat(TEXT("lunar.flat"), 0, TEXT("1 = start in the old flat arena"));
			if (CFlat.GetValueOnGameThread() == 0)
			{
				ALunarPlanet* Pl = GetWorld()->SpawnActor<ALunarPlanet>(FVector(0, 0, 200000), FRotator::ZeroRotator);
				TArray<AActor*> Old; // stará provizorní základna z ploché arény: na planetě ji nahrazuje nová budova; mimozemšťan s úkoly jde do haly
				for (AActor* B : TActorRange<AActor>(GetWorld())) { if (B->ActorHasTag(TEXT("PlanetBase"))) { Old.Add(B); } }
				for (AActor* B : Old)
				{
					if (Cast<AQuestGiver>(B)) { B->SetActorLocation(Pl->PoleTop() + FVector(-LunarBase::HexX + 340.0, 420, B->GetActorLocation().Z - LunarArena::Floor.Z)); } // Pavel: na druhé straně místnosti než rafinérie (u ní mu E překáželo)
					else { B->Destroy(); }
				}
				C->EnterPlanet(Pl, FVector(0, 0, 1), FVector(1, 0, 0));
				bPlanetTools = true;
				// zbytky ploché arény (terén, rámečky kopacích míst, kameny) visely ve vesmíru pod Měsícem jako obdélník: skrýt vše malé
				// v její výšce (Měsíc je na Z = 200 000, aréna kolem Z = 50 000; obloha a světla se nechávají), znovu po 3 s
				auto HideArena = [W = GetWorld()]()
				{
					for (AActor* A : TActorRange<AActor>(W))
					{
						if (!Cast<ALunarTerrain>(A) && !Cast<AStaticMeshActor>(A)) { continue; }
						FVector O, E; A->GetActorBounds(false, O, E);
						if (O.Z < 150000.0 && E.GetMax() < 60000.0) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); }
					}
				};
				HideArena();
				FTimerHandle HideT; GetWorld()->GetTimerManager().SetTimer(HideT, FTimerDelegate::CreateLambda(HideArena), 3.f, false);
				ALunarBelts* Bl = GetWorld()->SpawnActor<ALunarBelts>(FVector::ZeroVector, FRotator::ZeroRotator);
				if (Bl) { Bl->Planet = Pl; }
				if (ALunarRobots* Rb = GetWorld()->SpawnActor<ALunarRobots>(FVector::ZeroVector, FRotator::ZeroRotator)) { Rb->Planet = Pl; Rb->Belts = Bl; }
				if (ALunarStation* G = GetWorld()->SpawnActor<ALunarStation>(Pl->PoleTop() + LunarBase::Garage, FRotator(0, 90, 0))) { G->Build(4); } // garáž vpravo před základnou, vrata ven
				{
					// budova základny uprostřed plošiny (hráč začíná v hale): vlevo NÁSTROJE, vpravo VYLEPŠENÍ, vzadu PŘIJÍMAČ se vstupem pásu venku
					if (ALunarStation* H = GetWorld()->SpawnActor<ALunarStation>(Pl->PoleTop(), FRotator::ZeroRotator)) { H->Build(3); }
					const FVector Spots[3] = { FVector(1360.0, 831.0, 0), FVector(LunarBase::HexX + LunarBase::HexAp - 80.0, 250.0, 0), LunarBase::Receiver };   // VÝBAVA: oba obchody u zdí pravého šestiúhelníku
					const double Yaws[3] = { -60, 180, 90 };
					for (int32 K = 0; K < 3; ++K)
					{
						if (ALunarStation* St = GetWorld()->SpawnActor<ALunarStation>(Pl->PoleTop() + Spots[K], FRotator(0, Yaws[K], 0))) { St->Build(K); }
					}
					if (ALunarFinale* Fin = GetWorld()->SpawnActor<ALunarFinale>(FVector::ZeroVector, FRotator::ZeroRotator)) { Fin->Init(Pl); } // BATSIGNAL a konec hry
					if (ALunarBasement* Bs = GetWorld()->SpawnActor<ALunarBasement>(FVector::ZeroVector, FRotator::ZeroRotator)) { Bs->Init(Pl); } // tajný výtah a sklep
					if (ALunarBellwether* Bw = GetWorld()->SpawnActor<ALunarBellwether>(FVector::ZeroVector, FRotator::ZeroRotator)) { Bw->Init(Pl); } // entita č. 02 a nouzová páka
					if (ALunarArmory* Arm = GetWorld()->SpawnActor<ALunarArmory>(FVector::ZeroVector, FRotator::ZeroRotator)) { Arm->Init(Pl); } // pistole na stole s hologramem
					if (ALunarAmbience* Amb = GetWorld()->SpawnActor<ALunarAmbience>(FVector::ZeroVector, FRotator::ZeroRotator)) { Amb->Init(Pl); } // zvuky prostředí, ozvěny, kroky, barvy obrazu
					if (ALunarMycelium* My = GetWorld()->SpawnActor<ALunarMycelium>(FVector::ZeroVector, FRotator::ZeroRotator)) { My->Init(Pl); } // skrytý konec ROZPUŠTĚN
					GetWorld()->SpawnActor<ALunarDiary>(FVector::ZeroVector, FRotator::ZeroRotator); // deník (J)
					ALunarHideSpot::SpawnAll(GetWorld(), Pl); // úkryty pro noc
					if (ALunarRadio* Rd = GetWorld()->SpawnActor<ALunarRadio>(FVector::ZeroVector, FRotator::ZeroRotator)) { Rd->Init(Pl); } // ranní hovory správy stanice
					if (ALunarVending* Vd = GetWorld()->SpawnActor<ALunarVending>(FVector::ZeroVector, FRotator::ZeroRotator)) { Vd->Init(Pl); } // automat v hale
					if (ALunarDayOne* D1 = GetWorld()->SpawnActor<ALunarDayOne>(FVector::ZeroVector, FRotator::ZeroRotator)) { D1->Init(Pl); } // kapitola DEN 1 (čeká na menu)
					GetWorld()->SpawnActor<ALunarScribe>(FVector::ZeroVector, FRotator::ZeroRotator); // Písař, polaroid, klepání, halucinace
					GetWorld()->SpawnActor<ALunarTerminal>(FVector::ZeroVector, FRotator::ZeroRotator);
					GetWorld()->SpawnActor<ALunarDread>(FVector::ZeroVector, FRotator::ZeroRotator); // režie hororu // terminál v hale, návod první noci, noční statistika
					GetWorld()->SpawnActor<ALunarDig>(FVector::ZeroVector, FRotator::ZeroRotator);   // detektor, prach posádky, vrak
					GetWorld()->SpawnActor<ALunarFear>(FVector::ZeroVector, FRotator::ZeroRotator);  // tep, ticho, světlo, lži, prach padlých
					GetWorld()->SpawnActor<ALunarLeviathan>(FVector::ZeroVector, FRotator::ZeroRotator);   // bytost z oblohy
					GetWorld()->SpawnActor<ALunarContract>(FVector::ZeroVector, FRotator::ZeroRotator);    // denní zakázka
					GetWorld()->SpawnActor<ALunarPower>(FVector::ZeroVector, FRotator::ZeroRotator);       // energetika: rafinérie, reaktor, baterie, kyslík
					GetWorld()->SpawnActor<ALunarSuit>(FVector::ZeroVector, FRotator::ZeroRotator);        // skříň se skafandrem a jeho vylepšení
					GetWorld()->SpawnActor<ALunarSupply>(FVector::ZeroVector, FRotator::ZeroRotator);      // zásobovací raketa
					GetWorld()->SpawnActor<ALunarHomeDust>(FVector::ZeroVector, FRotator::ZeroRotator);    // prach zanesený do haly
					GetWorld()->SpawnActor<ALunarGod>(FVector::ZeroVector, FRotator::ZeroRotator);         // režim tvůrce (F8)
					GetWorld()->SpawnActor<ALunarVault>(FVector::ZeroVector, FRotator::ZeroRotator);       // trhlina pod Obrazcem, kostka, Kodex
					GetWorld()->SpawnActor<ALunarFault>(FVector::ZeroVector, FRotator::ZeroRotator);       // noční poruchy: anténa, kyslík, kabel RTG
					GetWorld()->SpawnActor<ALunarHorde>(FVector::ZeroVector, FRotator::ZeroRotator);       // horda pavouků se světluškami
					if (ALunarIntro* In = GetWorld()->SpawnActor<ALunarIntro>(FVector::ZeroVector, FRotator::ZeroRotator)) { In->Init(Pl); } // úvod nové hry
				}
				bTeleported = true;
			}
		}
		if (!bTeleported) if (APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0)) { P->SetActorLocation(FVector(LunarArena::S1.X + 450.0, LunarArena::S1.Y, LunarArena::Base.Z + 120.0)); bTeleported = true; }
	}
	if (bPlanetTools) { Inventory = FMath::Min(Inventory, GetInventoryCapacity()); } // starý save: dřívější batoh nesmí přetékat nástroj
	if (PendBeltPos.Num() > 0) // uložené pásy: jakmile existuje svět pásů, postaví se zpět (zboží na nich se neukládá)
	{
		for (ALunarBelts* Bl : TActorRange<ALunarBelts>(GetWorld())) { Bl->Import(PendBeltPos, PendBeltDir, PendBeltCurve, PendBeltStore); PendBeltPos.Reset(); PendBeltDir.Reset(); PendBeltCurve.Reset(); PendBeltStore.Reset(); break; }
	}
	if (bPlanetTools && OwnsVehicle(VehType) && !bDriving && !TActorIterator<ALunarVehicle>(GetWorld())) // koupené vozidlo parkuje venku (nové před garáží)
	{
		for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld()))
		{
			FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<ALunarVehicle>(bVehPlaced ? VehPos : Pl->PoleTop() + LunarBase::GarageExit, bVehPlaced ? VehRot.Rotator() : FRotator(0, 90, 0), P);
			break;
		}
	}
	if (bPlanetTools && (bNestsPending || !bNestsReady)) // pavoučí hnízda: ze savu, jinak nová (nová hra nebo starší save)
	{
		for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld()))
		{
			if (PendNests.Num() > 0)
			{
				for (ALunarNest* N : TActorRange<ALunarNest>(GetWorld())) { N->Destroy(); }
				for (const FLunarNestSave& S : PendNests)
				{
					if (ALunarNest* N = ALunarNest::Spawn(GetWorld(), Pl, S.Dir, S.Tier, S.Seed, &S.HP))
					{
						N->Age = S.Age;
						if (S.bCleared) { N->ForceGone(); }
					}
				}
			}
			else { ALunarNest::Generate(GetWorld(), Pl, FMath::Rand()); }
			PendNests.Reset(); bNestsPending = false; bNestsReady = true;
			break;
		}
	}
	if (bTowersPending) // věže noční obrany: na planetu (jako pásy, až existuje)
	{
		for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld()))
		{
			for (ALunarTower* T : TActorRange<ALunarTower>(GetWorld())) { T->Destroy(); }
			for (const FLunarTowerSave& S : PendTowers)
			{
				if (ALunarTower* T = ALunarTower::Spawn(GetWorld(), static_cast<ETowerKind>(FMath::Min<int32>(S.Kind, LunarTowers::Kinds - 1)), Pl, S.Pos, S.Yaw))
				{
					T->Level = S.Level; T->Ammo = S.Ammo; T->Bricks = S.Bricks;
					T->Health = S.Health < 0.f ? T->GetMaxHealth() : S.Health;
				}
			}
			PendTowers.Reset(); bTowersPending = false;
			break;
		}
	}
	if (PendDust.Num() > 0) { for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld())) { Pl->ImportDust(PendDust); PendDust.Reset(); break; } } // uložený prach (cestičky, hotové zóny)
	if (PendRobotHome.Num() > 0 && PendBeltPos.Num() == 0) // roboti až po pásech: domov = kontejner
	{
		for (ALunarRobots* R : TActorRange<ALunarRobots>(GetWorld())) { for (int32 I = 0; I < PendRobotHome.Num(); ++I) { R->Add(PendRobotHome[I], PendRobotTheta.IsValidIndex(I) ? PendRobotTheta[I] : 0.f); } PendRobotHome.Reset(); PendRobotTheta.Reset(); break; }
	}
	double Manual = 0.0, Auto = 0.0;
	GetGross(Manual, Auto);
	const double Gross = Manual + Auto;
	const double Scale = Gross > 0.0 ? GetIncomePerSecond() / Gross : 0.0; // zone cap shrinks both parts alike
	const double InvGain = FMath::Clamp(Manual * Scale * DeltaTime, 0.0, GetInventoryCapacity() - Inventory);
	const double AutoGain = Auto * Scale * DeltaTime;
	Inventory += InvGain;
	AutoRate = DeltaTime > 0.f ? AutoGain / DeltaTime : 0.0; // paid when drones unload (PayDrone)

	// Manual dust comes from the zone the player stands in; drones take theirs from every zone that still has
	// dust, split by capacity. Zones settle back afterwards.
	double ActiveCap = 0.0;
	for (const TWeakObjectPtr<ADustZone>& Z : Zones)
	{
		if (Z.IsValid() && Z->Dust > 0.0) { ActiveCap += Z->Capacity; }
	}
	for (const TWeakObjectPtr<ADustZone>& Z : Zones)
	{
		if (!Z.IsValid()) { continue; }
		double Taken = (Z == VacuumZone) ? InvGain : 0.0;
		if (Z->Dust > 0.0 && ActiveCap > 0.0) { Taken += AutoGain * Z->Capacity / ActiveCap; }
		Z->Dust = LunarEconomy::StepDust(Z->Dust, Z->MaxDust(), Z->Capacity, Z->SettleFraction, Taken, DeltaTime);
	}
}
void ULunarEconomySubsystem::RefreshSlots()
{
	SlotInfo.SetNum(3);
	for (int32 I = 1; I <= 3; ++I)
	{
		const ULunarSaveGame* S = Cast<ULunarSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName(I), 0));
		SlotInfo[I - 1] = S ? FString::Printf(TEXT("Den %d, %.0f kredit\u016f"), FMath::Max(1, S->Day), S->Credits) : FString();
	}
}

void ULunarEconomySubsystem::PlaySlot(int32 InSlot)
{
	Slot = FMath::Clamp(InSlot, 1, 9); // 1-3 hráč, 9 = testy
	bMenu = false;
	LoadFromSlot();
}

void ULunarEconomySubsystem::DeleteSlot(int32 InSlot)
{
	UGameplayStatics::DeleteGameInSlot(SlotName(InSlot), 0);
	GConfig->RemoveKey(TEXT("Lunar"), *FString::Printf(TEXT("TermNotes%d"), InSlot), GGameUserSettingsIni);   // poznámky terminálu a fotky nástěnky patří k pozici
	IFileManager::Get().DeleteDirectory(*(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Photos/slot%d"), InSlot)), false, true);
	RefreshSlots();
}

void ULunarEconomySubsystem::Deinitialize()
{
	if (GetWorld() && GetWorld()->IsGameWorld()) { SaveToSlot(); }
	Super::Deinitialize();
}

void ULunarEconomySubsystem::LoadFromSlot()
{
	bLoaded = true;
	ULunarSaveGame* Save = Cast<ULunarSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName(Slot), 0));
	if (!Save) { return; }
	bLoading = true;
	for (ADustZone* Z : TActorRange<ADustZone>(GetWorld()))
	{
		if (!Z->bUnlocked && Save->UnlockedZones.Contains(Z->ZoneName))
		{
			Credits += Z->UnlockCost; // ponytail: pay-and-unlock nets zero, so TryUnlock stays the only unlock path
			Z->TryUnlock();
		}
	}
	bLoading = false;
	Credits = Save->Credits;
	Inventory = Save->Inventory;
	CapLevel = Save->CapLevel;
	RobotReachLevel = FMath::Clamp(Save->RobotReachLevel, 0, LunarRobot::ReachMax);
	RobotStock = FMath::Max(0, Save->RobotStock);
	FinaleStage = Save->FinaleStage;
	if (Save->ToolLevel.Num() > 0 && Save->ToolLevel.Num() <= LunarTools::Count && Save->ToolOwned.Num() == Save->ToolLevel.Num() && Save->ToolKg.Num() == Save->ToolLevel.Num()) { for (int32 I = 0; I < Save->ToolLevel.Num(); ++I) { ToolLevel[I] = Save->ToolLevel[I]; ToolOwned[I] = Save->ToolOwned[I] != 0; ToolKg[I] = Save->ToolKg[I]; } ActiveTool = FMath::Clamp(Save->ActiveTool, 0, LunarTools::Count - 1); MachineKg = Save->MachineKg; }
	PendBeltPos = Save->BeltPos; PendBeltDir = Save->BeltDir; PendBeltCurve = Save->BeltCurve; PendBeltStore = Save->BeltStore;
	PendDust = Save->Dust; PendRobotHome = Save->RobotHome; PendRobotTheta = Save->RobotTheta;
	PendTowers = Save->Towers; bTowersPending = true; Chitin = FMath::Max(0, Save->Chitin);
	PendNests = Save->Nests; bNestsPending = true; bQueenSlain = Save->bQueenSlain;
	if (Save->Slots.Num() == 2) { Slots[0] = Save->Slots[0]; Slots[1] = Save->Slots[1]; }
	else { Slots[0] = ActiveTool; Slots[1] = -1; for (int32 I = LunarTools::Count - 1; I >= 0; --I) { if (ToolOwned[I] && I != ActiveTool) { Slots[1] = I; break; } } } // starší save: aktivní + nejlepší další
	for (int32& S : Slots) { if (S < 0 || S >= LunarTools::Count || !ToolOwned[S]) { S = -1; } }
	if (Slots[0] < 0) { Slots[0] = 0; }
	if (!IsCarried(ActiveTool)) { ToolKg[ActiveTool] = Inventory; ActiveTool = Slots[0]; Inventory = ToolKg[ActiveTool]; }
	bVehicleOwned = Save->bVehicleOwned; bVeh2Owned = Save->bVeh2Owned; VehType = FMath::Clamp(Save->VehType, 0, LunarVehicles::Count - 1); VehicleKg = Save->VehicleKg; bVehPlaced = Save->bVehPlaced; VehPos = Save->VehPos; VehRot = Save->VehRot;
	for (int32 I = 0; I < LunarVehicles::Ups && Save->VehLevel.IsValidIndex(I); ++I) { VehLevel[I] = Save->VehLevel[I]; }
	Levels = Save->Levels;
	DeliveredDust = Save->DeliveredDust;
	Day = FMath::Max(1, Save->Day);
	UnlockedTier = Save->UnlockedTier;
	if (Save->Stock.Num() == Stock.Num()) { Stock = Save->Stock; }
	TArray<ADroneTerminal*> Spawned;
	for (int32 I = 0; I < Save->Terminals.Num(); ++I)
	{
		// saves from before the world moved to Z = 50 000 hold terminals deep underground; drones flew to them and vanished
		ADroneTerminal* DT = FMath::Abs(Save->Terminals[I].Z - LunarArena::Floor.Z) > 2000.0 ? nullptr : GetWorld()->SpawnActor<ADroneTerminal>(Save->Terminals[I], FRotator::ZeroRotator);
		if (DT) { DT->AssignedDrones = Save->TerminalDrones.IsValidIndex(I) ? Save->TerminalDrones[I] : 0; }
		Spawned.Add(DT);
	}
	if (ALunarFactory* F = TActorIterator<ALunarFactory>(GetWorld()) ? *TActorIterator<ALunarFactory>(GetWorld()) : nullptr)
	{
		for (int32 I = 0; I < Save->Factory.Num(); ++I)
		{
			const FIntVector& V = Save->Factory[I];
			F->Place(static_cast<EFab>(V.Z / 4), FIntPoint(V.X, V.Y), static_cast<uint8>(V.Z % 4), Save->FactoryZ.IsValidIndex(I) ? Save->FactoryZ[I] : LunarArena::Floor.Z);
		}
		for (const FIntVector& L : Save->TerminalLinks) { if (Spawned.IsValidIndex(L.Z) && Spawned[L.Z]) { F->Link(Spawned[L.Z], FIntPoint(L.X, L.Y)); } }
	}
	for (const FLunarUpgradeDef& U : GetDefault<ULunarEconomySettings>()->Upgrades)
	{
		if (GetLevel(U.Id) > 0) { UnlockedTier = FMath::Max(UnlockedTier, U.Tier); } // older saves bought nodes before layers existed
	}

	// Income earned while away: drones only, half rate, at most one hour. ponytail: flat rule, tune when balancing.
	const double Away = FMath::Min((FDateTime::UtcNow() - Save->SavedAt).GetTotalSeconds(), 3600.0);
	if (Save->SavedAt.GetTicks() > 0 && Away > 60.0)
	{
		double Manual = 0.0, Auto = 0.0;
		GetGross(Manual, Auto);
		const double Earned = 0.5 * LunarEconomy::CapIncome(Auto, GetZoneCapacity()) * Away;
		if (Earned >= 1.0)
		{
			Credits += Earned;
			ShowMessage(FText::FromString(FString::Printf(TEXT("Drony vyd\u011blaly %.0f kredit\u016f, zat\u00edmco jsi byl pry\u010d."), Earned)), 10.f);
		}
	}
}

void ULunarEconomySubsystem::SaveToSlot()
{
	if (!bLoaded || bSkipSave) { return; } // never overwrite the save with a world that did not load it yet
	ULunarSaveGame* Save = Cast<ULunarSaveGame>(UGameplayStatics::CreateSaveGameObject(ULunarSaveGame::StaticClass()));
	Save->Credits = Credits;
	Save->Inventory = bDriving ? ToolKg[ActiveTool] : Inventory; // ve vozidle je Inventory zásobník vozidla
	Save->VehicleKg = bDriving ? Inventory : VehicleKg;
	Save->bVehicleOwned = bVehicleOwned; Save->bVeh2Owned = bVeh2Owned; Save->VehType = VehType; Save->bVehPlaced = bVehPlaced; Save->VehPos = VehPos; Save->VehRot = VehRot;
	for (int32 I = 0; I < LunarVehicles::Ups; ++I) { Save->VehLevel.Add(VehLevel[I]); }
	Save->Slots = { Slots[0], Slots[1] };
	for (ALunarPlanet* Pl : TActorRange<ALunarPlanet>(GetWorld())) { Pl->ExportDust(Save->Dust); break; }
	for (const ALunarRobots* R : TActorRange<ALunarRobots>(GetWorld())) { R->Export(Save->RobotHome, Save->RobotTheta); break; }
	Save->CapLevel = CapLevel;
	Save->RobotReachLevel = RobotReachLevel;
	Save->RobotStock = RobotStock;
	Save->Chitin = Chitin;
	Save->bQueenSlain = bQueenSlain;
	for (const ALunarNest* N : TActorRange<ALunarNest>(GetWorld()))
	{
		FLunarNestSave S;
		S.Dir = N->Dir; S.Tier = N->Tier; S.Seed = N->Seed; S.Age = N->Age; S.bCleared = N->bCleared;
		N->ExportHP(S.HP);
		Save->Nests.Add(S);
	}
	for (const ALunarTower* T : TActorRange<ALunarTower>(GetWorld()))
	{
		if (T->IsGhost()) { continue; }
		FLunarTowerSave S;
		S.Kind = static_cast<uint8>(T->Kind); S.Pos = T->GetActorLocation(); S.Yaw = T->Yaw; S.Level = T->Level; S.Health = T->Health; S.Ammo = T->Ammo; S.Bricks = T->Bricks;
		Save->Towers.Add(S);
	}
	Save->FinaleStage = FinaleStage;
	Save->ActiveTool = ActiveTool; Save->MachineKg = MachineKg;
	for (const ALunarBelts* Bl : TActorRange<ALunarBelts>(GetWorld())) { Bl->Export(Save->BeltPos, Save->BeltDir, Save->BeltCurve, Save->BeltStore); break; }
	for (int32 I = 0; I < LunarTools::Count; ++I) { Save->ToolLevel.Add(ToolLevel[I]); Save->ToolOwned.Add(ToolOwned[I] ? 1 : 0); Save->ToolKg.Add(ToolKg[I]); }
	Save->SavedAt = FDateTime::UtcNow();
	Save->Levels = Levels;
	Save->DeliveredDust = DeliveredDust;
	Save->Day = Day;
	Save->UnlockedTier = UnlockedTier;
	Save->Stock = Stock;
	for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { Save->Terminals.Add(DT->GetActorLocation()); Save->TerminalDrones.Add(DT->AssignedDrones); }
	for (const ALunarFactory* F : TActorRange<ALunarFactory>(GetWorld()))
	{
		int32 Idx = 0;
		for (ADroneTerminal* DT : TActorRange<ADroneTerminal>(GetWorld())) { FIntPoint L; if (F->LinkOf(DT, L)) { Save->TerminalLinks.Add(FIntVector(L.X, L.Y, Idx)); } ++Idx; }
		for (const TPair<FIntPoint, FFabCell>& P : F->GetCells()) { Save->Factory.Add(FIntVector(P.Key.X, P.Key.Y, static_cast<int32>(P.Value.Type) * 4 + P.Value.Dir)); Save->FactoryZ.Add(P.Value.Z); }
	}
	for (const TWeakObjectPtr<ADustZone>& Z : Zones)
	{
		if (Z.IsValid()) { Save->UnlockedZones.Add(Z->ZoneName); }
	}
	UGameplayStatics::SaveGameToSlot(Save, SlotName(Slot), 0);
}

void ULunarEconomySubsystem::ResetSave()
{
	UGameplayStatics::DeleteGameInSlot(SlotName(Slot), 0);
	bSkipSave = true;
}

// Console: lunar.save, lunar.resetsave
static FAutoConsoleCommandWithWorld CmdSave(TEXT("lunar.save"), TEXT("lunar.save"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (ULunarEconomySubsystem* E = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr) { E->SaveToSlot(); } }));
static FAutoConsoleCommandWithWorld CmdResetSave(TEXT("lunar.resetsave"), TEXT("lunar.resetsave - delete the save"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (ULunarEconomySubsystem* E = W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr) { E->ResetSave(); } }));

// Console: lunar.vacuum 1|0, lunar.buy <id>, lunar.add <credits>, lunar.zone <capacity>
static ULunarEconomySubsystem* Eco(UWorld* W) { return W ? W->GetSubsystem<ULunarEconomySubsystem>() : nullptr; }

static FAutoConsoleCommandWithWorldAndArgs CmdVacuum(TEXT("lunar.vacuum"), TEXT("lunar.vacuum 1|0"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (ULunarEconomySubsystem* E = Eco(W)) { E->SetVacuuming(A.Num() == 0 || A[0] != TEXT("0")); }
	}));

static FAutoConsoleCommandWithWorldAndArgs CmdBuy(TEXT("lunar.buy"), TEXT("lunar.buy <id>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (ULunarEconomySubsystem* E = Eco(W); E && A.Num() > 0)
		{
			UE_LOG(LogTemp, Display, TEXT("lunar.buy %s: %s"), *A[0], E->BuyUpgrade(FName(*A[0])) ? TEXT("ok") : TEXT("failed"));
		}
	}));

static FAutoConsoleCommandWithWorld CmdTier(TEXT("lunar.tier"), TEXT("lunar.tier - open the next skill tree layer (if affordable)"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (ULunarEconomySubsystem* E = Eco(W)) { UE_LOG(LogTemp, Display, TEXT("lunar.tier: %s"), E->UnlockNextTier() ? TEXT("ok") : TEXT("failed")); } }));

static FAutoConsoleCommandWithWorldAndArgs CmdAdd(TEXT("lunar.add"), TEXT("lunar.add <credits>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (ULunarEconomySubsystem* E = Eco(W); E && A.Num() > 0) { E->AddCredits(FCString::Atod(*A[0])); }
	}));

static FAutoConsoleCommandWithWorldAndArgs CmdZone(TEXT("lunar.zone"), TEXT("lunar.zone <capacity to add>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (ULunarEconomySubsystem* E = Eco(W); E && A.Num() > 0) { E->AddZoneCapacity(FCString::Atod(*A[0])); }
	}));
