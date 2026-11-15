#include "Lunar/LunarHorde.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/EnemyUnit.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"

ALunarHorde::ALunarHorde() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }
ALunarHorde* ALunarHorde::Get(const UWorld* W) { return W && TActorIterator<ALunarHorde>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarHorde>(const_cast<UWorld*>(W)) : nullptr; }

void ALunarHorde::Tick(float Dt)
{
	Super::Tick(Dt);
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (!DN) { return; }
	if (DN->IsNight() && NightDay != DN->GetDay()) { NightDay = DN->GetDay(); StartIn = DN->GetDay() >= 3 ? FMath::FRandRange(60.f, 200.f) : -1.f; }
	if (StartIn > 0.f && (StartIn -= Dt) <= 0.f)
	{
		StartIn = -1.f;
		if (DN->IsNight() && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("horda"))) { Start(); }
	}
	if (Alive > 0) // zvuk pochodu: dusot (kroky v prachu) v rytmu z náhodných pochodujících, občas cvakání krunýřů a hluboké dunění
	{
		MarchT -= Dt; RumbleT -= Dt;
		if (MarchT <= 0.f || RumbleT <= 0.f)
		{
			TArray<AEnemyUnit*> M;
			for (AEnemyUnit* E : TActorRange<AEnemyUnit>(GetWorld())) { if (E->bMarch && !E->IsDead()) { M.Add(E); } }
			if (M.Num() == 0) { Alive = 0; }
			else if (MarchT <= 0.f)
			{
				MarchT = 0.42f;   // pochodový krok
				const FVector At = M[FMath::RandRange(0, M.Num() - 1)]->GetActorLocation();
				LunarAudio::PlayAt(this, FMath::RandBool() ? TEXT("SFX_Step_Dust_1") : TEXT("SFX_Amb_Steps"), At, 1.f, 6500.f, FMath::FRandRange(0.45f, 0.6f));
				if (FMath::FRand() < 0.3f) { LunarAudio::PlayAt(this, TEXT("SFX_Chitin"), M[FMath::RandRange(0, M.Num() - 1)]->GetActorLocation(), 0.7f, 5000.f, FMath::FRandRange(0.6f, 0.9f)); }
			}
			if (RumbleT <= 0.f && M.Num() > 0) { RumbleT = FMath::FRandRange(5.f, 9.f); LunarAudio::PlayAt(this, TEXT("SFX_Leviathan"), M[M.Num() / 2]->GetActorLocation(), 0.5f, 9000.f, 0.28f); }
		}
	}
}

void ALunarHorde::Start(bool bNear)
{
	ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	if (!Pl || !DN) { return; }
	const float A = FMath::FRandRange(0.f, 2.f * PI);
	Dir = FVector(FMath::Cos(A), FMath::Sin(A), 0.f); Side = FVector(-Dir.Y, Dir.X, 0.f);
	Off = FMath::FRandRange(6000.f, 8500.f) * (FMath::RandBool() ? 1.f : -1.f); const float Far = bNear ? 6000.f : 30000.f;
	auto Surf = [&](const FVector& Flat) { return Pl->SurfacePoint(Pl->PoleTop() + Flat - Pl->Center()); };
	const FVector Start = Pl->PoleTop() - Dir * Far + Side * Off, End = Pl->PoleTop() + Dir * 32000.f + Side * Off;
	const int32 N = 18;
	Alive = N; Killed = 0;
	for (int32 I = 0; I < N; ++I) // řada: v čele, uprostřed a vzadu světluška, mezi nimi pavouci po dvou
	{
		const bool bLantern = I == 0 || I == N / 2 || I == N - 1;
		const FVector Lat = Side * (bLantern ? 0.f : (I % 2 ? 1.f : -1.f) * FMath::FRandRange(120.f, 260.f));
		const FVector P = Surf(Start - Pl->PoleTop() - Dir * (I * 420.f) + Lat);
		if (AEnemyUnit* E = GetWorld()->SpawnActor<AEnemyUnit>(P, FRotator::ZeroRotator))
		{
			E->Init(DN, Pl->PoleTop(), bLantern ? 90.f : 60.f, bLantern ? 115.f : 125.f, 6.0);
			E->InitSpider(Pl, bLantern ? ESpiderKind::Lantern : ESpiderKind::Spider);
			E->bMarch = true; E->MarchTo = Surf(End - Pl->PoleTop() + Lat);
		}
	}
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.8f, 0.3f);   // hluboké dunění země
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>())
	{
		Eco->ShowMessage(FText::FromString(TEXT("Země se chvěje. Od obzoru se blíží řada světel a za nimi desítky nohou. HORDA. Zalez do úkrytu a nedýchej.")), 9.f);
	}
	UE_LOG(LogTemp, Display, TEXT("Lunar: horde start dir=(%.2f,%.2f) off=%.0f"), Dir.X, Dir.Y, Off);
}

void ALunarHorde::NoteKill()
{
	if (Alive <= 0) { return; }
	++Killed;
	if (Killed < Alive) { return; }
	Alive = 0;
	ALunarHUD::Achieve(11);
	if (ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>()) { Eco->ShowMessage(FText::FromString(TEXT("Poslední pavouk z hordy padl. Plání je ticho. Pochod skončil.")), 6.f); }
}

static FAutoConsoleCommandWithWorldAndArgs GHordeCmd(TEXT("lunar.horde"), TEXT("lunar.horde [near] - horda pavouku"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ALunarHorde* H = ALunarHorde::Get(W)) { H->Start(A.Num() > 0); } }));

// lunar.hordetest: noc, horda blízko, hráč na kraji plošiny se dívá na řadu, snímky a počet pavouků
static FAutoConsoleCommandWithWorld GHordeTest(TEXT("lunar.hordetest"), TEXT("Spider horde test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarHorde* Ho = ALunarHorde::Get(W);
			ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
			APlayerController* PC = W->GetFirstPlayerController();
			AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
			if (!Ho || !Pl || !Me) { return; }
			auto Count = [&]() { int32 C = 0, L = 0, Hn = 0; for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (E->bMarch) { ++C; L += E->GetKind() == ESpiderKind::Lantern ? 1 : 0; Hn += E->IsHunting() ? 1 : 0; } } UE_LOG(LogTemp, Display, TEXT("Lunar: hordetest marchers=%d lanterns=%d hunting=%d"), C, L, Hn); };
			if (N == 2) { GEngine->Exec(W, TEXT("lunar.night")); Ho->Start(true); }
			if (N == 3) // hráč 14 m stranou od místa, kudy řada půjde, dívá se proti ní (Měsíc je malý: všechno na povrchu koule)
			{
				auto Surf = [&](const FVector& Flat) { return Pl->SurfacePoint(Pl->PoleTop() + Flat - Pl->Center()); };
				const float Sg = Ho->Off > 0.f ? 1.f : -1.f;
				const FVector At = Surf(-Ho->Dir * 3000.f + Ho->Side * (Ho->Off - Sg * 1400.f)), Tgt = Surf(-Ho->Dir * 5500.f + Ho->Side * Ho->Off);
				const FVector Up = (At - Pl->Center()).GetSafeNormal();
				FVector Look = Tgt - At; Look -= Up * FVector::DotProduct(Look, Up); Look.Normalize();
				Me->SetActorLocation(At + Up * 130.f, false, nullptr, ETeleportType::TeleportPhysics); Me->GetCharacterMovement()->StopMovementImmediately();
				Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Look, Up).Rotator()); Me->PlanetLookDown(2.f);
			}
			if (N >= 3) { for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (!E->bMarch) { E->Destroy(); } } } // jen horda, ať snímek nezakryjí skokani
			if (N == 5 || N == 11 || N == 19) // Měsíc je malý (obzor ~20 m): postavit hráče 12 m bokem od lucerny uprostřed řady, dívat se na ni
			{
				AEnemyUnit* Mid = nullptr; int32 Li = 0;
				for (AEnemyUnit* E : TActorRange<AEnemyUnit>(W)) { if (E->bMarch && E->GetKind() == ESpiderKind::Lantern && Li++ <= 1) { Mid = E; } }
				if (Mid)
				{
					const FVector T = Mid->GetActorLocation(), Tu = (T - Pl->Center()).GetSafeNormal();
					FVector Sd = FVector::CrossProduct(Tu, Mid->GetActorForwardVector()).GetSafeNormal();
					const FVector At = Pl->SurfacePoint(T + Sd * 1200.f - Pl->Center());
					const FVector Up = (At - Pl->Center()).GetSafeNormal();
					FVector Look = T - At; Look -= Up * FVector::DotProduct(Look, Up); Look.Normalize();
					Me->SetActorLocation(At + Up * 130.f, false, nullptr, ETeleportType::TeleportPhysics); Me->GetCharacterMovement()->StopMovementImmediately();
					Me->SetActorRotation(FRotationMatrix::MakeFromXZ(Look, Up).Rotator()); Me->PlanetLookDown(6.f);
				}
			}
			if (N == 6 || N == 12 || N == 20) { Count(); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/horde_%02d.png"), N), true, false); }
			if (N == 22) { GEngine->Exec(W, TEXT("quit")); W->GetTimerManager().ClearTimer(H1); }
		}), 1.f, true);
	}));
