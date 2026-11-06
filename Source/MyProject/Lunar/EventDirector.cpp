#include "Lunar/EventDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarSkyFx.h"
#include "Lunar/LunarPlanet.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

AEventDirector::AEventDirector()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AEventDirector::BeginPlay()
{
	Super::BeginPlay();
	ScheduleNext();
}

void AEventDirector::ScheduleNext()
{
	GetWorldTimerManager().SetTimer(NextEventTimer, this, &AEventDirector::TriggerRandom, FMath::FRandRange(MinInterval, MaxInterval));
}

void AEventDirector::TriggerRandom()
{
	if (TActorIterator<ALunarPlanet>(GetWorld())) // na Měsíci: bouře, hvězdný déšť nebo déšť meteoritů (zóny ploché arény tu nejsou)
	{
		static const ELunarEvent Moon[3] = { ELunarEvent::SolarStorm, ELunarEvent::StarShower, ELunarEvent::MeteorShower };
		TriggerEvent(Moon[FMath::RandRange(0, 2)]);
	}
	else { TriggerEvent(FMath::RandBool() ? ELunarEvent::SolarStorm : ELunarEvent::Meteorite); }
	ScheduleNext();
}

void AEventDirector::TriggerEvent(ELunarEvent Type)
{
	ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	if (!Eco)
	{
		return;
	}

	FString Text;
	float Duration = MessageSeconds;
	if (Type == ELunarEvent::SolarStorm)
	{
		Eco->SetAutoScale(StormAutoScale);
		GetWorldTimerManager().SetTimer(StormEndTimer, this, &AEventDirector::EndStorm, StormDuration);
		Duration = StormDuration;
		Text = TEXT("Sluneční bouře! Vítr zvedá prach, roboti jsou zpomalení.");
	}
	else if (Type == ELunarEvent::StarShower || Type == ELunarEvent::MeteorShower)
	{
		// co se na obloze stane, rozhoduje Blueprint (OnEventStarted); C++ hlídá jen konec
		ShowerType = Type;
		Duration = ShowerDuration;
		GetWorldTimerManager().SetTimer(ShowerEndTimer, this, &AEventDirector::EndShower, ShowerDuration);
		Text = Type == ELunarEvent::StarShower ? TEXT("Hvězdný déšť! Podívej se na oblohu a něco si přej.")
			: TEXT("Déšť meteoritů! Kolem dopadají kameny, úlomky jdou sebrat.");
	}
	else
	{
		TArray<ADustZone*> Open;
		for (TActorIterator<ADustZone> It(GetWorld()); It; ++It)
		{
			if (It->bUnlocked) { Open.Add(*It); }
		}
		if (Open.IsEmpty())
		{
			return;
		}
		ADustZone* Zone = Open[FMath::RandRange(0, Open.Num() - 1)];
		Zone->Dust = FMath::Min(Zone->MaxDust(), Zone->Dust + Zone->MaxDust() * MeteoriteDustFraction);
		Text = FString::Printf(TEXT("Meteorit dopadl do zóny %s! Rychle ho vysaj."), *Zone->ZoneName);
	}

	if (Type != ELunarEvent::StarShower) { LunarAudio::Play2D(this, Type == ELunarEvent::SolarStorm ? TEXT("SFX_SolarStorm") : TEXT("SFX_Meteor")); }
	Eco->ShowMessage(FText::FromString(Text), Duration);
	OnEventStarted(Type, FText::FromString(Text), Duration);
}

void AEventDirector::EndStorm()
{
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->SetAutoScale(1.0);
	}
	OnEventEnded(ELunarEvent::SolarStorm);
}

void AEventDirector::EndShower() { OnEventEnded(ShowerType); }

void AEventDirector::StartStarShower(float Duration, int32 Density) { if (ALunarSkyFx* F = ALunarSkyFx::Get(GetWorld())) { F->StartStars(Duration, Density); } }
void AEventDirector::StopStarShower() { if (ALunarSkyFx* F = ALunarSkyFx::Get(GetWorld())) { F->StopStars(); } }
void AEventDirector::StartMeteorShower(int32 Count, float Duration) { if (ALunarSkyFx* F = ALunarSkyFx::Get(GetWorld())) { F->StartMeteors(Count, Duration, BigMeteorChance); } }
void AEventDirector::StartDustStorm(float Duration, float Intensity) { if (ALunarSkyFx* F = ALunarSkyFx::Get(GetWorld())) { F->StartDustStorm(Duration, Intensity); } }
void AEventDirector::StopDustStorm() { if (ALunarSkyFx* F = ALunarSkyFx::Get(GetWorld())) { F->StopDustStorm(); } }

// Console: lunar.event storm|meteor|stars|meteors|bigmeteor
static FAutoConsoleCommandWithWorldAndArgs CmdEvent(TEXT("lunar.event"), TEXT("lunar.event storm|meteor|stars|meteors|bigmeteor"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (!W || A.Num() == 0) { return; }
		if (A[0] == TEXT("bigmeteor")) { if (ALunarSkyFx* F = ALunarSkyFx::Get(W)) { F->StartBigMeteor(); } return; }
		for (TActorIterator<AEventDirector> It(W); It; ++It)
		{
			const ELunarEvent T = A[0] == TEXT("storm") ? ELunarEvent::SolarStorm : A[0] == TEXT("stars") ? ELunarEvent::StarShower
				: A[0] == TEXT("meteors") ? ELunarEvent::MeteorShower : ELunarEvent::Meteorite;
			It->TriggerEvent(T);
			return;
		}
	}));
