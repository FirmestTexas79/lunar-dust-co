#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarLeviathan.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"

bool ADayNightDirector::bEclipse = false;
#include "Lunar/LunarTower.h"
#include "Lunar/LunarNest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarPlanet.h"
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
	// music_main = hlavní téma přes den (ElevenLabs, 3 min smyčka); music_night = temný ambient v noci (ElevenLabs, 7. 11. 2026).
	const TCHAR* Names[] = { TEXT("music_main"), TEXT("music_night") };
	UAudioComponent* Comps[] = { MusicDay, MusicNight };
	for (int32 i = 0; i < 2; ++i)
	{
		if (USoundWave* W = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Names[i], Names[i]))) { W->bLooping = true; Comps[i]->SetSound(W); }
	}
	LunarAudio::Track(MusicDay, 1.f, 0); LunarAudio::Track(MusicNight, 1.f, 0); // hlasitost hudby z nastavení
	SetMusic(false);
}

void ADayNightDirector::SetMusic(bool bNightTrack)
{
	const ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (Eco && Eco->IsMenuOpen()) { return; } // v hlavním menu hraje vlastní hudba menu (HUD); hra pustí svoji po výběru pozice
	UAudioComponent* On = bNightTrack ? MusicNight : MusicDay;
	UAudioComponent* Off = bNightTrack ? MusicDay : MusicNight;
	if (Off && Off->IsPlaying()) { Off->FadeOut(2.f, 0.f); }
	if (On && On->GetSound() && !On->IsPlaying()) { On->FadeIn(2.f, 0.35f); }
}

void ADayNightDirector::DuckMusic(bool bDuck)
{
	for (UAudioComponent* M : { MusicDay, MusicNight }) { if (M) { M->AdjustVolume(1.5f, bDuck ? 0.03f : 1.f); } }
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

	if (!Eco->IsMenuOpen() && MusicDay && MusicNight && !MusicDay->IsPlaying() && !MusicNight->IsPlaying()) { SetMusic(bNight); } // po hlavním menu
	SyncTurrets(*Eco);
	UpdateSun(DeltaSeconds);

	TimeLeft -= DeltaSeconds;
	ReportLeft -= DeltaSeconds;
	if (bNight)
	{
		SpawnTimer -= DeltaSeconds;
		if (SpawnLeft > 0 && SpawnTimer <= 0.f) { SpawnEnemy(); --SpawnLeft; SpawnTimer = SpawnInterval; }
		if (TimeLeft <= 0.f) { Dawn(true); }
	}
	else if (bTwilight)
	{
		if (TimeLeft <= 0.f) { StartNight(); }
	}
	else if (TimeLeft <= 0.f)
	{
		if (Eco->bPlanetTools) { StartTwilight(); } else { StartNight(); } // na Měsíci nejdřív soumrak se sirénou
	}
}

void ADayNightDirector::StartNight()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco) { return; }
	if (Eco->bPlanetTools && Lairs.Num() == 0) { PickLairs(); } // lunar.night bez soumraku
	if (!bTwilight) { Night = FNightReport(); }
	bTwilight = false;
	bNight = true;
	SetMusic(true);
	TimeLeft = NightLength;
	SpawnLeft = LunarWaves::WaveCount(Eco->GetDay()) + LairBonus; // větší hnízda pošlou víc pavouků
	SpawnInterval = NightLength * 0.6f / FMath::Max(1, SpawnLeft);
	SpawnTimer = 2.f;
	const FText Msg = FText::FromString(Eco->bPlanetTools ? FString::Printf(TEXT("Noc %d! Pavouci jdou po prachu: kontejnery, sklad, roboti i základna. Věže stav v Tab (Stavět), střílej pravým tlačítkem."), Eco->GetDay()) : FString::Printf(TEXT("Nastala noc %d! Nep\u0159\u00e1tel\u00e9 \u00fato\u010d\u00ed na z\u00e1kladnu. St\u0159\u00edlej prav\u00fdm tla\u010d\u00edtkem, v\u011b\u017ee postav\u00ed\u0161 v obchod\u011b (OBRANA)."), Eco->GetDay()));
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
	for (TActorIterator<AEnemyUnit> It(GetWorld()); It; ++It)
	{
		if (Eco->bPlanetTools) { It->Retreat(); } // pavouci se stáhnou do doupat (snědený prach si odnesou)
		else { It->Destroy(); }
	}
	const bool bWasDark = bNight || bTwilight;
	bNight = false; bTwilight = false;
	SetMusic(false);
	SpawnLeft = 0;
	TimeLeft = DayLength;
	const int32 Day = Eco->GetDay();
	// opravy: základna podle ztracené integrity, věže podle poškození
	double Repair = FMath::Max(0.0, static_cast<double>(GetMaxBaseHealth() - BaseHealth)) * RepairPerHP * Day;
	for (ALunarTower* T : TActorRange<ALunarTower>(GetWorld())) { if (!T->IsGhost()) { Repair += T->RepairCost(); T->Repair(); } }
	BaseHealth = GetMaxBaseHealth();
	Repair = FMath::Min(Repair, FMath::Max(Eco->GetCredits(), 0.0));
	Eco->AddCredits(-Repair);
	Report = Night;
	Report.Day = Day; Report.bHeld = bHeld; Report.Repair = Repair;
	FString Text;
	if (bHeld)
	{
		Report.Bonus = DawnBonusPerDay * Day;
		Eco->AddCredits(Report.Bonus);
		Eco->SetDay(Day + 1);
		Text = FString::Printf(TEXT("Úsvit! Základna vydržela, odměna %.0f kreditů."), Report.Bonus);
	}
	else { Text = TEXT("Základna padla! Pavouci ji vyžrali, žádná odměna a oprava stojí kredity. Postav víc věží a doplň munici."); }
	if (Repair >= 1.0) { Text += FString::Printf(TEXT("  Opravy: -%.0f kr."), Repair); }
	if (bWasDark && Eco->bPlanetTools) { const FString G = ALunarNest::DawnGrowth(GetWorld(), Day); if (!G.IsEmpty()) { Text += TEXT("  ") + G; } } // hnízda rostou a rozpínají se
	Night = FNightReport();
	Lairs.Reset();
	if (bWasDark && Eco->bPlanetTools) { ReportLeft = 14.f; }
	Eco->ShowMessage(FText::FromString(Text), 8.f);
	LunarAudio::Play2D(this, TEXT("SFX_Event"));
	UE_LOG(LogTemp, Display, TEXT("Lunar: dawn after day %d, base held: %d, kills %d, chitin %d, eaten %.1f kg, stunned %d, repair %.0f"), Day, bHeld, Report.Kills, Report.Chitin, Report.Eaten, Report.Stunned, Repair);
	OnDawn(Day, bHeld);
	OnDawnReport(Day, Report.Kills, Report.Chitin, static_cast<float>(Report.Eaten), Report.Stunned, static_cast<float>(Repair), bHeld);
}

void ADayNightDirector::StartTwilight()
{
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!Eco || bNight) { return; }
	bTwilight = true;
	TimeLeft = TwilightLength;
	Night = FNightReport();
	PickLairs();
	SetMusic(true);
	UE_LOG(LogTemp, Display, TEXT("Lunar: twilight %d, lairs %d"), Eco->GetDay(), Lairs.Num());
	OnTwilight(Eco->GetDay(), Lairs.Num());
}

void ADayNightDirector::OnTwilight_Implementation(int32 Day, int32 NumLairs)
{
	SoundSiren();
	ShowLairBeacons(true);
}

void ADayNightDirector::OnDawnReport_Implementation(int32 Day, int32 Kills, int32 Chitin, float DustEaten, int32 RobotsStunned, float RepairCost, bool bBaseHeld)
{
	ShowLairBeacons(false);
}

void ADayNightDirector::PlaySfx(FName Sound, float Volume) { LunarAudio::Play2D(this, *Sound.ToString(), Volume); }

void ADayNightDirector::SoundSiren()
{
	LunarAudio::Play2D(this, TEXT("SFX_Siren"), 0.8f);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->ShowMessage(FText::FromString(FString::Printf(TEXT("Soumrak! Za %.0f s vylezou pavouci (%d %s, červeně na kompasu). Doplň munici do skladu a věží."), TwilightLength, Lairs.Num(), Lairs.Num() == 1 ? TEXT("doupě") : TEXT("doupata"))), 8.f);
	}
}

// doupata: 1-3 směry kolem základny 60-80 m od ní (od 3. a 6. noci víc), aspoň 70° od sebe
void ADayNightDirector::PickLairs()
{
	Lairs.Reset();
	ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Pl) { return; }
	const int32 Day = GetDay(), N = 1 + (Day >= 3 ? 1 : 0) + (Day >= 6 ? 1 : 0);
	LairBonus = 0;
	for (ALunarNest* Ne : ALunarNest::AttackNests(GetWorld(), N)) { Lairs.Add(Ne->Center()); LairBonus += Ne->Tier; } // útočí hnízda nejblíž našim stavbám
	if (Lairs.Num() > 0) { return; }
	TArray<double> Angles;
	for (int32 Try = 0; Try < 60 && Angles.Num() < N; ++Try)
	{
		const double A = FMath::FRandRange(0.0, 2.0 * PI);
		bool bOk = true;
		for (double B : Angles) { bOk &= FMath::Abs(FMath::UnwindRadians(A - B)) > FMath::DegreesToRadians(70.0); }
		if (bOk) { Angles.Add(A); }
	}
	for (double A : Angles)
	{
		const double Th = FMath::FRandRange(6500.0, 8000.0) / Pl->Radius;
		Lairs.Add(Pl->SurfacePoint(FVector(FMath::Sin(Th) * FMath::Cos(A), FMath::Sin(Th) * FMath::Sin(A), FMath::Cos(Th))));
	}
}

void ADayNightDirector::ShowLairBeacons(bool bOn)
{
	for (UStaticMeshComponent* B : Beacons) { if (B) { B->DestroyComponent(); } }
	Beacons.Reset();
	ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!bOn || !Pl) { return; }
	for (const FVector& L : Lairs) // svítící červený sloup 25 m vysoký + kotouč na zemi
	{
		const FVector Up = (L - Pl->Center()).GetSafeNormal();
		for (int32 K = 0; K < 2; ++K)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
			M->SetupAttachment(RootComponent);
			M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
			M->RegisterComponent();
			M->SetWorldLocationAndRotation(L + Up * (K == 0 ? 1250.0 : 4.0), FRotationMatrix::MakeFromZ(Up).Rotator());
			M->SetWorldScale3D(K == 0 ? FVector(0.3f, 0.3f, 25.f) : FVector(5.f, 5.f, 0.03f));
			LunarVisual::Tint(M, FLinearColor(1.f, 0.08f, 0.05f), K == 0 ? 6.f : 2.f);
			Beacons.Add(M);
		}
	}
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
	// Out of the east/south of the base (the world edge is just behind it). ponytail: straight-line walk, no pathfinding.
	if (ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr; Pl && Eco && Eco->bPlanetTools)
	{
		// kulatý Měsíc: pavouk vyleze 60-80 m od základny (za plošinou) z náhodného směru a jde po povrchu k ní
		FVector D;
		if (Lairs.Num() > 0) // z doupěte (náhodně kolem něj do 6 m)
		{
			const FVector Lu = (Lairs[FMath::RandRange(0, Lairs.Num() - 1)] - Pl->Center()).GetSafeNormal();
			const FVector Tx = FVector::CrossProduct(Lu, FVector::ForwardVector).GetSafeNormal(), Ty = FVector::CrossProduct(Lu, Tx);
			D = (Lu + (Tx * FMath::FRandRange(-1.0, 1.0) + Ty * FMath::FRandRange(-1.0, 1.0)) * (600.0 / Pl->Radius)).GetSafeNormal();
			const FVector Pole = (Pl->PoleTop() - Pl->Center()).GetSafeNormal();
			const double Th = FMath::Acos(FMath::Clamp(FVector::DotProduct(D, Pole), -1.0, 1.0)), Max = FMath::FRandRange(5200.0, 6800.0) / Pl->Radius;
			if (Th > Max) // doupě je daleko: vyleze na cestě od něj k základně, aby do rána došel
			{
				const FVector Side = (D - Pole * FVector::DotProduct(D, Pole)).GetSafeNormal();
				D = (Pole * FMath::Cos(Max) + Side * FMath::Sin(Max)).GetSafeNormal();
			}
		}
		else
		{
			const double A = FMath::FRandRange(0.0, 2.0 * PI), Th = FMath::FRandRange(6000.0, 8000.0) / Pl->Radius;
			D = FVector(FMath::Sin(Th) * FMath::Cos(A), FMath::Sin(Th) * FMath::Sin(A), FMath::Cos(Th));
		}
		if (FMath::FRand() < 0.75f) // většinou od přední strany základny (+Y, kde jsou dveře a plošina), ne zezadu od doupat
		{
			const FVector Pole = (Pl->PoleTop() - Pl->Center()).GetSafeNormal();
			const double Th = FMath::Acos(FMath::Clamp(FVector::DotProduct(D, Pole), -1.0, 1.0)), Az = FMath::DegreesToRadians(90.0 + FMath::FRandRange(-55.0, 55.0));
			const FVector Ax = (FVector::ForwardVector - Pole * Pole.X).GetSafeNormal(), Ay = FVector::CrossProduct(Pole, Ax);
			D = (Pole * FMath::Cos(Th) + (Ax * FMath::Cos(Az) + Ay * FMath::Sin(Az)) * FMath::Sin(Th)).GetSafeNormal();
		}
		if (AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(Pl->Center() + D * Pl->Radius, FRotator::ZeroRotator))
		{
			const bool bJumper = Day >= 2 && FMath::FRand() < FMath::Min(0.12f + 0.04f * Day, 0.35f); // od druhé noci i skákači
			E->Init(this, Pl->PoleTop(), bJumper ? LunarBalance::Jumper : LunarWaves::EnemyHealth(Day), LunarWaves::EnemySpeed(Day) * (bJumper ? 2.6f : 1.f), (bJumper ? 2.0 : 4.0) + Day);
			E->InitSpider(Pl, bJumper ? ESpiderKind::Jumper : ESpiderKind::Spider);
		}
		return;
	}
	FVector P = LunarArena::Base + FVector(FMath::FRandRange(3500.f, 5500.f), FMath::FRandRange(-2500.f, 2500.f), 0.f);
	P.Z += 45.f;
	if (AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator))
	{
		E->Init(this, LunarArena::Base, LunarWaves::EnemyHealth(Day), LunarWaves::EnemySpeed(Day), 4.0 + Day);
	}
}

void ADayNightDirector::SyncTurrets(ULunarEconomySubsystem& Eco)
{
	if (Eco.bPlanetTools) { return; } // věže stojí na podložkách ploché arény; na Měsíci se brání hráč (PMB, pálka)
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
	SunScale = FMath::FInterpConstantTo(SunScale, (bNight || bTwilight) ? NightLightScale : 1.f, DeltaSeconds, 0.3f); // soumrak už stmívá
	Sun->GetLightComponent()->SetIntensity(SunIntensity * SunScale * 0.55f * ALunarLeviathan::SunShade);
	static UMaterialParameterCollection* Mpc = [] { UMaterialParameterCollection* O = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Lunar.MPC_Lunar")); if (O) { O->AddToRoot(); } return O; }();   // kořen: jinak ho GC uklidí a statický ukazatel visí
	NightGlow = FMath::FInterpConstantTo(NightGlow, bNight ? 1.f : 0.f, DeltaSeconds, 0.2f);   // svítící noční prach (Tools/add_night_glow.py)
	if (Mpc) { UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), Mpc, TEXT("NightGlow"), NightGlow); }   // styl QD: i den je tlumený, světlo dělají lampy   // leviatan přeletí před Sluncem
}

// Console: lunar.night, lunar.day
static void WithDirector(UWorld* W, TFunctionRef<void(ADayNightDirector&)> Fn)
{
	if (!W) { return; }
	for (TActorIterator<ADayNightDirector> It(W); It; ++It) { Fn(**It); return; }
}

static FAutoConsoleCommandWithWorld CmdNight(TEXT("lunar.night"), TEXT("lunar.night - start the night now"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { WithDirector(W, [](ADayNightDirector& D) { D.StartNight(); }); }));

static FAutoConsoleCommandWithWorld CmdTwilight(TEXT("lunar.twilight"), TEXT("lunar.twilight - start the twilight (siren) now"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { WithDirector(W, [](ADayNightDirector& D) { D.StartTwilight(); }); }));

static FAutoConsoleCommandWithWorld CmdDay(TEXT("lunar.day"), TEXT("lunar.day - end the night now (dawn)"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { WithDirector(W, [](ADayNightDirector& D) { D.StartDay(); }); }));