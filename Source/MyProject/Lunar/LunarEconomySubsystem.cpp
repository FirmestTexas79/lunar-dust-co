#include "Lunar/LunarEconomySubsystem.h"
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
#include "Lunar/DrillField.h"
#include "Lunar/QuestGiver.h"
#include "Lunar/LunarSaveGame.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/EventDirector.h"
#include "Lunar/DayNightDirector.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

void ULunarEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ZoneCapacity = 0.0; // base supply only via console; the start area is a real ADustZone
}

void ULunarEconomySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld())
	{
		return;
	}
	// The template level streams in (World Partition) and its floor is dished, so build our own arena far above it and
	// move the player there (Tick). ponytail: fixed arena origin, replace with the real Blender base level.
	const FVector Floor(0.0, 0.0, 50000.0);
	{		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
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
			Box(FVector(Floor.X + 3000, Floor.Y, Floor.Z - 50.0), FVector(200, 200, 1), LunarVisual::Regolith); // ponytail: flat placeholder surface, replace with the Blender base
			// Zones by walls: start (around the base, x < 1300), surroundings (1300..4900), crater (> 4900). 600 cm gate in the middle of each wall.
			for (const double WallX : { 1300.0, 3100.0, 4900.0 })
			{
				Box(FVector(Floor.X + WallX, Floor.Y + 4150, Floor.Z + 250), FVector(1, 77, 5), LunarVisual::Wall);
				Box(FVector(Floor.X + WallX, Floor.Y - 4150, Floor.Z + 250), FVector(1, 77, 5), LunarVisual::Wall);
			}
			// Crater: a low rim ring around Sektor C (open on the west side) and a dark floor disc. ponytail: cubes, replace with a sculpted mesh.
			{
				const FLinearColor Rim(0.38f, 0.36f, 0.34f);
				for (int32 k = 0; k < 16; ++k)
				{
					const double Ang = k * 22.5;
					if (Ang > 150.0 && Ang < 210.0) { continue; } // entrance
					const double R = FMath::DegreesToRadians(Ang);
					Box(Floor + FVector(5900 + 900 * FMath::Cos(R), 900 * FMath::Sin(R), 70), FVector(3.8, 1.5, 1.4), Rim, FRotator(0, Ang + 90, 0));
				}
				Box(Floor + FVector(5900, 0, 1), FVector(17, 17, 0.02), FLinearColor(0.18f, 0.17f, 0.17f));
			}
			// Cave in the surroundings zone: tunnel (x 1600..2400, y 4050..4350) into a chamber (x 2400..2900, y 3900..4500), roof 260 cm up, a lamp inside.
			{
				const double Hz = 130.0;
				Box(Floor + FVector(2000, 4200, 260), FVector(8, 3, 0.2), LunarVisual::Wall);          // tunnel roof
				Box(Floor + FVector(2650, 4200, 260), FVector(5, 6, 0.2), LunarVisual::Wall);          // chamber roof
				Box(Floor + FVector(2000, 4050, Hz), FVector(8, 0.2, 2.6), LunarVisual::Wall);         // tunnel sides
				Box(Floor + FVector(2000, 4350, Hz), FVector(8, 0.2, 2.6), LunarVisual::Wall);
				Box(Floor + FVector(2650, 3900, Hz), FVector(5, 0.2, 2.6), LunarVisual::Wall);         // chamber sides
				Box(Floor + FVector(2650, 4500, Hz), FVector(5, 0.2, 2.6), LunarVisual::Wall);
				Box(Floor + FVector(2900, 4200, Hz), FVector(0.2, 6, 2.6), LunarVisual::Wall);         // chamber end
				Box(Floor + FVector(2400, 3975, Hz), FVector(0.2, 1.5, 2.6), LunarVisual::Wall);       // chamber front, either side of the tunnel
				Box(Floor + FVector(2400, 4425, Hz), FVector(0.2, 1.5, 2.6), LunarVisual::Wall);
				if (APointLight* L = InWorld.SpawnActor<APointLight>(Floor + FVector(2650, 4200, 200), FRotator::ZeroRotator))
				{
					L->GetLightComponent()->SetMobility(EComponentMobility::Movable);
					L->GetLightComponent()->SetIntensity(4000.f);
					L->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.7f, 0.4f));
					L->PointLightComponent->SetAttenuationRadius(900.f);
				}
			}		}
	}
	// Controls hint for the first seconds (same line the events use).
	ShowMessage(FText::FromString(TEXT("LMB vys\u00e1v\u00e1n\u00ed, RMB st\u0159\u00edlen\u00ed, F prodej, Tab obchod. P\u0159es den t\u011b\u017e, v noci bra\u0148 z\u00e1kladnu. C\u00edl: odemkni Sektor C.")), 18.f);

	// Decoration from the Blender models in /Game/Art/Meshes. ponytail: hardcoded spots, move to a data table when the level is designed.
	{
		struct FProp { const TCHAR* Mesh; FVector Pos; double Yaw; double Scale; };
		const FProp Props[] = {
			{ TEXT("SM_Base_Module"), FVector(-1200, 0, 0), 0, 1 },
			{ TEXT("SM_Base_Corridor"), FVector(-592.5, 0, 0), 90, 1 },
			{ TEXT("SM_Prop_Antenna"), FVector(-1200, 800, 0), 0, 1 },
			{ TEXT("SM_Prop_Container"), FVector(-1200, -800, 0), 0, 1 },
			{ TEXT("SM_Prop_SolarPanel"), FVector(-1800, 500, 0), 90, 1 },
			{ TEXT("SM_Prop_SolarPanel"), FVector(-1800, 1000, 0), 90, 1 },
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
			{ TEXT("SM_Rock_01"), FVector(1450, 4450, 0), 100, 1.2 },  // cave mouth
			{ TEXT("SM_Rock_03"), FVector(1450, 3950, 0), 20, 1 },
			{ TEXT("SM_Rock_02"), FVector(6000, -2500, 0), 70, 1.4 },  // crater surroundings
			{ TEXT("SM_Rock_04"), FVector(7300, 1200, 0), 200, 1.4 },
		};
		for (const FProp& P : Props)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), P.Mesh, P.Mesh));
			AStaticMeshActor* A = M ? InWorld.SpawnActor<AStaticMeshActor>(Floor + P.Pos, FRotator(0, P.Yaw, 0)) : nullptr;
			if (A)
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(M);
				A->SetActorScale3D(FVector(P.Scale));
			}
		}
	}	if (!TActorIterator<ADustDepot>(&InWorld))
	{
		InWorld.SpawnActor<ADustDepot>(Floor + FVector(350, -350, 50), FRotator::ZeroRotator); // ponytail: fixed spot, place by hand when the level is designed
	}
	// Hand drill patch and the three quest givers. ponytail: fixed spots like the depot.
	if (!TActorIterator<ADrillField>(&InWorld))
	{
		InWorld.SpawnActor<ADrillField>(Floor + FVector(400, 1400, 0), FRotator::ZeroRotator);
		InWorld.SpawnActor<ADrillField>(Floor + FVector(2650, 4200, 0), FRotator::ZeroRotator); // in the cave: dust settles slowly under the roof
		// A roof over the +Y half of the patch (a shelter): dust settles slower under it than under the open sky.
		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			if (AStaticMeshActor* Roof = InWorld.SpawnActor<AStaticMeshActor>(Floor + FVector(400, 1450, 260), FRotator::ZeroRotator))
			{
				Roof->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Roof->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Roof->SetActorScale3D(FVector(2.4, 1.0, 0.1));
				LunarVisual::Tint(Roof->GetStaticMeshComponent(), LunarVisual::Wall);
			}
		}
		const FVector Spots[] = { FVector(-600, 1200, 90), FVector(2500, 1800, 90), FVector(4000, -1800, 90) };
		for (int32 i = 0; i < 3; ++i)
		{
			if (AQuestGiver* G = InWorld.SpawnActor<AQuestGiver>(Floor + Spots[i], FRotator::ZeroRotator)) { G->QuestIndex = i; }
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
		{ TEXT("Sektor A"), FVector(2200, 0, 0), 40.0, 100.0 },
		{ TEXT("Sektor B"), FVector(4000, 0, 0), 150.0, 1000.0 },
		{ TEXT("Sektor C"), FVector(5800, 0, 0), 600.0, 10000.0 },
	};
	for (const FDraft& D : Drafts)
	{
		if (ADustZone* Z = InWorld.SpawnActor<ADustZone>(Floor + D.Offset + FVector(0, 0, 5), FRotator::ZeroRotator))
		{
			Z->ZoneName = D.Name;
			Z->Capacity = D.Capacity;
			Z->UnlockCost = D.Cost;
			if (D.Cost <= 0.0) { Z->TryUnlock(); } // free start area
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

bool ULunarEconomySubsystem::HasVacuumTarget() const
{
	return VacuumZone.IsValid() && VacuumZone->Dust > 0.0;
}

double ULunarEconomySubsystem::GetInventoryCapacity() const
{
	const ULunarEconomySettings* S = GetDefault<ULunarEconomySettings>();
	double Cap = S->BackpackCapacity;
	for (const FLunarUpgradeDef& U : S->Upgrades)
	{
		if (U.Effect == ELunarUpgradeEffect::Capacity) { Cap += U.EffectPerLevel * GetLevel(U.Id); }
	}
	return Cap;
}

double ULunarEconomySubsystem::SellInventory()
{
	const double Sold = Inventory;
	Credits += Sold;
	DeliveredDust += Sold;
	Inventory = 0.0;
	if (Sold >= 1.0) { LunarAudio::Play2D(GetWorld(), TEXT("SFX_Sell")); }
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
	LunarAudio::Play2D(GetWorld(), TEXT("SFX_Unlock"));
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
		AAutomationUnit* Unit = GetWorld()->SpawnActor<AAutomationUnit>(Player->GetActorLocation() + FVector(0, 0, 200), FRotator::ZeroRotator);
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
	if (!bLoaded) { LoadFromSlot(); } // zones exist since OnWorldBeginPlay
	if (!bWon)
	{
		for (const TWeakObjectPtr<ADustZone>& Z : Zones)
		{
			if (Z.IsValid() && Z->ZoneName == TEXT("Sektor C"))
			{
				bWon = true; // goal reached, the game just keeps going (ponytail: no end screen)
				ShowMessage(FText::FromString(TEXT("Gratuluji! Odemkl jsi Sektor C, cel\u00fd m\u011bs\u00ed\u010dn\u00ed prach je tv\u016fj.")), 12.f);
			}
		}
	}
	SaveTimer += DeltaTime;
	if (SaveTimer > 30.f) { SaveTimer = 0.f; SaveToSlot(); }
	SyncUnits();
	if (!bTeleported)
	{
		if (APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0)) { P->SetActorLocation(FVector(0.0, 0.0, 50120.0)); bTeleported = true; }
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
static const TCHAR* SaveSlot = TEXT("Lunar");

void ULunarEconomySubsystem::Deinitialize()
{
	if (GetWorld() && GetWorld()->IsGameWorld()) { SaveToSlot(); }
	Super::Deinitialize();
}

void ULunarEconomySubsystem::LoadFromSlot()
{
	bLoaded = true;
	ULunarSaveGame* Save = Cast<ULunarSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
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
	Levels = Save->Levels;
	DeliveredDust = Save->DeliveredDust;
	Day = FMath::Max(1, Save->Day);
	UnlockedTier = Save->UnlockedTier;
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
	Save->Inventory = Inventory;
	Save->SavedAt = FDateTime::UtcNow();
	Save->Levels = Levels;
	Save->DeliveredDust = DeliveredDust;
	Save->Day = Day;
	Save->UnlockedTier = UnlockedTier;
	for (const TWeakObjectPtr<ADustZone>& Z : Zones)
	{
		if (Z.IsValid()) { Save->UnlockedZones.Add(Z->ZoneName); }
	}
	UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
}

void ULunarEconomySubsystem::ResetSave()
{
	UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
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
