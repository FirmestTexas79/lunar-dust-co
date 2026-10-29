#include "Lunar/EventDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarAudio.h"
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
	TriggerEvent(FMath::RandBool() ? ELunarEvent::SolarStorm : ELunarEvent::Meteorite);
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
		Text = TEXT("Sluneční bouře! Drony jsou zpomalené, vysávej ručně.");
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

	LunarAudio::Play2D(this, Type == ELunarEvent::SolarStorm ? TEXT("SFX_SolarStorm") : TEXT("SFX_Meteor"));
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

// Console: lunar.event storm|meteor
static FAutoConsoleCommandWithWorldAndArgs CmdEvent(TEXT("lunar.event"), TEXT("lunar.event storm|meteor"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (!W || A.Num() == 0) { return; }
		for (TActorIterator<AEventDirector> It(W); It; ++It)
		{
			It->TriggerEvent(A[0] == TEXT("storm") ? ELunarEvent::SolarStorm : ELunarEvent::Meteorite);
			return;
		}
	}));
