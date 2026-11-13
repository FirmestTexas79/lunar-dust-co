#include "Lunar/LunarDread.h"
#include "Lunar/LunarFear.h"
#include "Lunar/LunarStation.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarHUD.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "TimerManager.h"

ALunarDread::ALunarDread()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarDread* ALunarDread::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarDread>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarDread>(const_cast<UWorld*>(W)) : nullptr;
}

const TCHAR* ALunarDread::PhaseName() const
{
	return Relax > 0.f ? TEXT("ODDECH") : Tension >= 0.75f ? TEXT("VRCHOL") : Tension >= 0.3f ? TEXT("NAPĚTÍ") : TEXT("KLID");
}

bool ALunarDread::Ask(const UWorld* W, EDread Kind, const TCHAR* What)
{
	ALunarDread* D = Get(W);
	if (!D) { return true; }
	if (Kind == EDread::Minor)
	{
		if (D->Relax > 0.f || D->MinorCool > 0.f || D->Tension < 0.3f) { return false; }
		D->MinorCool = FMath::FRandRange(35.f, 70.f); D->Tension = FMath::Max(0.f, D->Tension - 0.1f); ++D->Minors;
	}
	else
	{
		if (D->Relax > 0.f || D->Tension < 0.75f || D->Majors >= D->MajorCap) { return false; }
		++D->Majors; D->Relax = FMath::FRandRange(120.f, 200.f); D->Tension = 0.1f; D->MinorCool = 60.f;
		ALunarFear::OnMajor(W);   // svítilna na chvíli zhasne
	}
	D->Last = What;
	UE_LOG(LogTemp, Display, TEXT("Lunar: dread %s %s (major %d/%d)"), Kind == EDread::Major ? TEXT("MAJOR") : TEXT("minor"), What, D->Majors, D->MajorCap);
	return true;
}

void ALunarDread::Tick(float Dt)
{
	Super::Tick(Dt);
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	if (!DN || !Eco || Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; }
	Relax = FMath::Max(0.f, Relax - Dt); MinorCool = FMath::Max(0.f, MinorCool - Dt);
	const int32 Day = DN->GetDay();
	if (!DN->IsDark()) { Tension = FMath::Max(0.f, Tension - Dt / 30.f); return; }
	if (NightDay != Day) // nová noc: kolik velkých věcí smí přijít
	{
		NightDay = Day; Majors = 0; Minors = 0; Relax = 25.f;   // první půlminutu po setmění klid
		MajorCap = Day < 3 ? 0 : Day < 6 ? 1 + (FMath::FRand() < 0.5f ? 1 : 0) : 2 + (FMath::FRand() < 0.4f ? 1 : 0);
	}
	if (Relax > 0.f) { return; }
	float Rate = 1.f / 200.f;                                       // z nuly na vrchol asi za 2,5 minuty v klidu uvnitř
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (const AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr)
	{
		const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
		if (Pl && !Pl->IsInBase(Me->GetActorLocation())) { Rate *= 1.8f; }
		if (ALunarStation::BaseDoorOpen(GetWorld())) { Rate *= 1.4f; }
		if (Me->O2 < 30.f) { Rate *= 1.3f; }
		if (!Me->bFlash) { Rate *= 1.15f; }                          // ve tmě bez baterky
		if (Eco->GlowKg > 0.01) { Rate *= 1.25f; }                   // svítící prach v nádrži: je tě vidět
	}
	if (Majors >= MajorCap && Tension >= 0.74f) { Rate = 0.f; }      // velké věci došly: drží se těsně pod vrcholem, jen drobnosti
	Tension = FMath::Min(1.f, Tension + Rate * Dt);
}

void ALunarDread::Draw(ALunarHUD* H)
{
	UCanvas* C = H ? H->GetCv() : nullptr;
	if (!bDebug || !C) { return; }
	const float S = C->SizeY / 720.f, X = C->SizeX - 300.f * S, Y = 400.f * S;
	H->DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X, Y, 280.f * S, 92.f * S);
	H->DrawText(FString::Printf(TEXT("REŽIE: %s  %.0f %%"), PhaseName(), Tension * 100.f), FLinearColor(1.f, 0.62f, 0.16f), X + 8.f * S, Y + 6.f * S, ALunarHUD::TermFont(), 0.5f * S);
	H->DrawRect(FLinearColor(0.2f, 0.15f, 0.1f), X + 8.f * S, Y + 34.f * S, 264.f * S, 8.f * S);
	H->DrawRect(Tension >= 0.75f ? FLinearColor(1.f, 0.2f, 0.1f) : FLinearColor(1.f, 0.62f, 0.16f), X + 8.f * S, Y + 34.f * S, 264.f * Tension * S, 8.f * S);
	H->DrawRect(FLinearColor::White, X + (8.f + 264.f * 0.3f) * S, Y + 32.f * S, S, 12.f * S); H->DrawRect(FLinearColor::White, X + (8.f + 264.f * 0.75f) * S, Y + 32.f * S, S, 12.f * S);
	H->DrawText(FString::Printf(TEXT("velké %d/%d  drobné %d  oddech %.0f s"), Majors, MajorCap, Minors, Relax), FLinearColor(0.95f, 0.86f, 0.62f), X + 8.f * S, Y + 48.f * S, ALunarHUD::TermFont(), 0.42f * S);
	H->DrawText(TEXT("naposledy: ") + Last, FLinearColor(0.95f, 0.86f, 0.62f), X + 8.f * S, Y + 68.f * S, ALunarHUD::TermFont(), 0.42f * S);
}

static FAutoConsoleCommandWithWorldAndArgs GDreadCmd(TEXT("lunar.dread"), TEXT("lunar.dread - ladicí panel režie hororu; lunar.dread peak - napětí na vrchol"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarDread* D = ALunarDread::Get(W);
		if (!D) { return; }
		if (A.Contains(TEXT("peak"))) { D->Tension = 1.f; D->Relax = 0.f; D->MajorCap = FMath::Max(D->MajorCap, D->Majors + 1); D->bDebug = true; }
		else { D->bDebug = !D->bDebug; }
	}));

// lunar.dreadtest: noc, napětí na vrchol, 40 s sleduje, co režie pustí (log „dread“), pak konec
static FAutoConsoleCommandWithWorld GDreadTest(TEXT("lunar.dreadtest"), TEXT("Horror director test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.night")); }
			if (N == 3) { GEngine->Exec(W, TEXT("lunar.dread peak")); }
			if (N == 30 || N % 10 == 0) { if (ALunarDread* D = ALunarDread::Get(W)) { UE_LOG(LogTemp, Display, TEXT("Lunar: dreadtest t=%d %s %.2f major %d/%d minor %d last=%s"), N, D->PhaseName(), D->Tension, D->Majors, D->MajorCap, D->Minors, *D->Last); } }
			if (N == 31) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));
