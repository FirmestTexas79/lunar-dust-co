#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarEconomySettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

void ULunarEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ZoneCapacity = GetDefault<ULunarEconomySettings>()->StartCapacity;
}

bool ULunarEconomySubsystem::IsTickable() const
{
	return !IsTemplate() && GetWorld() && GetWorld()->IsGameWorld();
}

TStatId ULunarEconomySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULunarEconomySubsystem, STATGROUP_Tickables);
}

double ULunarEconomySubsystem::GetIncomePerSecond() const
{
	const ULunarEconomySettings* S = GetDefault<ULunarEconomySettings>();
	double Manual = S->BaseManualPower, Auto = 0.0, Mult = 1.0;
	for (const FLunarUpgradeDef& U : S->Upgrades)
	{
		const double Add = U.EffectPerLevel * GetLevel(U.Id);
		switch (U.Effect)
		{
		case ELunarUpgradeEffect::ManualPower: Manual += Add; break;
		case ELunarUpgradeEffect::AutoIncome: Auto += Add; break;
		case ELunarUpgradeEffect::Multiplier: Mult += Add; break;
		}
	}
	return LunarEconomy::CapIncome(((bVacuuming ? Manual : 0.0) + Auto) * Mult, ZoneCapacity);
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

bool ULunarEconomySubsystem::BuyUpgrade(FName Id)
{
	const double Cost = GetNextCost(Id);
	if (Cost < 0.0 || Credits < Cost)
	{
		return false;
	}
	Credits -= Cost;
	Levels.FindOrAdd(Id)++;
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

void ULunarEconomySubsystem::Tick(float DeltaTime)
{
	Credits += GetIncomePerSecond() * DeltaTime;
	if (GEngine)
	{
		// Temporary debug HUD, replaced by the UMG widget in the HUD issue.
		GEngine->AddOnScreenDebugMessage(1001, 0.f, FColor::Yellow, GetStatusText());
	}
}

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
