#include "Lunar/LunarLeviathan.h"
#include "Lunar/LunarPower.h"
#include "Lunar/LunarPlanet.h"
#include "Lunar/LunarDread.h"
#include "Lunar/LunarAudio.h"
#include "Lunar/LunarVisual.h"
#include "Lunar/LunarDayOne.h"
#include "Lunar/DayNightDirector.h"
#include "Lunar/LunarEconomySubsystem.h"
#include "MyProjectCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "TimerManager.h"

ALunarLeviathan::ALunarLeviathan()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALunarLeviathan* ALunarLeviathan::Get(const UWorld* W)
{
	return W && TActorIterator<ALunarLeviathan>(const_cast<UWorld*>(W)) ? *TActorIterator<ALunarLeviathan>(const_cast<UWorld*>(W)) : nullptr;
}

void ALunarLeviathan::Show(bool bOn)
{
	if (!Body)
	{
		auto Mk = [&](const TCHAR* M, const FVector& Loc, float S) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, M)); C->SetupAttachment(RootComponent);
			C->SetRelativeLocation(Loc); C->SetRelativeScale3D(FVector(S));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->bNeverDistanceCull = true; C->SetBoundsScale(4.f);
			C->RegisterComponent(); return C;
		};
		Body = Mk(TEXT("/Game/Art/Meshes/SM_Leviathan.SM_Leviathan"), FVector::ZeroVector, 1.f);
		Halo = Mk(TEXT("/Game/Art/Meshes/SM_Leviathan_Halo.SM_Leviathan_Halo"), FVector::ZeroVector, 1.f);
		Eye = Mk(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(150.f, 0.f, 0.f), 1.1f);
		LunarVisual::Tint(Halo, FLinearColor(0.85f, 0.95f, 0.1f), 6.f);
		LunarVisual::Tint(Eye, FLinearColor(1.f, 0.85f, 0.2f), 25.f);
	}
	Body->SetVisibility(bOn); Halo->SetVisibility(bOn); Eye->SetVisibility(bOn);
}

bool ALunarLeviathan::Frame(APawn*& Me, FVector& P, FVector& U) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Me = PC ? PC->GetPawn() : nullptr;
	const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (!Me || !Pl) { return false; }
	P = Me->GetActorLocation(); U = (P - Pl->Center()).GetSafeNormal();
	return true;
}

void ALunarLeviathan::StartFly(bool bAhead)
{
	APawn* Me; FVector P, U;
	if (!Frame(Me, P, U)) { return; }
	FVector Away = bAhead ? Me->GetActorForwardVector() : FMath::VRand();
	Away = (Away - U * FVector::DotProduct(Away, U)).GetSafeNormal();
	const FVector S = FVector::CrossProduct(U, Away);
	const FVector Mid = P + U * 65000.f + Away * 200000.f;   // 2 km daleko, nízko nad obzorem (asi 18°), ať ho hráč vidí, aniž by zvedal hlavu
	From = Mid - S * 380000.f; To = Mid + S * 380000.f; Up = U; Face = -Away;
	Mode = 1; T = 0.f; Len = 55.f;
	SetActorScale3D(FVector(20.f));   // asi 1,4 km vysoká
	Show(true);
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.55f, 0.85f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: leviathan fly"));
}

void ALunarLeviathan::StartPeek(bool bAtBase)
{
	APawn* Me; FVector P, U;
	if (!Frame(Me, P, U)) { return; }
	FVector F = Me->GetActorForwardVector(); F = (F - U * FVector::DotProduct(F, U)).GetSafeNormal();
	const ALunarPlanet* BPl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
	if (bAtBase && BPl) { P = BPl->PoleTop(); U = FVector::UpVector; F = FVector(0.0, 1.0, 0.0); }   // za předním vchodem základny, čelem k ní
	From = P + F * 90000.f - U * 32000.f;   // 900 m před tebou, oko 320 m pod obzorem (schované za Měsícem)
	To = P + F * 90000.f + U * 3000.f;
	Up = U; Face = -F;
	Mode = 2; T = 0.f; Len = 24.f;
	SetActorScale3D(FVector(18.f));   // lebka přes 100 m, svatozář přes půl oblohy
	Show(true);
	LunarAudio::Play2D(this, TEXT("SFX_Leviathan"), 0.9f, 0.7f);
	UE_LOG(LogTemp, Display, TEXT("Lunar: leviathan peek"));
}

void ALunarLeviathan::Tick(float Dt)
{
	Super::Tick(Dt);
	ULunarEconomySubsystem* Eco = GetWorld()->GetSubsystem<ULunarEconomySubsystem>();
	const ADayNightDirector* DN = TActorIterator<ADayNightDirector>(GetWorld()) ? *TActorIterator<ADayNightDirector>(GetWorld()) : nullptr;
	APawn* Me; FVector P, U;
	if (!Eco || !DN || !Frame(Me, P, U)) { return; }
	if (Mode == 0)
	{
		if (Eco->IsMenuOpen() || ALunarDayOne::IsActive(GetWorld())) { return; }
		const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(GetWorld()) ? *TActorIterator<ALunarPlanet>(GetWorld()) : nullptr;
		const bool bOut = Pl && !Pl->IsInBase(P);
		FlyIn -= bOut && DN->GetDay() >= 2 ? Dt : 0.f;
		if (FlyIn <= 0.f) { FlyIn = FMath::FRandRange(480.f, 840.f); StartFly(); return; }
		PeekRoll -= Dt;
		const ALunarPower* Pw = ALunarPower::Get(GetWorld());
		if (PeekRoll <= 0.f && Pw && Pw->bBurning && DN->IsDark() && DN->GetDay() >= 2) // reaktor svítí do tmy: bytost se chodí dívat na základnu
		{
			PeekRoll = 40.f;
			if (FMath::FRand() < 0.35f && ALunarDread::Ask(GetWorld(), EDread::Minor, TEXT("bytost: reaktor ji láká"))) { StartPeek(true); Eco->ShowMessage(FText::FromString(TEXT("Reaktor svítí do tmy. Nad obzorem se něco zvedlo a dívá se na základnu.")), 6.f); }
			return;
		}
		if (PeekRoll <= 0.f)
		{
			PeekRoll = 45.f;
			if (bOut && DN->IsDark() && DN->GetDay() >= 3 && ALunarDread::Ask(GetWorld(), EDread::Major, TEXT("bytost za obzorem"))) { StartPeek(); }
		}
		return;
	}
	T += Dt;
	const float A = FMath::Clamp(T / Len, 0.f, 1.f);
	FVector Loc;
	if (Mode == 1) { Loc = FMath::Lerp(From, To, A) + Up * 15000.f * FMath::Sin(T * 0.3f); }
	else // vynoří se (8 s), zírá (8 s), zapadne (8 s)
	{
		const float H = T < 8.f ? FMath::SmoothStep(0.f, 1.f, T / 8.f) : T < 16.f ? 1.f : 1.f - FMath::SmoothStep(0.f, 1.f, (T - 16.f) / 8.f);
		Loc = FMath::Lerp(From, To, H);
		Face = (P - Loc - Up * FVector::DotProduct(P - Loc, Up)).GetSafeNormal();
		if (Eye) { Eye->SetRelativeScale3D(FVector(T > 8.f && T < 16.f ? 1.4f + 0.2f * FMath::Sin(T * 9.f) : 1.1f)); }
	}
	SetActorLocationAndRotation(Loc, FRotationMatrix::MakeFromXZ(Face, Up).Rotator() + FRotator(0.f, 0.f, 4.f * FMath::Sin(T * 0.4f)));
	if (Halo) { Halo->SetRelativeRotation(FRotator(0.f, 0.f, T * 6.f)); }
	if (T >= Len) { Mode = 0; Show(false); }
}

static FAutoConsoleCommandWithWorldAndArgs GSkyCmd(TEXT("lunar.sky"), TEXT("lunar.sky fly|peek - bytost z oblohy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		ALunarLeviathan* L = ALunarLeviathan::Get(W);
		if (!L || !A.Num()) { return; }
		if (A[0] == TEXT("fly")) { L->StartFly(); } else { L->StartPeek(); }
	}));

// lunar.leviathantest: průlet a vynoření za obzorem, screenshoty lev_*.png
static FAutoConsoleCommandWithWorld GLevTest(TEXT("lunar.leviathantest"), TEXT("Leviathan test"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
	{
		static FTimerHandle H1; static int32 N = 0; N = 0;
		W->GetTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([W]()
		{
			++N;
			ALunarLeviathan* L = ALunarLeviathan::Get(W);
			auto Shot = [&](const TCHAR* Nm) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/lev_%02d_%s.png"), N, Nm), true, false); };
			if (!L) { return; }
			if (N == 1) { GEngine->Exec(W, TEXT("lunar.night")); GEngine->Exec(W, TEXT("lunar.dig ash")); }
			auto LookUp = [&](float Deg) { if (APlayerController* PC = W->GetFirstPlayerController()) { if (AMyProjectCharacter* Me = Cast<AMyProjectCharacter>(PC->GetPawn())) { Me->PlanetLookDown(-Deg); } } };
			if (N == 3) { LookUp(4.f); L->StartPeek(); }
			if (N == 6) { Shot(TEXT("peek_rise")); }
			if (N == 10) { Shot(TEXT("peek_stare")); }
			if (N == 13) // vyrytý obrazec pod prachem: z výšky dolů (testovací pozice má Měsíc skoro celý uklizený)
			{
				const ALunarPlanet* Pl = TActorIterator<ALunarPlanet>(W) ? *TActorIterator<ALunarPlanet>(W) : nullptr;
				APlayerController* PC = W->GetFirstPlayerController();
				AMyProjectCharacter* Me = PC ? Cast<AMyProjectCharacter>(PC->GetPawn()) : nullptr;
				if (Pl && Me)
				{
					const FVector G = ALunarPlanet::GlyphCenter();
					const FVector East = FVector::CrossProduct(FVector::UpVector, G).GetSafeNormal(), North = FVector::CrossProduct(G, East);
					Me->SetActorLocation(Pl->SurfacePoint(G) + G * 7000.f - North * 4000.f, false, nullptr, ETeleportType::TeleportPhysics);
					Me->SetActorRotation(FRotationMatrix::MakeFromXZ(North, G).Rotator());
					Me->PlanetLookDown(60.f);
				}
			}
			if (N == 14) { Shot(TEXT("glyph")); }
			if (N == 20) { LookUp(14.f); L->StartFly(true); L->T = 24.f; }
			if (N == 22) { Shot(TEXT("fly")); }
			if (N == 23) { if (!GIsEditor) { FPlatformMisc::RequestExit(false); } }
		}), 1.5f, true, 4.f);
	}));
