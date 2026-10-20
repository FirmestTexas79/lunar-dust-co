#include "Lunar/DayNightDirector.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/Turret.h"
#include "Lunar/DustZone.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "Lunar/LunarTypes.h"
#include "Lunar/LunarAudio.h"
#include "Components/LightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

ADayNightDirector::ADayNightDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	TimeLeft = DayLength;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	MusicDay = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicDay"));
	MusicNight = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicNight"));
	for (UAudioComponent* M : { MusicDay, MusicNight }) { M->SetupAttachment(RootComponent); M->bAutoActivate = false; M->bIsUISound = true; }
}

void ADayNightDirector::BeginPlay()
{
	Super::BeginPlay();
	// ponytail: music_day / music_night are 40 s seamless synth loops; replace with composed tracks later.
	const TCHAR* Names[] = { TEXT("music_day"), TEXT("music_night") };
	UAudioComponent* Comps[] = { MusicDay, MusicNight };
	for (int32 i = 0; i < 2; ++i)
	{
		if (USoundWave* W = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Names[i], Names[i]))) { W->bLooping = true; Comps[i]->SetSound(W); }
	}
	SetMusic(false);
}

void ADayNightDirector::SetMusic(bool bNightTrack)
{
	UAudioComponent* On = bNightTrack ? MusicNight : MusicDay;
	UAudioComponent* Off = bNightTrack ? MusicDay : MusicNight;
	if (Off && Off->IsPlaying()) { Off->FadeOut(2.f, 0.f); }
	if (On && On->GetSound() && !On->IsPlaying()) { On->FadeIn(2.f, 0.35f); }
}

int32 ADayNightDirector::GetDay() const
{
	const ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	return Eco ? Eco->GetDay() : 1;
}

float ADayNightDirector::GetMaxBaseHealth() const
{
	const ULunarEconomySubsystem* Eco = GetWorld() ? GetWorld()->GetSubsystem<ULunarEconomySubsystem>() : nullptr;
	return BaseMaxHealth + (Eco ? static_cast<float>(Eco->GetEffectSum(ELunarUpgradeEffect::BaseHealth)) : 0.f);
}

int32 ADayNightDirector::GetEnemiesAlive() const
{
	int32 N = 0;
	for (TActorIterator<AEnemyUnit> It(GetWorld()); It; ++It) { ++N; }
	return N;
}

void ADayNightDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	if (BaseHealth < 0.f) { BaseHealth = GetMaxBaseHealth(); TimeLeft = DayLength; }
	BaseHealth = FMath::Min(BaseHealth, GetMaxBaseHealth());

	SyncTurrets(*Eco);
	UpdateSun(DeltaSeconds);

	TimeLeft -= DeltaSeconds;
	if (bNight)
	{
		SpawnTimer -= DeltaSeconds;
		if (SpawnLeft > 0 && SpawnTimer <= 0.f) { SpawnEnemy(); --SpawnLeft; SpawnTimer = SpawnInterval; }
		if (TimeLeft <= 0.f) { Dawn(true); }
	}
	else if (TimeLeft <= 0.f)
	{
		StartNight();
	}
}

void ADayNightDirector::StartNight()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	bNight = true;
	SetMusic(true);
	TimeLeft = NightLength;
	SpawnLeft = LunarWaves::WaveCount(Eco->GetDay());
	SpawnInterval = NightLength * 0.6f / FMath::Max(1, SpawnLeft);
	SpawnTimer = 2.f;
	const FText Msg = FText::FromString(FString::Printf(TEXT("Nastala noc %d! Nep\u0159\u00e1tel\u00e9 \u00fato\u010d\u00ed na z\u00e1kladnu. St\u0159\u00edlej prav\u00fdm tla\u010d\u00edtkem, v\u011b\u017ee postav\u00ed\u0161 v obchod\u011b (OBRANA)."), Eco->GetDay()));
	Eco->ShowMessage(Msg, 8.f);
	LunarAudio::Play2D(this, TEXT("SFX_Night"));
	UE_LOG(LogTemp, Display, TEXT("Lunar: night %d started, %d enemies"), Eco->GetDay(), SpawnLeft);
	OnNightStarted(Eco->GetDay(), Msg);
}

void ADayNightDirector::StartDay()
{
	Dawn(true);
}

void ADayNightDirector::Dawn(bool bHeld)
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	for (TActorIterator<AEnemyUnit> It(GetWorld()); It; ++It) { It->Destroy(); } // leftovers retreat at dawn
	bNight = false;
	SetMusic(false);
	SpawnLeft = 0;
	TimeLeft = DayLength;
	BaseHealth = GetMaxBaseHealth(); // ponytail: free repair at dawn
	const int32 Day = Eco->GetDay();
	FString Text;
	if (bHeld)
	{
		const double Bonus = DawnBonusPerDay * Day;
		Eco->AddCredits(Bonus);
		Eco->SetDay(Day + 1);
		Text = FString::Printf(TEXT("\u00dasvit! Z\u00e1kladna vydr\u017eela, odm\u011bna %.0f kredit\u016f."), Bonus);
	}
	else
	{
		Eco->AddCredits(-0.25 * Eco->GetCredits());
		Text = TEXT("Z\u00e1kladna padla! P\u0159i\u0161el jsi o \u010dtvrtinu kredit\u016f. Zkus to znovu.");
	}
	Eco->ShowMessage(FText::FromString(Text), 8.f);
	LunarAudio::Play2D(this, TEXT("SFX_Event"));
	UE_LOG(LogTemp, Display, TEXT("Lunar: dawn after day %d, base held: %d"), Day, bHeld);
	OnDawn(Day, bHeld);
}

void ADayNightDirector::DamageBase(float Amount)
{
	BaseHealth -= Amount;
	UE_LOG(LogTemp, Display, TEXT("Lunar: base hit, %.0f left"), BaseHealth);
	OnBaseHit(BaseHealth);
	if (BaseHealth <= 0.f && bNight) { Dawn(false); }
}

void ADayNightDirector::SpawnEnemy()
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const int32 Day = Eco ? Eco->GetDay() : 1;
	// From the open west half of the arena, so the walls of the dust zones are never crossed. ponytail: straight-line walk, no pathfinding.
	FVector P = LunarArena::Floor;
	if (FMath::RandBool()) { P += FVector(FMath::FRandRange(-6500.f, -5000.f), FMath::FRandRange(-6000.f, 6000.f), 0.f); }
	else { P += FVector(FMath::FRandRange(-5000.f, 800.f), FMath::RandBool() ? FMath::FRandRange(5000.f, 8000.f) : FMath::FRandRange(-8000.f, -5000.f), 0.f); }
	P.Z += 45.f;
	if (AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator))
	{
		E->Init(this, LunarArena::Base, LunarWaves::EnemyHealth(Day), LunarWaves::EnemySpeed(Day), 4.0 + Day);
	}
}

void ADayNightDirector::SyncTurrets(ULunarEconomySubsystem& Eco)
{
	// Fixed pads around the base. ponytail: placed by hand in code; a Blueprint level can move them later.
	static const FVector Pads[] = { FVector(900, 700, 0), FVector(900, -700, 0), FVector(0, 1700, 0), FVector(0, -1700, 0) };
	const int32 Wanted = FMath::Min(FMath::FloorToInt(static_cast<float>(Eco.GetEffectSum(ELunarUpgradeEffect::TurretCount))), static_cast<int32>(UE_ARRAY_COUNT(Pads)));
	Turrets.SetNum(UE_ARRAY_COUNT(Pads));
	for (int32 i = 0; i < Wanted; ++i)
	{
		if (!Turrets[i].IsValid())
		{
			Turrets[i] = GetWorld()->SpawnActor<ATurret>(LunarArena::Base + Pads[i] + FVector(0, 0, 30), FRotator::ZeroRotator);
			UE_LOG(LogTemp, Display, TEXT("Lunar: turret %d built"), i + 1);
		}
	}
}

void ADayNightDirector::UpdateSun(float DeltaSeconds)
{
	if (!Sun.IsValid())
	{
		SunSearch -= DeltaSeconds;
		if (SunSearch > 0.f) { return; }
		SunSearch = 3.f; // the level streams in, so look again every few seconds
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			Sun = *It;
			SunIntensity = It->GetLightComponent()->Intensity;
			break;
		}
		if (!Sun.IsValid()) { return; }
	}
	SunScale = FMath::FInterpConstantTo(SunScale, bNight ? NightLightScale : 1.f, DeltaSeconds, 0.3f);
	Sun->GetLightComponent()->SetIntensity(SunIntensity * SunScale);
}

// Console: lunar.night, lunar.day
static void WithDirector(UWorld* W, TFunctionRef<void(ADayNightDirector&)> Fn)
{
	if (!W) { return; }
	for (TActorIterator<ADayNightDirector> It(W); It; ++It) { Fn(**It); return; }
}

static FAutoConsoleCommandWithWorld CmdNight(TEXT("lunar.night"), TEXT("lunar.night - start the night now"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { WithDirector(W, [](ADayNightDirector& D) { D.StartNight(); }); }));

static FAutoConsoleCommandWithWorld CmdDay(TEXT("lunar.day"), TEXT("lunar.day - end the night now (dawn)"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { WithDirector(W, [](ADayNightDirector& D) { D.StartDay(); }); }));